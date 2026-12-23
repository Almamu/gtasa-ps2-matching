/* RenderWare Graphics 3.6 skin plugin: our own header for the PS2 build, written from the public API. */
#ifndef RPSKIN_H
#define RPSKIN_H

#include "rphanim.h"

typedef struct RpSkin RpSkin;
typedef struct RwMatrixWeights { RwReal w0, w1, w2, w3; } RwMatrixWeights;
enum RpSkinType
{
    rpNASKINTYPE = 0,
    rpSKINTYPEGENERIC = 1,
    rpSKINTYPEMATFX = 2,
    rpSKINTYPETOON = 3,
    rpSKINTYPEMATFXTOON = 4,
    rpSKINTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpSkinType RpSkinType;

#ifdef __cplusplus
extern "C" {
#endif
extern void RpSkinSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwBool RpSkinPluginAttach(void);
extern RpAtomic *RpSkinAtomicSetHAnimHierarchy(RpAtomic *atomic, RpHAnimHierarchy *hierarchy);
extern RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy(const RpAtomic *atomic);
extern RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin);
extern RpSkin *RpSkinGeometryGetSkin(RpGeometry *geometry);
extern RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *vertexWeights,
                            RwUInt32 *vertexIndices, RwMatrix *inverseMatrices);
extern RpSkin *RpSkinDestroy(RpSkin *skin);
extern RwUInt32 RpSkinGetNumBones(RpSkin *skin);
extern const RwMatrixWeights *RpSkinGetVertexBoneWeights(RpSkin *skin);
extern const RwUInt32 *RpSkinGetVertexBoneIndices(RpSkin *skin);
extern const RwMatrix *RpSkinGetSkinToBoneMatrices(RpSkin *skin);
extern RwBool RpSkinIsSplit(RpSkin *skin);
extern RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type);
extern RpSkinType RpSkinAtomicGetType(RpAtomic *atomic);
#ifdef __cplusplus
}
#endif

#endif
