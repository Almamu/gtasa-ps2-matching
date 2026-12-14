#include <rpskin.h>

typedef struct SkinBoneData
{
    RwUInt32 numBones;
    RwUInt32 numUsedBones;
    RwUInt8 *usedBoneList;
    RwMatrix *invBoneToSkinMat;
} SkinBoneData;

typedef struct SkinVertexMaps
{
    RwUInt32 maxWeights;
    RwUInt32 *matrixIndices;
    RwMatrixWeights *matrixWeights;
} SkinVertexMaps;

struct RpSkin
{
    SkinBoneData boneData;
    SkinVertexMaps vertexMaps;
    /* The PS2 split query reads the mesh count at offset 0x30 (0x00374910). */
    RwUInt8 reserved[0x14];
    RwUInt32 numSplitMeshes;
};

typedef struct SkinAtomicData
{
    RpHAnimHierarchy *hierarchy;
} SkinAtomicData;

typedef struct SkinGlobals
{
    RwInt32 engineOffset;
    RwInt32 atomicOffset;
    RwInt32 geometryOffset;
} SkinGlobals;

extern SkinGlobals D_006011C0;
extern RwInt32 D_00667B34;
extern RwInt32 D_00667B38;

#define RPSKINATOMICGETDATA(atomic) RWPLUGINOFFSET(SkinAtomicData, (atomic), D_006011C0.atomicOffset)
#define RPSKINATOMICGETCONSTDATA(atomic) RWPLUGINOFFSET(const SkinAtomicData, (atomic), D_006011C0.atomicOffset)
#define RPSKINGEOMETRYGETDATA(geometry) RWPLUGINOFFSET(RpSkin *, (geometry), D_006011C0.geometryOffset)

void RpSkinSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    D_00667B34 = blockSize;
    D_00667B38 = numBlocksToPrealloc;
}

RpAtomic *RpSkinAtomicSetHAnimHierarchy(RpAtomic *atomic, RpHAnimHierarchy *hierarchy)
{
    RPSKINATOMICGETDATA(atomic)->hierarchy = hierarchy;
    return atomic;
}

RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy(const RpAtomic *atomic)
{
    return RPSKINATOMICGETCONSTDATA(atomic)->hierarchy;
}

RpSkin *RpSkinGeometryGetSkin(RpGeometry *geometry)
{
    return *RPSKINGEOMETRYGETDATA(geometry);
}

RwUInt32 RpSkinGetNumBones(RpSkin *skin)
{
    return skin->boneData.numBones;
}

const RwMatrixWeights *RpSkinGetVertexBoneWeights(RpSkin *skin)
{
    return skin->vertexMaps.matrixWeights;
}

const RwUInt32 *RpSkinGetVertexBoneIndices(RpSkin *skin)
{
    return skin->vertexMaps.matrixIndices;
}

const RwMatrix *RpSkinGetSkinToBoneMatrices(RpSkin *skin)
{
    return skin->boneData.invBoneToSkinMat;
}

RwBool RpSkinIsSplit(RpSkin *skin)
{
    return skin->numSplitMeshes > 0;
}

void *SkinGeometryConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    *RPSKINGEOMETRYGETDATA(object) = NULL;
    return object;
}

void *SkinGeometryCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    return dstObject;
}

void *SkinAtomicConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    RPSKINATOMICGETDATA(object)->hierarchy = NULL;
    return object;
}

void *SkinAtomicDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    SkinAtomicData *atomicData = RPSKINATOMICGETDATA(object);

    if (atomicData->hierarchy)
    {
        atomicData->hierarchy = NULL;
    }

    return object;
}

void *SkinAtomicCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    RPSKINATOMICGETDATA(dstObject)->hierarchy = RPSKINATOMICGETCONSTDATA(srcObject)->hierarchy;
    return dstObject;
}
