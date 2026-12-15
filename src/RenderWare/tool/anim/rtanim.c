#include <string.h>

#include <rwcore.h>
#include <rpcriter.h>
#include "RenderWare/tool/anim/rtanim.h"
/* RWERROR: rpdbgerr.h's release one, with the animation toolkit's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/tool/anim/rtanim.c#2 $";

/* The most interpolator schemes RtAnimRegisterInterpolationScheme takes. */
#define rtANIMMAXINTERPOLATORS 16

extern RwInt32 RtAnimInterpolatorInfoBlockNumEntries;
RtAnimInterpolatorInfo RtAnimInterpolatorInfoBlock[rtANIMMAXINTERPOLATORS];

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

    RWERROR((E_RT_ANIM_INTERP_IDUNKNOWN));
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

    pAnimation = (RtAnimAnimation *)RwMalloc(sizeof(RtAnimAnimation) + interpInfo->animKeyFrameSize * numFrames +
                                                 interpInfo->customDataSize,
                                             rwMEMHINTDUR_EVENT | rwID_ANIMANIMATION);

    pAnimation->numFrames = numFrames;
    pAnimation->duration = duration;
    pAnimation->flags = flags;
    pAnimation->interpInfo = interpInfo;
    pAnimation->pFrames = pAnimation + 1;

    if (interpInfo->customDataSize > 0)
    {
        pAnimation->customData = (RwUInt8 *)pAnimation->pFrames + interpInfo->animKeyFrameSize * numFrames;
    }
    else
    {
        pAnimation->customData = NULL;
    }

    return pAnimation;
}

RwUInt32 RtAnimAnimationGetNumNodes(const RtAnimAnimation *animation)
{
    RwUInt32 numNodes = 0;
    RtAnimKeyFrameHeader *kf;
    RwUInt32 kfSize;

    kfSize = animation->interpInfo->animKeyFrameSize;
    kf = (RtAnimKeyFrameHeader *)animation->pFrames;

    while (kf->prevFrame != animation->pFrames)
    {
        numNodes++;
        kf = (RtAnimKeyFrameHeader *)((RwUInt8 *)kf + kfSize);
    }

    return numNodes;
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

/* The key frame walk is a while (TRUE), where Android has for (;;): VC6 rotates the for but not the while */
RwBool RtAnimAnimationMakeDelta(RtAnimAnimation *animation, RwInt32 numNodes, RwReal time)
{
    RtAnimInterpolator *pAnim;
    RwInt32 i;
    RwInt32 interpKeyFrameSize;
    RtAnimKeyFrameHeader *pAnimNodeFrame;
    RtAnimKeyFrameHeader *pAnimationNodeFrame;
    RtAnimKeyFrameHeader *pNextAnimFrame;
    RtAnimKeyFrameHeader *pSearchFrame;

    interpKeyFrameSize = animation->interpInfo->interpKeyFrameSize;
    pAnim = RtAnimInterpolatorCreate(numNodes, interpKeyFrameSize);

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
        outAnim->keyFrameBlendCB(rtANIMGETINTERPFRAME(outAnim, i), rtANIMGETINTERPFRAME(inAnim1, i),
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
        outAnim->keyFrameAddCB(rtANIMGETINTERPFRAME(outAnim, i), rtANIMGETINTERPFRAME(inAnim1, i),
                               rtANIMGETINTERPFRAME(inAnim2, i));
    }

    return TRUE;
}

/* `== TRUE` is what gives the original's `mov eax, 1` and `cmp` */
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
            outAnim->keyFrameBlendCB(rtANIMGETINTERPFRAME(outAnim, i - outOffset),
                                     rtANIMGETINTERPFRAME(inAnim1, i - in1Offset),
                                     rtANIMGETINTERPFRAME(inAnim2, i - in2Offset), alpha);
        }
    }
    else if (inAnim1->isSubInterpolator == TRUE)
    {
        memcpy(rtANIMGETINTERPFRAME(outAnim, 0), rtANIMGETINTERPFRAME(inAnim2, 0),
               inAnim1->offsetInParent * outAnim->currentInterpKeyFrameSize);

        for (i = inAnim1->offsetInParent; i < inAnim1->offsetInParent + inAnim1->numNodes; i++)
        {
            outAnim->keyFrameBlendCB(rtANIMGETINTERPFRAME(outAnim, i),
                                     rtANIMGETINTERPFRAME(inAnim1, i - inAnim1->offsetInParent),
                                     rtANIMGETINTERPFRAME(inAnim2, i), alpha);
        }

        memcpy(rtANIMGETINTERPFRAME(outAnim, inAnim1->numNodes + inAnim1->offsetInParent),
               rtANIMGETINTERPFRAME(inAnim2, inAnim1->numNodes + inAnim1->offsetInParent),
               (outAnim->numNodes - (inAnim1->numNodes + inAnim1->offsetInParent)) *
                   outAnim->currentInterpKeyFrameSize);
    }
    else
    {
        memcpy(rtANIMGETINTERPFRAME(outAnim, 0), rtANIMGETINTERPFRAME(inAnim1, 0),
               inAnim2->offsetInParent * outAnim->currentInterpKeyFrameSize);

        for (i = inAnim2->offsetInParent; i < inAnim2->offsetInParent + inAnim2->numNodes; i++)
        {
            outAnim->keyFrameBlendCB(rtANIMGETINTERPFRAME(outAnim, i), rtANIMGETINTERPFRAME(inAnim1, i),
                                     rtANIMGETINTERPFRAME(inAnim2, i - inAnim2->offsetInParent), alpha);
        }

        memcpy(rtANIMGETINTERPFRAME(outAnim, inAnim2->numNodes + inAnim2->offsetInParent),
               rtANIMGETINTERPFRAME(inAnim1, inAnim2->numNodes + inAnim2->offsetInParent),
               (outAnim->numNodes - (inAnim2->numNodes + inAnim2->offsetInParent)) *
                   outAnim->currentInterpKeyFrameSize);
    }

    return TRUE;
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
        outAnim->keyFrameAddCB(rtANIMGETINTERPFRAME(outAnim, i + outOffset),
                               rtANIMGETINTERPFRAME(mainAnim, i + subAnim->offsetInParent),
                               rtANIMGETINTERPFRAME(subAnim, i));
    }

    return TRUE;
}
