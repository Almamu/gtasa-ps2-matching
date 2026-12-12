#ifndef UVANIMPRIVATE_H
#define UVANIMPRIVATE_H

#include <rpworld.h>
#include <rtanim.h>

typedef RtAnimAnimation RpUVAnim;
typedef RtAnimInterpolator RpUVAnimInterpolator;

enum
{
    rwID_UVANIMPLUGIN = 0x135,
    RP_UVANIM_APPLIEDCHANNELS = 2,
    RP_UVANIM_MAXSLOTS = 8,
    RP_UVANIM_MAXNAME = 32
};

typedef struct RpUVAnimMaterialExtension
{
    RwMatrix *uv[RP_UVANIM_APPLIEDCHANNELS];
    RpUVAnimInterpolator *interp[RP_UVANIM_MAXSLOTS];
} RpUVAnimMaterialExtension;

typedef struct RpUVAnimMaterialGlobalVars
{
    RwInt32 engineOffset;
} RpUVAnimMaterialGlobalVars;

typedef struct _rpUVAnimCustomData
{
    RwChar name[RP_UVANIM_MAXNAME];
    RwUInt32 nodeToUVChannelMap[RP_UVANIM_MAXSLOTS];
    RwInt32 refCount;
} _rpUVAnimCustomData;

extern RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobals;
extern RtAnimInterpolatorInfo _rpUVAnimLinearInterpolatorInfo;
extern RtAnimInterpolatorInfo _rpUVAnimParamInterpolatorInfo;
extern RwInt32 _rpUVAnimCustomDataFreeListBlockSize;
extern RwInt32 _rpUVAnimCustomDataFreeListPreallocBlocks;
extern RwFreeList *_rpUVAnimCustomDataFreeList;

/* the material's UV animation extension, at the offset the plugin was registered with */
#define MATERIALUVANIMEXTFROMMATERIAL(material) \
    ((RpUVAnimMaterialExtension *)(((RwUInt8 *)(material)) + RpUVAnimMaterialGlobals.engineOffset))
#define MATERIALUVANIMEXTFROMCONSTMATERIAL(material) \
    ((const RpUVAnimMaterialExtension *)(((const RwUInt8 *)(material)) + RpUVAnimMaterialGlobals.engineOffset))

#ifdef __cplusplus
extern "C" {
#endif

_rpUVAnimCustomData *_rpUVAnimCustomDataStreamRead(RwStream *stream);
const _rpUVAnimCustomData *_rpUVAnimCustomDataStreamWrite(const _rpUVAnimCustomData *customData, RwStream *stream);
RwUInt32 _rpUVAnimCustomDataStreamGetSize(const _rpUVAnimCustomData *customData);
RwBool RpUVAnimDestroy(RpUVAnim *anim);
RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim);
const RwChar *RpUVAnimGetName(const RpUVAnim *anim);
RpUVAnimInterpolator *RpMaterialUVAnimGetInterpolator(RpMaterial *material, RwUInt32 slot);
RpMaterial *RpMaterialUVAnimSetInterpolator(RpMaterial *material, RpUVAnimInterpolator *interp, RwUInt32 slot);

#ifdef __cplusplus
}
#endif

#endif
