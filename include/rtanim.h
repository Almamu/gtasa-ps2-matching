/* RenderWare Graphics 3.6 animation toolkit: our own header for the PS2 build, written from the public API. */
#ifndef RTANIM_H
#define RTANIM_H

#include "rwcore.h"

typedef struct RtAnimAnimation RtAnimAnimation;
typedef struct RtAnimInterpolator RtAnimInterpolator;
typedef void RtAnimKeyFrameApplyCallBack(void *result, void *voidIFrame);
typedef void RtAnimKeyFrameBlendCallBack(void *voidOut, void *voidIn1, void *voidIn2, RwReal alpha);
typedef void RtAnimKeyFrameInterpolateCallBack(void *voidOut, void *voidIn1, void *voidIn2, RwReal time,
                                               void *customData);
typedef void RtAnimKeyFrameAddCallBack(void *voidOut, void *voidIn1, void *voidIn2);
typedef void RtAnimKeyFrameMulRecipCallBack(void *voidFrame, void *voidStart);
typedef RtAnimAnimation *RtAnimKeyFrameStreamReadCallBack(RwStream *stream, RtAnimAnimation *animation);
typedef RwBool RtAnimKeyFrameStreamWriteCallBack(const RtAnimAnimation *animation, RwStream *stream);
typedef RwInt32 RtAnimKeyFrameStreamGetSizeCallBack(const RtAnimAnimation *animation);
typedef RtAnimInterpolator *(*RtAnimCallBack)(RtAnimInterpolator *animInstance, void *data);

typedef struct RtAnimInterpolatorInfo
{
    RwInt32 typeID;
    RwInt32 interpKeyFrameSize;
    RwInt32 animKeyFrameSize;
    RtAnimKeyFrameApplyCallBack *keyFrameApplyCB;
    RtAnimKeyFrameBlendCallBack *keyFrameBlendCB;
    RtAnimKeyFrameInterpolateCallBack *keyFrameInterpolateCB;
    RtAnimKeyFrameAddCallBack *keyFrameAddCB;
    RtAnimKeyFrameMulRecipCallBack *keyFrameMulRecipCB;
    RtAnimKeyFrameStreamReadCallBack *keyFrameStreamReadCB;
    RtAnimKeyFrameStreamWriteCallBack *keyFrameStreamWriteCB;
    RtAnimKeyFrameStreamGetSizeCallBack *keyFrameStreamGetSizeCB;
    RwInt32 customDataSize;
} RtAnimInterpolatorInfo;

struct RtAnimAnimation
{
    RtAnimInterpolatorInfo *interpInfo;
    RwInt32 numFrames;
    RwInt32 flags;
    RwReal duration;
    void *pFrames;
    void *customData;
};

struct RtAnimInterpolator
{
    RtAnimAnimation *pCurrentAnim;
    RwReal currentTime;
    void *pNextFrame;
    RtAnimCallBack pAnimCallBack;
    void *pAnimCallBackData;
    RwReal animCallBackTime;
    RtAnimCallBack pAnimLoopCallBack;
    void *pAnimLoopCallBackData;
    RwInt32 maxInterpKeyFrameSize;
    RwInt32 currentInterpKeyFrameSize;
    RwInt32 currentAnimKeyFrameSize;
    RwInt32 numNodes;
    RwBool isSubInterpolator;
    RwInt32 offsetInParent;
    RtAnimInterpolator *parentAnimation;
    RtAnimKeyFrameApplyCallBack *keyFrameApplyCB;
    RtAnimKeyFrameBlendCallBack *keyFrameBlendCB;
    RtAnimKeyFrameInterpolateCallBack *keyFrameInterpolateCB;
    RtAnimKeyFrameAddCallBack *keyFrameAddCB;
};

/* The headers every key frame and interpolated frame start with. */
typedef struct RtAnimKeyFrameHeader
{
    void *prevFrame;
    RwReal time;
} RtAnimKeyFrameHeader;

typedef struct RtAnimInterpFrameHeader
{
    RtAnimKeyFrameHeader *keyFrame1;
    RtAnimKeyFrameHeader *keyFrame2;
} RtAnimInterpFrameHeader;

/* Access to the interpolated frames that follow the RtAnimInterpolator in memory. */
#define rtANIMGETINTERPFRAME(anim, nodeIndex) \
    ((void *)((RwUInt8 *)&(anim[1]) + ((nodeIndex) * anim->currentInterpKeyFrameSize)))

/* The key frame callback macros, in RenderWare 3.6's MACRO_START/MACRO_STOP (do { } while (0)) form. */
#define RtAnimKeyFrameApplyMacro(anim, out, in) \
    do \
    { \
        (anim)->keyFrameApplyCB((out), (in)); \
    } while (0)

#define RtAnimKeyFrameInterpolateMacro(anim, out, in1, in2, time) \
    do \
    { \
        (anim)->keyFrameInterpolateCB((out), (in1), (in2), (time), (anim->pCurrentAnim->customData)); \
    } while (0)

#define RtAnimKeyFrameBlendMacro(anim, out, in1, in2, fAlpha) \
    do \
    { \
        (anim)->keyFrameBlendCB((out), (in1), (in2), (fAlpha)); \
    } while (0)

#define RtAnimKeyFrameAddTogetherMacro(anim, out, in1, in2) \
    do \
    { \
        (anim)->keyFrameAddCB((out), (in1), (in2)); \
    } while (0)

#define RtAnimKeyFrameApply(animation, out, in) RtAnimKeyFrameApplyMacro(animation, out, in)
#define RtAnimKeyFrameInterpolate(animation, out, in1, in2, time) \
    RtAnimKeyFrameInterpolateMacro(animation, out, in1, in2, time)
#define RtAnimKeyFrameBlend(animation, out, in1, in2, alpha) RtAnimKeyFrameBlendMacro(animation, out, in1, in2, alpha)
#define RtAnimKeyFrameAddTogether(animation, out, in1, in2) RtAnimKeyFrameAddTogetherMacro(animation, out, in1, in2)

#ifdef __cplusplus
extern "C" {
#endif
/* in rtanim.c's order: gcc writes its small functions in their first declaration's order */
extern RtAnimAnimation *RtAnimAnimationStreamRead(RwStream *stream);
extern RwBool RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *animI, RtAnimAnimation *anim);
extern RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *interp, RwReal time);
extern RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *interp, RwReal time);
extern RwBool RtAnimAnimationMakeDelta(RtAnimAnimation *animation, RwInt32 numNodes, RwReal time);
extern RwBool RtAnimInterpolatorBlendSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1,
                                                     RtAnimInterpolator *inAnim2, RwReal alpha);
extern void RtAnimAnimationFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwBool RtAnimInitialize(void);
extern RwBool RtAnimRegisterInterpolationScheme(RtAnimInterpolatorInfo *interpInfo);
extern RtAnimInterpolatorInfo *RtAnimGetInterpolatorInfo(RwInt32 typeID);
extern RtAnimAnimation *RtAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration);
extern RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation);
extern RtAnimAnimation *RtAnimAnimationRead(const RwChar *filename);
extern RwBool RtAnimAnimationWrite(const RtAnimAnimation *animation, const RwChar *filename);
extern RwBool RtAnimAnimationStreamWrite(const RtAnimAnimation *animation, RwStream *stream);
extern RwInt32 RtAnimAnimationStreamGetSize(const RtAnimAnimation *animation);
extern RwInt32 RtAnimAnimationGetNumNodes(const RtAnimAnimation *animation);
extern RtAnimInterpolator *RtAnimInterpolatorCreate(RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);
extern void RtAnimInterpolatorDestroy(RtAnimInterpolator *anim);
extern RwBool RtAnimInterpolatorSetKeyFrameCallBacks(RtAnimInterpolator *anim, RwInt32 keyFrameTypeID);
extern void RtAnimInterpolatorSetAnimLoopCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, void *data);
extern void RtAnimInterpolatorSetAnimCallBack(RtAnimInterpolator *anim, RtAnimCallBack callBack, RwReal time,
                                              void *data);
extern RwBool RtAnimInterpolatorCopy(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim);
extern RwBool RtAnimInterpolatorSetCurrentTime(RtAnimInterpolator *anim, RwReal time);
extern RwBool RtAnimInterpolatorBlend(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1,
                                      RtAnimInterpolator *inAnim2, RwReal alpha);
extern RwBool RtAnimInterpolatorAddTogether(RtAnimInterpolator *outAnim, RtAnimInterpolator *inAnim1,
                                            RtAnimInterpolator *inAnim2);
extern RtAnimInterpolator *RtAnimInterpolatorCreateSubInterpolator(RtAnimInterpolator *parentAnim, RwInt32 startNode,
                                                                   RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);
extern RwBool RtAnimInterpolatorAddSubInterpolator(RtAnimInterpolator *outAnim, RtAnimInterpolator *mainAnim,
                                                   RtAnimInterpolator *subAnim);
extern void RtAnimBlendKeyFrameApply(void *result, void *voidIFrame);
#ifdef __cplusplus
}
#endif

#endif
