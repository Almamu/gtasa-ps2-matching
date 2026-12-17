#include <string.h>

#include <rtanim.h>

/* The animation toolkit's code from 0x003BF9E8 up to rtanimplugin.c (file name invented): reading an animation from a
 * stream, running an interpolator through it and blending sub-interpolators. */

extern RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[];
extern RwInt32 RtAnimInterpolatorInfoBlockNumEntries;
extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);
RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);

enum
{
    rtANIMSTREAMCURRENTVERSION = 0x100,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_ANIMTOOLKIT = 0x1B7,
    E_RT_ANIM_INTERP_IDUNKNOWN = 2
};

#define SetAnimError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_ANIMTOOLKIT; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
    } while (0)

/* RtAnimGetInterpolatorInfo and RtAnimAnimationCreate (rtanimplugin.c, 0x003C0BE8 and 0x003C0CF8) are inlined into
 * RtAnimAnimationStreamRead, so this file has its own copies (names invented). */
static RtAnimInterpolatorInfo *GetInterpolatorInfo(RwInt32 typeID)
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

static RtAnimAnimation *AnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration)
{
    RtAnimAnimation *pAnimation;
    RtAnimInterpolatorInfo *interpInfo;

    interpInfo = GetInterpolatorInfo(typeID);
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

    interpInfo = GetInterpolatorInfo(typeID);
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

    pAnimation = AnimationCreate(typeID, numFrames, flags, duration);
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
