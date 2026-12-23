/* RenderWare Graphics 3.6 hierarchical animation plugin: our own header for the PS2 build, from the public API. */
#ifndef RPHANIM_H
#define RPHANIM_H

#include "rpworld.h"
#include "rtquat.h"
#include "rtanim.h"

#define RpHAnimAnimation RtAnimAnimation

typedef struct RpHAnimKeyFrame RpHAnimKeyFrame;
struct RpHAnimKeyFrame
{
    RpHAnimKeyFrame *prevFrame;
    RwReal time;
    RtQuat q;
    RwV3d t;
};
typedef struct RpHAnimInterpFrame
{
    RpHAnimKeyFrame *keyFrame1;
    RpHAnimKeyFrame *keyFrame2;
    RtQuat q;
    RwV3d t;
} RpHAnimInterpFrame;
typedef struct RpHAnimNodeInfo
{
    RwInt32 nodeID;
    RwInt32 nodeIndex;
    RwInt32 flags;
    RwFrame *pFrame;
} RpHAnimNodeInfo;

enum RpHAnimHierarchyFlag
{
    rpHANIMHIERARCHYSUBHIERARCHY = 0x01,
    rpHANIMHIERARCHYNOMATRICES = 0x02,
    rpHANIMHIERARCHYUPDATEMODELLINGMATRICES = 0x1000,
    rpHANIMHIERARCHYUPDATELTMS = 0x2000,
    rpHANIMHIERARCHYLOCALSPACEMATRICES = 0x4000,
    rpHANIMHIERARCHYFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpHAnimHierarchyFlag RpHAnimHierarchyFlag;
#define rpHANIMPOPPARENTMATRIX 0x01
#define rpHANIMPUSHPARENTMATRIX 0x02

typedef struct RpHAnimHierarchy RpHAnimHierarchy;
struct RpHAnimHierarchy
{
    RwInt32 flags;
    RwInt32 numNodes;
    RwMatrix *pMatrixArray;
    void *pMatrixArrayUnaligned;
    RpHAnimNodeInfo *pNodeInfo;
    RwFrame *parentFrame;
    RpHAnimHierarchy *parentHierarchy;
    RwInt32 rootParentOffset;
    RtAnimInterpolator *currentAnim;
};

#define rpHANIMSTDKEYFRAMETYPEID 0x1

/* RpHAnimKeyFrameApply's body, which RpHAnimHierarchyUpdateMatrices inlines for the standard key frames */
#define RpHAnimKeyFrameToMatrixMacro(_matrix, _voidIFrame) \
    do \
    { \
        RpHAnimInterpFrame *iFrame = (RpHAnimInterpFrame *)(_voidIFrame); \
        RtQuatUnitConvertToMatrix(&iFrame->q, (_matrix)); \
        (_matrix)->pos.x = iFrame->t.x; \
        (_matrix)->pos.y = iFrame->t.y; \
        (_matrix)->pos.z = iFrame->t.z; \
    } while (0)

#ifdef __cplusplus
extern "C" {
#endif
extern void RpHAnimHierarchySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RpHAnimHierarchy *RpHAnimHierarchyCreate(RwInt32 numNodes, RwUInt32 *nodeFlags, RwInt32 *nodeIDs,
                                                RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);
extern RpHAnimHierarchy *RpHAnimHierarchyCreateFromHierarchy(RpHAnimHierarchy *hierarchy,
                                                             RpHAnimHierarchyFlag flags,
                                                             RwInt32 maxInterpKeyFrameSize);
extern RpHAnimHierarchy *RpHAnimHierarchyDestroy(RpHAnimHierarchy *hierarchy);
extern RpHAnimHierarchy *RpHAnimHierarchyCreateSubHierarchy(RpHAnimHierarchy *parentHierarchy, RwInt32 startNode,
                                                            RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);
extern RpHAnimHierarchy *RpHAnimHierarchyAttach(RpHAnimHierarchy *hierarchy);
extern RpHAnimHierarchy *RpHAnimHierarchyDetach(RpHAnimHierarchy *hierarchy);
extern RpHAnimHierarchy *RpHAnimHierarchyAttachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex);
extern RpHAnimHierarchy *RpHAnimHierarchyDetachFrameIndex(RpHAnimHierarchy *hierarchy, RwInt32 nodeIndex);
extern RwBool RpHAnimFrameSetHierarchy(RwFrame *frame, RpHAnimHierarchy *hierarchy);
extern RpHAnimHierarchy *RpHAnimFrameGetHierarchy(RwFrame *frame);
/* a function on the PS2, not RW's non-debug macro: CPed::AddWeaponModel calls it (198890, jal 39e610: lw v0,8(a0)) */
extern RwMatrix *RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy *hierarchy);
extern RwBool RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy *hierarchy);
extern RwInt32 RpHAnimIDGetIndex(RpHAnimHierarchy *hierarchy, RwInt32 ID);
extern RwBool RpHAnimPluginAttach(void);
extern RwBool RpHAnimFrameSetID(RwFrame *frame, RwInt32 id);
extern RwInt32 RpHAnimFrameGetID(RwFrame *frame);
extern void RpHAnimKeyFrameBlend(void *voidOut, void *voidIn1, void *voidIn2, RwReal alpha);
extern void RpHAnimKeyFrameInterpolate(void *voidOut, void *voidIn1, void *voidIn2, RwReal time, void *customData);
extern void RpHAnimKeyFrameAdd(void *voidOut, void *voidIn1, void *voidIn2);
extern void RpHAnimKeyFrameMulRecip(void *voidFrame, void *voidStart);
extern RtAnimAnimation *RpHAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *animation);
extern RwBool RpHAnimKeyFrameStreamWrite(const RtAnimAnimation *animation, RwStream *stream);
extern RwInt32 RpHAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation);
#ifdef __cplusplus
}
#endif

#endif
