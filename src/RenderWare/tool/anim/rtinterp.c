#include <string.h>

#include <rtanim.h>

enum { rwMEMHINTDUR_EVENT = 0x30000 };

extern RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *interp, RwReal time);
extern RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);
extern RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);

/* The interpolation schemes live in the toolkit's static table at 0x00835F28. */
extern RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[];
extern RwInt32 RtAnimInterpolatorInfoBlockNumEntries;
extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

enum { rwID_ANIMTOOLKIT = 0x1B7, E_RT_ANIM_INTERP_IDUNKNOWN = 2 };

/* RtAnimGetInterpolatorInfo (rtanimplugin.c, 0x003C0BE8) is inlined into RtAnimInterpolatorSetKeyFrameCallBacks
 * here, so this file has its own copy (name invented). */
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

    do
    {
        RwError error;

        error.pluginID = rwID_ANIMTOOLKIT;
        error.errorCode = func_003331D8(E_RT_ANIM_INTERP_IDUNKNOWN);
        func_003332A0(&error);
    } while (0);

    return NULL;
}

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

    interpInfo = GetInterpolatorInfo(keyFrameTypeID);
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
