#include <string.h>

#include <rtanim.h>

/* RenderWare's animation toolkit (rtanim.c, 0x003BF9E8-0x003C1770). The PS2 build has no id string for it. */

/* two words ahead of the interpolator and free list sizes in the original's .sdata that nothing refers to: unreferenced
 * small static consts, which ee-gcc keeps (names invented) */
static const RwInt32 animUnusedLead0 = 0;
static const RwInt32 animUnusedLead1 = 0;

RwInt32 RtAnimInterpolatorInfoBlockNumEntries = 0;
RwInt32 _rtAnimAnimationFreeListBlockSize = 128;
RwInt32 _rtAnimAnimationFreeListPreallocBlocks = 1;
RwFreeList *RtAnimAnimationFreeList;
/* (0x835F00) */
RwFreeList RtAnimAnimationFreeListSpace;
extern RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[];
extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);
RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);

enum
{
    rtANIMSTREAMCURRENTVERSION = 0x100,
    rtANIMMAXINTERPOLATORS = 16,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_ANIMTOOLKIT = 0x1B7,
    E_RT_ANIM_INTERP_IDINUSE = 0,
    E_RT_ANIM_INTERP_BLOCKFULL = 1,
    E_RT_ANIM_INTERP_IDUNKNOWN = 2,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYCURRENTBUILD = 0xFFFF
};

extern RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[];
extern RwInt32 RtAnimInterpolatorInfoBlockNumEntries;

#define SetAnimError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_ANIMTOOLKIT; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

RtAnimInterpolatorInfo *RtAnimGetInterpolatorInfo(RwInt32 typeID)
{
    RwInt32 i;

    for (i = 0; i < RtAnimInterpolatorInfoBlockNumEntries; i++)
    {
        if (RtAnimInterpolatorInfoBlock[i].typeID == typeID)
        {
            return &RtAnimInterpolatorInfoBlock[i];
        }
    }

    SetAnimError(E_RT_ANIM_INTERP_IDUNKNOWN);
    return NULL;
}

RtAnimAnimation *RtAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration)
{
    RtAnimAnimation *pAnimation;
    RtAnimInterpolatorInfo *interpInfo;

    interpInfo = RtAnimGetInterpolatorInfo(typeID);
    if (!interpInfo)
    {
        return NULL;
    }

    pAnimation = (RtAnimAnimation *)RwMalloc(sizeof(RtAnimAnimation) + numFrames * interpInfo->animKeyFrameSize +
                                                 interpInfo->customDataSize,
                                             rwMEMHINTDUR_EVENT | rwID_ANIMANIMATION);

    pAnimation->numFrames = numFrames;
    pAnimation->duration = duration;
    pAnimation->flags = flags;
    pAnimation->interpInfo = interpInfo;
    pAnimation->pFrames = pAnimation + 1;

    if (interpInfo->customDataSize > 0)
    {
        pAnimation->customData = (RwUInt8 *)pAnimation->pFrames + numFrames * interpInfo->animKeyFrameSize;
    }
    else
    {
        pAnimation->customData = NULL;
    }

    return pAnimation;
}

RtAnimAnimation *RtAnimAnimationStreamRead(RwStream *stream)
{
    RwInt32 streamVersion;
    RwInt32 typeID;
    RtAnimInterpolatorInfo *interpInfo;
    RtAnimAnimation *pAnimation;
    RwInt32 numFrames;
    RwInt32 flags;
    RwReal duration;

    if (!RwStreamReadInt32(stream, &streamVersion, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (streamVersion != rtANIMSTREAMCURRENTVERSION)
    {
        return NULL;
    }

    if (!RwStreamReadInt32(stream, &typeID, sizeof(RwInt32)))
    {
        return NULL;
    }

    interpInfo = RtAnimGetInterpolatorInfo(typeID);
    if (!interpInfo)
    {
        return NULL;
    }

    if (!RwStreamReadInt32(stream, &numFrames, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamReadInt32(stream, &flags, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamReadReal(stream, &duration, sizeof(RwReal)))
    {
        return NULL;
    }

    pAnimation = RtAnimAnimationCreate(typeID, numFrames, flags, duration);
    if (!pAnimation)
    {
        return NULL;
    }

    interpInfo->keyFrameStreamReadCB(stream, pAnimation);

    return pAnimation;
}

RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim)
{
    RtAnimInterpolatorInfo *interpInfo;
    RwInt32 i;
    void *kf1, *kf2, *interpFrame;

    animI->pCurrentAnim = anim;
    animI->currentTime = 0.0f;

    interpInfo = anim->interpInfo;
    animI->currentInterpKeyFrameSize = interpInfo->interpKeyFrameSize;
    animI->currentAnimKeyFrameSize = interpInfo->animKeyFrameSize;

    animI->keyFrameApplyCB = interpInfo->keyFrameApplyCB;
    animI->keyFrameBlendCB = interpInfo->keyFrameBlendCB;
    animI->keyFrameInterpolateCB = interpInfo->keyFrameInterpolateCB;
    animI->keyFrameAddCB = interpInfo->keyFrameAddCB;

    for (i = 0; i < animI->numNodes; i++)
    {
        animI->keyFrameInterpolateCB(
            rtANIMGETINTERPFRAME(animI, i), (RwUInt8 *)anim->pFrames + i * animI->currentAnimKeyFrameSize,
            (RwUInt8 *)anim->pFrames + (i + animI->numNodes) * animI->currentAnimKeyFrameSize, 0.0f, anim->customData);
    }

    interpFrame = rtANIMGETINTERPFRAME(animI, 0);
    kf1 = anim->pFrames;
    kf2 = (RwUInt8 *)anim->pFrames + animI->numNodes * animI->currentAnimKeyFrameSize;

    for (i = 0; i < animI->numNodes; i++)
    {
        RtAnimInterpFrameHeader *hdr = (RtAnimInterpFrameHeader *)interpFrame;

        hdr->keyFrame1 = (RtAnimKeyFrameHeader *)kf1;
        hdr->keyFrame2 = (RtAnimKeyFrameHeader *)kf2;

        interpFrame = (RwUInt8 *)interpFrame + animI->currentInterpKeyFrameSize;
        kf1 = (RwUInt8 *)kf1 + animI->currentAnimKeyFrameSize;
        kf2 = (RwUInt8 *)kf2 + animI->currentAnimKeyFrameSize;
    }

    animI->pNextFrame = (RwUInt8 *)anim->pFrames + animI->numNodes * animI->currentAnimKeyFrameSize * 2;

    return TRUE;
}

RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *interp, RwReal time)
{
    RtAnimAnimation *anim;
    RwBool triggered = FALSE;
    RwBool looped = FALSE;

    triggered |=
        (interp->currentTime > interp->animCallBackTime) && (interp->currentTime - time <= interp->animCallBackTime);

    interp->currentTime -= time;
    anim = interp->pCurrentAnim;

    if (interp->currentTime < 0.0f)
    {
        RwReal duration = anim->duration;

        while (interp->currentTime < 0.0f)
        {
            interp->currentTime += duration;
        }

        time = interp->currentTime;

        RtAnimInterpolatorSetCurrentAnim(interp, anim);
        RtAnimInterpolatorAddAnimTime(interp, time);

        triggered |= (interp->currentTime < interp->animCallBackTime);

        looped = TRUE;
    }
    else
    {
        RwInt32 numNodes;
        RtAnimInterpFrameHeader *interpFrameHdr;

        numNodes = interp->numNodes;

        interpFrameHdr = (RtAnimInterpFrameHeader *)rtANIMGETINTERPFRAME(interp, 0);

        while (numNodes--)
        {
            while (interp->currentTime < interpFrameHdr->keyFrame1->time)
            {
                interpFrameHdr->keyFrame2 = interpFrameHdr->keyFrame1;
                interpFrameHdr->keyFrame1 = (RtAnimKeyFrameHeader *)interpFrameHdr->keyFrame1->prevFrame;
            }

            RtAnimKeyFrameInterpolateMacro(interp, interpFrameHdr, interpFrameHdr->keyFrame1, interpFrameHdr->keyFrame2,
                                           interp->currentTime);

            interpFrameHdr = (RtAnimInterpFrameHeader *)((RwUInt8 *)interpFrameHdr + interp->currentInterpKeyFrameSize);
        }

        interp->pNextFrame = NULL;
    }

    if (triggered && interp->pAnimCallBack)
    {
        if (!interp->pAnimCallBack(interp, interp->pAnimCallBackData))
        {
            interp->pAnimCallBack = NULL;
        }
    }

    if (looped && interp->pAnimLoopCallBack)
    {
        if (!interp->pAnimLoopCallBack(interp, interp->pAnimLoopCallBackData))
        {
            interp->pAnimLoopCallBack = NULL;
        }
    }

    return TRUE;
}
RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time)
{
    if (time > 0.0f)
    {
        RtAnimAnimation *anim = interp->pCurrentAnim;
        RwReal duration = anim->duration;
        RwInt32 numNodes = interp->numNodes;
        RwBool looped = FALSE;
        RwBool triggered = FALSE;
        RwInt32 interpFrameIndex;
        RtAnimInterpFrameHeader *interpFrame;
        void *endGuard;

        triggered |= (interp->currentTime < interp->animCallBackTime) &&
                     (interp->currentTime + time >= interp->animCallBackTime);

        interp->currentTime += time;

        if (interp->currentTime > duration)
        {
            RwReal saveTime;

            while (interp->currentTime > duration)
            {
                interp->currentTime -= duration;
                triggered |= (interp->currentTime >= interp->animCallBackTime);
                looped = TRUE;
            }

            saveTime = interp->currentTime;
            RtAnimInterpolatorSetCurrentAnim(interp, anim);
            interp->currentTime = saveTime;
        }

        if (!interp->pNextFrame)
        {
            RwReal saveTime = interp->currentTime;

            RtAnimInterpolatorSetCurrentAnim(interp, anim);
            interp->currentTime = saveTime;
        }

        endGuard = (RwUInt8 *)anim->pFrames + anim->numFrames * interp->currentAnimKeyFrameSize;

        /* Android tests its RunUVAnim here: the PS2, like PC, always moves to the next key frames */
        interpFrameIndex = 0;
        while (interp->pNextFrame < endGuard)
        {
            RtAnimKeyFrameHeader *prevFrame;

            prevFrame = (RtAnimKeyFrameHeader *)((RtAnimKeyFrameHeader *)interp->pNextFrame)->prevFrame;

            if (prevFrame->time > interp->currentTime)
            {
                break;
            }

            do
            {
                interpFrame = (RtAnimInterpFrameHeader *)rtANIMGETINTERPFRAME(interp, interpFrameIndex);

                interpFrameIndex++;
                if (interpFrameIndex >= numNodes)
                {
                    interpFrameIndex = 0;
                }
            } while (interpFrame->keyFrame2 != prevFrame);

            interpFrame->keyFrame1 = interpFrame->keyFrame2;
            interpFrame->keyFrame2 = (RtAnimKeyFrameHeader *)interp->pNextFrame;

            interp->pNextFrame = (RwUInt8 *)interp->pNextFrame + interp->currentAnimKeyFrameSize;
        }

        interpFrame = (RtAnimInterpFrameHeader *)rtANIMGETINTERPFRAME(interp, 0);
        for (interpFrameIndex = 0; interpFrameIndex < numNodes; interpFrameIndex++)
        {
            RtAnimKeyFrameInterpolateMacro(interp, interpFrame, interpFrame->keyFrame1, interpFrame->keyFrame2,
                                           interp->currentTime);

            interpFrame = (RtAnimInterpFrameHeader *)((RwUInt8 *)interpFrame + interp->currentInterpKeyFrameSize);
        }

        if (triggered && interp->pAnimCallBack)
        {
            if (!interp->pAnimCallBack(interp, interp->pAnimCallBackData))
            {
                interp->pAnimCallBack = NULL;
            }
        }

        if (looped && interp->pAnimLoopCallBack)
        {
            if (!interp->pAnimLoopCallBack(interp, interp->pAnimLoopCallBackData))
            {
                interp->pAnimLoopCallBack = NULL;
            }
        }
    }

    return TRUE;
}

RtAnimInterpolator *RtAnimInterpolatorCreate(RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize)
{
    void *ptr;
    RtAnimInterpolator *anim;

    ptr = RwMalloc(sizeof(RtAnimInterpolator) + numNodes * maxInterpKeyFrameSize, rwMEMHINTDUR_EVENT | rwID_ANIMANIMATION);
    anim = (RtAnimInterpolator *)ptr;

    anim->numNodes = numNodes;

    anim->pCurrentAnim = NULL;
    anim->pNextFrame = NULL;
    anim->currentTime = 0.0f;
    anim->pAnimCallBack = NULL;
    anim->animCallBackTime = -1.0f;
    anim->pAnimCallBackData = NULL;
    anim->pAnimLoopCallBack = NULL;
    anim->pAnimLoopCallBackData = NULL;

    anim->currentInterpKeyFrameSize = maxInterpKeyFrameSize;
    anim->currentAnimKeyFrameSize = -1;
    anim->maxInterpKeyFrameSize = maxInterpKeyFrameSize;

    anim->isSubInterpolator = FALSE;
    anim->offsetInParent = 0;
    anim->parentAnimation = anim;

    anim->keyFrameApplyCB = NULL;
    anim->keyFrameInterpolateCB = NULL;
    anim->keyFrameBlendCB = NULL;
    anim->keyFrameAddCB = NULL;

    return anim;
}

void RtAnimInterpolatorDestroy(RtAnimInterpolator *anim)
{
    RwFree(anim);
}

RwBool RtAnimInterpolatorSetCurrentTime(RtAnimInterpolator *anim, RwReal time)
{
    RwReal offset;

    offset = time - anim->currentTime;

    if (offset < 0.0f)
    {
        RtAnimInterpolatorSubAnimTime(anim, -offset);
    }
    else
    {
        RtAnimInterpolatorAddAnimTime(anim, offset);
    }

    return TRUE;
}

/* (in rtanim.c, the game's 0x003C04B8: here, after the interpolator functions it inlines) */
RwBool RtAnimAnimationMakeDelta(RtAnimAnimation *animation, RwInt32 numNodes, RwReal time)
{
    RtAnimInterpolator *pAnim;
    RwInt32 i;
    RtAnimKeyFrameHeader *pAnimNodeFrame;
    RtAnimKeyFrameHeader *pAnimationNodeFrame;
    RtAnimKeyFrameHeader *pNextAnimFrame;

    pAnim = RtAnimInterpolatorCreate(numNodes, animation->interpInfo->interpKeyFrameSize);

    if (!pAnim)
    {
        return FALSE;
    }

    RtAnimInterpolatorSetCurrentAnim(pAnim, animation);
    RtAnimInterpolatorSetCurrentTime(pAnim, time);

    pAnimNodeFrame = (RtAnimKeyFrameHeader *)rtANIMGETINTERPFRAME(pAnim, 0);
    pAnimationNodeFrame = (RtAnimKeyFrameHeader *)animation->pFrames;

    for (i = 0; i < numNodes; i++)
    {
        pNextAnimFrame = pAnimationNodeFrame;

        while (TRUE)
        {
            RtAnimKeyFrameHeader *pSearchFrame;

            animation->interpInfo->keyFrameMulRecipCB(pNextAnimFrame, pAnimNodeFrame);

            if (pNextAnimFrame->time == animation->duration)
            {
                break;
            }

            pSearchFrame = pNextAnimFrame;
            while (pSearchFrame->prevFrame != pNextAnimFrame)
            {
                pSearchFrame = (RtAnimKeyFrameHeader *)((RwUInt8 *)pSearchFrame + pAnim->currentAnimKeyFrameSize);
            }

            pNextAnimFrame = pSearchFrame;
        }

        pAnimNodeFrame = (RtAnimKeyFrameHeader *)((RwUInt8 *)pAnimNodeFrame + pAnim->currentInterpKeyFrameSize);
        pAnimationNodeFrame = (RtAnimKeyFrameHeader *)((RwUInt8 *)pAnimationNodeFrame + pAnim->currentAnimKeyFrameSize);
    }

    RtAnimInterpolatorDestroy(pAnim);

    return TRUE;
}

#include <string.h>

#include <rtanim.h>


extern RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *interp, RwReal time);
extern RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);
extern RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);

/* The interpolation schemes live in the toolkit's static table at 0x00835F28. */
extern RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[];
extern RwInt32 RtAnimInterpolatorInfoBlockNumEntries;
extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

/* (in rtanim.c, the game's 0x003C10C8, just before RtAnimInterpolatorCreate) */
RwInt32 RtAnimAnimationGetNumNodes(const RtAnimAnimation *animation)
{
    RwInt32 numNodes = 0;
    RtAnimKeyFrameHeader *kf;
    RwInt32 kfSize;

    kfSize = animation->interpInfo->animKeyFrameSize;
    kf = (RtAnimKeyFrameHeader *)animation->pFrames;

    while (kf->prevFrame != animation->pFrames)
    {
        numNodes++;
        kf = (RtAnimKeyFrameHeader *)((RwUInt8 *)kf + kfSize);
    }

    return numNodes;
}

void RtAnimInterpolatorSetAnimLoopCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, void *data)
{
    anim->pAnimLoopCallBack = callBack;
    anim->pAnimLoopCallBackData = data;
}

void RtAnimInterpolatorSetAnimCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, RwReal time, void *data)
{
    anim->pAnimCallBack = callBack;
    anim->animCallBackTime = time;
    anim->pAnimCallBackData = data;
}

RwBool RtAnimInterpolatorSetKeyFrameCallBacks(RtAnimInterpolator *anim, RwInt32 keyFrameTypeID)
{
    RtAnimInterpolatorInfo *interpInfo;

    interpInfo = RtAnimGetInterpolatorInfo(keyFrameTypeID);
    if (!interpInfo)
    {
        return FALSE;
    }

    anim->keyFrameApplyCB = interpInfo->keyFrameApplyCB;
    anim->keyFrameBlendCB = interpInfo->keyFrameBlendCB;
    anim->keyFrameInterpolateCB = interpInfo->keyFrameInterpolateCB;
    anim->keyFrameAddCB = interpInfo->keyFrameAddCB;

    return TRUE;
}

RwBool RtAnimInterpolatorCopy(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim)
{
    memcpy(outAnim + 1, inAnim + 1, outAnim->currentInterpKeyFrameSize * outAnim->numNodes);

    return TRUE;
}

RwBool RtAnimInterpolatorBlendSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1,
                                              RtAnimInterpolator *inAnim2, RwReal alpha)
{
    RwInt32 i;

    if (outAnim->isSubInterpolator == TRUE)
    {
        RwInt32 outOffset = outAnim->offsetInParent;
        RwInt32 in1Offset = inAnim1->offsetInParent;
        RwInt32 in2Offset = inAnim2->offsetInParent;

        for (i = outAnim->offsetInParent; i < outAnim->numNodes + outAnim->offsetInParent; i++)
        {
            RtAnimKeyFrameBlend(outAnim, rtANIMGETINTERPFRAME(outAnim, i - outOffset),
                                rtANIMGETINTERPFRAME(inAnim1, i - in1Offset),
                                rtANIMGETINTERPFRAME(inAnim2, i - in2Offset), alpha);
        }
    }
    else if (inAnim1->isSubInterpolator == TRUE)
    {
        memcpy(rtANIMGETINTERPFRAME(outAnim, 0), rtANIMGETINTERPFRAME(inAnim2, 0),
               outAnim->currentInterpKeyFrameSize * inAnim1->offsetInParent);

        for (i = inAnim1->offsetInParent; i < inAnim1->offsetInParent + inAnim1->numNodes; i++)
        {
            RtAnimKeyFrameBlend(outAnim, rtANIMGETINTERPFRAME(outAnim, i),
                                rtANIMGETINTERPFRAME(inAnim1, i - inAnim1->offsetInParent),
                                rtANIMGETINTERPFRAME(inAnim2, i), alpha);
        }

        memcpy(rtANIMGETINTERPFRAME(outAnim, inAnim1->offsetInParent + inAnim1->numNodes),
               rtANIMGETINTERPFRAME(inAnim2, inAnim1->offsetInParent + inAnim1->numNodes),
               outAnim->currentInterpKeyFrameSize *
                   (outAnim->numNodes - (inAnim1->offsetInParent + inAnim1->numNodes)));
    }
    else
    {
        memcpy(rtANIMGETINTERPFRAME(outAnim, 0), rtANIMGETINTERPFRAME(inAnim1, 0),
               outAnim->currentInterpKeyFrameSize * inAnim2->offsetInParent);

        for (i = inAnim2->offsetInParent; i < inAnim2->offsetInParent + inAnim2->numNodes; i++)
        {
            RtAnimKeyFrameBlend(outAnim, rtANIMGETINTERPFRAME(outAnim, i), rtANIMGETINTERPFRAME(inAnim1, i),
                                rtANIMGETINTERPFRAME(inAnim2, i - inAnim2->offsetInParent), alpha);
        }

        memcpy(rtANIMGETINTERPFRAME(outAnim, inAnim2->offsetInParent + inAnim2->numNodes),
               rtANIMGETINTERPFRAME(inAnim1, inAnim2->offsetInParent + inAnim2->numNodes),
               outAnim->currentInterpKeyFrameSize *
                   (outAnim->numNodes - (inAnim2->offsetInParent + inAnim2->numNodes)));
    }

    return TRUE;
}

RwBool RtAnimInterpolatorBlend(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1, RtAnimInterpolator *inAnim2,
                               RwReal alpha)
{
    RwInt32 i;

    for (i = 0; i < outAnim->numNodes; i++)
    {
        RtAnimKeyFrameBlend(outAnim, rtANIMGETINTERPFRAME(outAnim, i), rtANIMGETINTERPFRAME(inAnim1, i),
                            rtANIMGETINTERPFRAME(inAnim2, i), alpha);
    }

    return TRUE;
}

RwBool RtAnimInterpolatorAddTogether(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1,
                                     RtAnimInterpolator *inAnim2)
{
    RwInt32 i;

    for (i = 0; i < outAnim->numNodes; i++)
    {
        RtAnimKeyFrameAddTogether(outAnim, rtANIMGETINTERPFRAME(outAnim, i), rtANIMGETINTERPFRAME(inAnim1, i),
                                  rtANIMGETINTERPFRAME(inAnim2, i));
    }

    return TRUE;
}

RtAnimInterpolator *RtAnimInterpolatorCreateSubInterpolator(RtAnimInterpolator *parentAnim, RwInt32 startNode,
                                                            RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize)
{
    RtAnimInterpolator *anim;

    if (maxInterpKeyFrameSize == -1)
    {
        maxInterpKeyFrameSize = parentAnim->maxInterpKeyFrameSize;
    }

    anim = RtAnimInterpolatorCreate(numNodes, maxInterpKeyFrameSize);

    anim->parentAnimation = parentAnim;
    anim->offsetInParent = startNode;
    anim->isSubInterpolator = TRUE;

    return anim;
}

RwBool RtAnimInterpolatorAddSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *mainAnim,
                                            RtAnimInterpolator *subAnim)
{
    RwInt32 i;
    RwInt32 outOffset;

    outOffset = 0;
    if (!outAnim->isSubInterpolator)
    {
        outOffset = subAnim->offsetInParent;
    }

    for (i = 0; i < outAnim->numNodes; i++)
    {
        RtAnimKeyFrameAddTogether(outAnim, rtANIMGETINTERPFRAME(outAnim, i + outOffset),
                                  rtANIMGETINTERPFRAME(mainAnim, i + subAnim->offsetInParent),
                                  rtANIMGETINTERPFRAME(subAnim, i));
    }

    return TRUE;
}

#include <rtanim.h>
#include "RenderWare/src/plcore/bamemory.h"




void RtAnimAnimationFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rtAnimAnimationFreeListBlockSize = blockSize;
    _rtAnimAnimationFreeListPreallocBlocks = numBlocksToPrealloc;
}
/* The functions gcc writes at the end of the file (small enough to inline), declared in the order it writes them */
static void *AnimOpen(void *instance, RwInt32 offset, RwInt32 size);
static void *AnimClose(void *instance, RwInt32 offset, RwInt32 size);

RtAnimAnimation *RtAnimAnimationStreamRead(RwStream *stream);
RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);
RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *interp, RwReal time);
RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);


static void *AnimOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RtAnimAnimationFreeList = RwFreeListCreateAndPreallocateSpace(sizeof(RtAnimAnimation),
                                                                  _rtAnimAnimationFreeListBlockSize, sizeof(RwInt32),
                                                                  _rtAnimAnimationFreeListPreallocBlocks,
                                                                  &RtAnimAnimationFreeListSpace,
                                                                  rwMEMHINTDUR_GLOBAL | rwID_ANIMANIMATION);
    if (!RtAnimAnimationFreeList)
        instance = NULL;

    return instance;
}

static void *AnimClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RtAnimInterpolatorInfoBlockNumEntries = 0;

    if (RtAnimAnimationFreeList)
    {
        RwFreeListDestroy(RtAnimAnimationFreeList);
        RtAnimAnimationFreeList = NULL;
    }

    return instance;
}

RwBool RtAnimInitialize(void)
{
    RwBool result;

    result = RwEngineRegisterPlugin(0, rwID_ANIMTOOLKIT, AnimOpen, AnimClose) > 0;

    return result;
}

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);


/* the registered interpolation schemes (0x00835F28) */
RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[rtANIMMAXINTERPOLATORS];

#define SetAnimError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_ANIMTOOLKIT; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

RwBool RtAnimRegisterInterpolationScheme(RtAnimInterpolatorInfo *interpInfo)
{
    if (RtAnimInterpolatorInfoBlockNumEntries < rtANIMMAXINTERPOLATORS)
    {
        RwInt32 i;

        for (i = 0; i < RtAnimInterpolatorInfoBlockNumEntries; i++)
        {
            if (RtAnimInterpolatorInfoBlock[i].typeID == interpInfo->typeID)
            {
                SetAnimError(E_RT_ANIM_INTERP_IDINUSE);
                return FALSE;
            }
        }

        RtAnimInterpolatorInfoBlock[RtAnimInterpolatorInfoBlockNumEntries] = *interpInfo;
        RtAnimInterpolatorInfoBlockNumEntries++;

        return TRUE;
    }

    SetAnimError(E_RT_ANIM_INTERP_BLOCKFULL);
    return FALSE;
}

RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation)
{
    RwFree(animation);

    return TRUE;
}


#include <rtanim.h>

extern RtAnimAnimation *RtAnimAnimationStreamRead(RwStream *stream);
RwBool RtAnimAnimationStreamWrite(const RtAnimAnimation *animation, RwStream *stream);
RwInt32 RtAnimAnimationStreamGetSize(const RtAnimAnimation *animation);

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 size, RwUInt32 version, RwUInt32 build);
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *values, RwUInt32 size);


RtAnimAnimation *RtAnimAnimationRead(const RwChar *filename)
{
    RtAnimAnimation *pAnimation;
    RwStream *pStream;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, filename);
    if (!pStream)
    {
        return NULL;
    }

    if (!RwStreamFindChunk(pStream, rwID_ANIMANIMATION, NULL, NULL))
    {
        return NULL;
    }

    pAnimation = RtAnimAnimationStreamRead(pStream);

    RwStreamClose(pStream, NULL);

    return pAnimation;
}

RwBool RtAnimAnimationWrite(const RtAnimAnimation *animation, const RwChar *filename)
{
    RwStream *pStream;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, filename);
    if (!pStream)
    {
        return FALSE;
    }

    RtAnimAnimationStreamWrite(animation, pStream);

    RwStreamClose(pStream, NULL);

    return TRUE;
}

RwBool RtAnimAnimationStreamWrite(const RtAnimAnimation *animation, RwStream *stream)
{
    RwInt32 streamVersion = rtANIMSTREAMCURRENTVERSION;

    _rwStreamWriteVersionedChunkHeader(stream, rwID_ANIMANIMATION, RtAnimAnimationStreamGetSize(animation),
                 rwLIBRARYCURRENTVERSION, rwLIBRARYCURRENTBUILD);

    if (!RwStreamWriteInt32(stream, &streamVersion, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteInt32(stream, &animation->interpInfo->typeID, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteInt32(stream, &animation->numFrames, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteInt32(stream, &animation->flags, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteReal(stream, &animation->duration, sizeof(RwReal)))
    {
        return FALSE;
    }

    animation->interpInfo->keyFrameStreamWriteCB(animation, stream);

    return TRUE;
}

RwInt32 RtAnimAnimationStreamGetSize(const RtAnimAnimation *animation)
{
    RwInt32 size;

    size = sizeof(RwInt32) * 4 + sizeof(RwReal); /* version, type, frame count, flags, and duration */
    size += animation->interpInfo->keyFrameStreamGetSizeCB(animation);

    return size;
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 animUnused0 = 0;
static const RwInt32 animUnused1 = 0;
