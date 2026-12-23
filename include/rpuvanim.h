/* RenderWare Graphics 3.6: our own header for the PS2 build, filled in as the game needs it. */
#ifndef RPUVANIM_H
#define RPUVANIM_H

#include "rpworld.h"
#include "rtanim.h"
#include "rtdict.h"

typedef RtAnimAnimation RpUVAnim;
typedef RtAnimInterpolator RpUVAnimInterpolator;

typedef enum RpUVAnimKeyFrameType
{
    rpUVANIMNUMKEYFRAMETYPES = -1,
    rpUVANIMLINEARKEYFRAMES = 0,
    rpUVANIMPARAMKEYFRAMES = 1
} RpUVAnimKeyFrameType;

#ifdef __cplusplus
extern "C" {
#endif

/* in rpuvanim.c's order: gcc writes its small functions in their first declaration's order */
extern void RpUVAnimSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwBool RpUVAnimPluginAttach(void);
extern RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration,
                                RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType);
extern RwBool RpUVAnimDestroy(RpUVAnim *anim);
extern RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim);
extern const RwChar *RpUVAnimGetName(const RpUVAnim *anim);
extern RpUVAnimInterpolator *RpMaterialUVAnimGetInterpolator(RpMaterial *material, RwUInt32 slot);
extern RpMaterial *RpMaterialUVAnimSetInterpolator(RpMaterial *material, RpUVAnimInterpolator *interp, RwUInt32 slot);
extern RpMaterial *RpMaterialUVAnimSetCurrentTime(RpMaterial *material, RwReal time);
extern RpMaterial *RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal deltaTime);
extern RpMaterial *RpMaterialUVAnimSubAnimTime(RpMaterial *material, RwReal deltaTime);
extern RwBool RpMaterialUVAnimExists(const RpMaterial *material);
extern RpMaterial *RpMaterialUVAnimApplyUpdate(RpMaterial *material);
extern RpMaterial *RpMaterialSetUVAnim(RpMaterial *material, RpUVAnim *anim, RwUInt32 slot);

extern RtDictSchema _rpUVAnimDictSchema;

#ifdef __cplusplus
}
#endif

#endif
