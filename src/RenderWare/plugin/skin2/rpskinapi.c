#include <rpskin.h>

#include <string.h>

#include "../../src/plcore/batkreg.h"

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

typedef struct SkinSplitData
{
    RwUInt32 boneLimit;
    RwUInt32 numMeshes;
    RwUInt32 numRLE;
    RwUInt8 *matrixRemapIndices;
    RwUInt8 *meshRLECount;
    RwUInt8 *meshRLE;
} SkinSplitData;

struct RpSkin
{
    SkinBoneData boneData;
    SkinVertexMaps vertexMaps;
    /* The PS2 split data begins at 0x2C (0x003735CC). */
    RwUInt8 platformData[0x10];
    SkinSplitData skinSplitData;
    void *unaligned;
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
    RwMatrix *alignedMatrixCache;
    void *unalignedMatrixCache;
    RwUInt32 numMatrices;
    RwFreeList *freeList;
    RwModuleInfo module;
} SkinGlobals;

extern SkinGlobals D_006011C0;
extern RwInt32 D_00667B34;
extern RwInt32 D_00667B38;
extern RwFreeList D_0082A900;

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwID_SKINPLUGIN = 0x116,
    rwID_MATERIALEFFECTSPLUGIN = 0x120,
    rwID_TOONPLUGIN = 0x12E,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rpSKINPIPELINESKINGENERIC = 1,
    rpSKINPIPELINESKINMATFX = 2,
    rpSKINPIPELINESKINTOON = 4,
    rpSKINMAXBONES = 256
};

enum
{
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwPLATFORM_PS2 = 4,
    E_RW_BADVERSION = 0x80000004u
};

extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 blockSize, RwInt32 alignment,
                               RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);

#define RPSKINATOMICGETDATA(atomic) RWPLUGINOFFSET(SkinAtomicData, (atomic), D_006011C0.atomicOffset)
#define RPSKINATOMICGETCONSTDATA(atomic) RWPLUGINOFFSET(const SkinAtomicData, (atomic), D_006011C0.atomicOffset)
#define RPSKINGEOMETRYGETDATA(geometry) RWPLUGINOFFSET(RpSkin *, (geometry), D_006011C0.geometryOffset)

/* The native skin allocator accepts optional used-bone and weight counts. */
extern RpSkin *func_00373708(RwUInt32 numVertices, RwUInt32 numBones, RwUInt32 numUsedBones,
                             RwUInt32 maxWeights, RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices,
                             RwMatrix *inverseMatrices);

RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *vertexWeights,
                     RwUInt32 *vertexIndices, RwMatrix *inverseMatrices)
{
    return func_00373708(numVertices, numBones, 0, 0, vertexWeights, vertexIndices, inverseMatrices);
}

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
    return skin->skinSplitData.numMeshes > 0;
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

extern RpGeometry *func_00374E30(RpGeometry *geometry);
RwBool _rpSkinSplitDataDestroy(RpSkin *skin)
{
    SkinSplitData *skinSplitData = &skin->skinSplitData;

    if (skinSplitData->matrixRemapIndices)
    {
        RwFree(skinSplitData->matrixRemapIndices);
    }

    skinSplitData->boneLimit = 0;
    skinSplitData->numMeshes = 0;
    skinSplitData->numRLE = 0;
    skinSplitData->matrixRemapIndices = NULL;
    skinSplitData->meshRLECount = NULL;
    skinSplitData->meshRLE = NULL;
    return TRUE;
}

RwUInt8 *_rpSkinGetMeshBoneRemapIndices(RpSkin *skin)
{
    return skin->skinSplitData.matrixRemapIndices;
}

RwUInt8 *_rpSkinGetMeshBoneRLECount(RpSkin *skin)
{
    return skin->skinSplitData.meshRLECount;
}

RwUInt8 *_rpSkinGetMeshBoneRLE(RpSkin *skin)
{
    return skin->skinSplitData.meshRLE;
}

extern RwStream *func_00332F40(RwStream *stream, const RwInt32 *data, RwUInt32 size);

RwStream *_rpSkinSplitDataStreamWrite(RwStream *stream, const RpSkin *skin)
{
    RwInt32 streamSize;
    const SkinSplitData *skinSplitData;

    skinSplitData = &skin->skinSplitData;

    if (!func_00332F40(stream, (const RwInt32 *)&skinSplitData->boneLimit, sizeof(RwInt32)))
        return NULL;

    if (!func_00332F40(stream, (const RwInt32 *)&skinSplitData->numMeshes, sizeof(RwInt32)))
        return NULL;

    if (!func_00332F40(stream, (const RwInt32 *)&skinSplitData->numRLE, sizeof(RwInt32)))
        return NULL;

    if (skin->skinSplitData.numMeshes != 0)
    {
        streamSize = skin->boneData.numBones + skinSplitData->numMeshes * 2 + skinSplitData->numRLE * 2;
        if (!RwStreamWrite(stream, skinSplitData->matrixRemapIndices, streamSize))
            return NULL;
    }

    return stream;
}

RwInt32 _rpSkinSplitDataStreamGetSize(const RpSkin *skin)
{
    RwUInt32 streamSize;

    streamSize = sizeof(RwInt32) * 3; /* the split data's three ints */

    if (skin->skinSplitData.numMeshes != 0)
        streamSize += skin->boneData.numBones + skin->skinSplitData.numMeshes * 2 + skin->skinSplitData.numRLE * 2;

    return streamSize;
}

RpSkin *RpSkinDestroy(RpSkin *skin)
{
    if (skin->unaligned)
    {
        RwFree(skin->unaligned);
    }

    _rpSkinSplitDataDestroy(skin);
    RWSRCGLOBAL(memoryFree)(D_006011C0.freeList, skin);
    return NULL;
}

RpGeometry *_rpSkinDeinitialize(RpGeometry *geometry)
{
    return geometry;
}

RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin)
{
    RpSkin *oldSkin = *RPSKINGEOMETRYGETDATA(geometry);

    if (skin != oldSkin)
    {
        if (oldSkin)
        {
            _rpSkinDeinitialize(geometry);
        }

        *RPSKINGEOMETRYGETDATA(geometry) = skin;
        if (skin && !func_00374E30(geometry))
        {
            return NULL;
        }
    }

    return geometry;
}

/* _rpSkinPipelinesAttach, in the PS2 pipeline file */
extern RpAtomic *func_00375458(RpAtomic *atomic, RpSkinType type);
extern RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID);

static inline RwBool MatfxPluginIsAttached(void)
{
    return RwEngineGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN) != -1;
}

static inline RwBool ToonPluginIsAttached(void)
{
    return RwEngineGetPluginOffset(rwID_TOONPLUGIN) != -1;
}

static inline RpAtomic *SkinAtomicAttachBestPipeForAttachedPlugins(RpAtomic *atomic, RpSkinType type)
{
    if (!MatfxPluginIsAttached() && type == rpSKINTYPEMATFX)
        type = rpSKINTYPEGENERIC;
    else if (!ToonPluginIsAttached() && type == rpSKINTYPETOON)
        type = rpSKINTYPEGENERIC;

    return func_00375458(atomic, type);
}

RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type)
{
    return SkinAtomicAttachBestPipeForAttachedPlugins(atomic, type);
}

RpSkinType RpSkinAtomicGetType(RpAtomic *atomic)
{
    RxPipeline *pipeline = atomic->pipeline;

    RpSkinType type = rpNASKINTYPE;

    if (pipeline->pluginId == rwID_SKINPLUGIN)
    {
        type = (RpSkinType)pipeline->pluginData;
    }

    return type;
}

void *SkinGeometryDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *geometry = (RpGeometry *)object;
    RpSkin *skin = *RPSKINGEOMETRYGETDATA(geometry);

    if (skin)
    {
        _rpSkinDeinitialize(geometry);
        *RPSKINGEOMETRYGETDATA(geometry) = RpSkinDestroy(skin);
    }

    return object;
}

RwStream *SkinAtomicWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                          RwInt32 sizeInObject)
{
    return stream;
}

RwInt32 SkinAtomicGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return 0;
}

RwBool _rpSkinPipelinesCreate(RwUInt32 pipelines)
{
    return TRUE;
}

RwBool _rpSkinPipelinesDestroy(void)
{
    return TRUE;
}

RwMatrix *_rpSkinGetAlignedMatrixCache(void)
{
    return D_006011C0.alignedMatrixCache;
}

void *SkinOpen(void *instance, RwInt32 offset, RwInt32 pluginSize)
{
    if (D_006011C0.module.numInstances == 0)
    {
        RwUInt32 pipes;
        RwUInt32 size;

        pipes = rpSKINPIPELINESKINGENERIC;

        if (RwEngineGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN) != -1)
        {
            pipes |= rpSKINPIPELINESKINMATFX;
        }

        if (RwEngineGetPluginOffset(rwID_TOONPLUGIN) != -1)
        {
            pipes |= rpSKINPIPELINESKINTOON;
        }

        _rpSkinPipelinesCreate(pipes);

        D_006011C0.freeList =
            func_00335D38(sizeof(RpSkin), D_00667B34, sizeof(RwUInt32), D_00667B38, &D_0082A900,
                          rwID_SKINPLUGIN | rwMEMHINTDUR_GLOBAL);

        size = sizeof(RwMatrix) * rpSKINMAXBONES + 15;
        D_006011C0.unalignedMatrixCache = RwMalloc(size, rwID_SKINPLUGIN | rwMEMHINTDUR_GLOBAL);
        memset(D_006011C0.unalignedMatrixCache, 0, size);
        D_006011C0.alignedMatrixCache = (RwMatrix *)(((RwUInt32)D_006011C0.unalignedMatrixCache + 15) & ~15);
    }

    D_006011C0.module.numInstances++;

    return instance;
}

/* SkinClose retains its address-based linker name. */
void *func_00374AC8(void *instance, RwInt32 offset, RwInt32 size)
{
    SkinGlobals *globals = &D_006011C0;

    if (--globals->module.numInstances == 0)
    {
        _rpSkinPipelinesDestroy();
        RwFreeListDestroy(globals->freeList);
        globals->freeList = NULL;

        RwFree(globals->unalignedMatrixCache);
        globals->unalignedMatrixCache = NULL;
    }

    return instance;
}
extern RwStream *func_003742A0(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size);
extern RwStream *func_00373E30(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size);
/* _rpSkinGeometryNativeSize retains its address-based linker name. */
RwInt32 func_003753F8(const RpGeometry *geometry)
{
    const RpSkin *skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, D_006011C0.geometryOffset);
    RwInt32 size;
    RwInt32 splitSize;

    /* The native writer at 0x003750C0 streams a chunk header, platform ID and packed skin info. */
    size = rwCHUNKHEADERSIZE + sizeof(RwUInt32) * 2;
    size += sizeof(RwMatrix) * skin->boneData.numBones;
    size += skin->boneData.numUsedBones;
    splitSize = _rpSkinSplitDataStreamGetSize(skin);
    size += sizeof(skin->platformData);

    return size + splitSize;
}

static inline RpAtomic *SkinAtomicSetup(RpAtomic *atomic, RpSkinType type)
{
    RpGeometry *geometry;

    geometry = RpAtomicGetGeometry(atomic);

    if (geometry)
    {
        RpSkin *skin;

        skin = RpSkinGeometryGetSkin(geometry);

        if (skin)
        {
            SkinAtomicAttachBestPipeForAttachedPlugins(atomic, type);
        }
    }

    return atomic;
}

/* SkinAtomicAlways (name invented, from the PC build's rpskin.c) */
RwBool func_00374C20(void *object, RwInt32 offset, RwInt32 size)
{
    RpSkinType type;
    RpAtomic *atomic;

    atomic = (RpAtomic *)object;
    type = rpSKINTYPEGENERIC;

    /* matfx's atomic data starts with its enabled flag (RpMatFXAtomicQueryEffects, read through the plugin offset) */
    if (MatfxPluginIsAttached())
    {
        if (*RWPLUGINOFFSET(RwUInt8, atomic, RpAtomicGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN)))
            type = rpSKINTYPEMATFX;
    }

    SkinAtomicSetup(atomic, type);

    return TRUE;
}

/* SkinAtomicRights (name invented, from the PC build's rpskin.c) */
RwBool func_00374CF0(void *object, RwInt32 offset, RwInt32 size, RwUInt32 extraData)
{
    RpAtomic *atomic;
    RpSkinType type;

    atomic = (RpAtomic *)object;
    type = (RpSkinType)extraData;

    SkinAtomicSetup(atomic, type);

    return TRUE;
}

/* The PS2 skinning code reads a vertex's bone index from the low bits of its weights: each used weight's low 10 bits
   are replaced with (bone index + 1) * 4 (the bone remapped through the split data's matrix remap indices when the
   skin is split) and an unused weight is cleared. The platform data counts the vertices by their number of weights. */
#define SKINWEIGHTCOUNTS(skin) ((RwUInt32 *)(skin)->platformData)
#define SKINWEIGHTINDEXMASK 0x3FF
#define SKINWEIGHTSETINDEX(bits, index) (((bits) & ~SKINWEIGHTINDEXMASK) | (((index) + 1) << 2))

/* _rpSkinInitialize. Not matched yet: the same code as the original but for the register allocation of the loops
   (the original keeps each weight's bits and bone index in v1 and v0); like func_003750C0 it looks to belong to the
   PS2 file, whose build options may differ. */
RpGeometry *func_00374E30(RpGeometry *geometry)
{
    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        RpSkin *skin;
        RwUInt32 numVertices;
        RwUInt32 *weights;
        RwUInt8 *indices;
        RwUInt32 bits;
        RwUInt32 index;
        RwUInt32 i;

        skin = RpSkinGeometryGetSkin(geometry);

        numVertices = RpGeometryGetNumVertices(geometry);
        weights = (RwUInt32 *)skin->vertexMaps.matrixWeights;
        indices = (RwUInt8 *)skin->vertexMaps.matrixIndices;

        SKINWEIGHTCOUNTS(skin)[0] = 0;
        SKINWEIGHTCOUNTS(skin)[1] = 0;
        SKINWEIGHTCOUNTS(skin)[2] = 0;
        SKINWEIGHTCOUNTS(skin)[3] = 0;

        if (skin->skinSplitData.numMeshes == 0)
        {
            for (i = 0; i < numVertices; i++)
            {
                RwUInt32 *count = &SKINWEIGHTCOUNTS(skin)[0];

                weights[0] = SKINWEIGHTSETINDEX(weights[0], indices[0]);

                bits = weights[1] & ~SKINWEIGHTINDEXMASK;
                index = indices[1];
                if (((RwMatrixWeights *)weights)->w1 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (index + 1) << 2;
                    count++;
                }
                weights[1] = bits;

                bits = weights[2] & ~SKINWEIGHTINDEXMASK;
                index = indices[2];
                if (((RwMatrixWeights *)weights)->w2 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (index + 1) << 2;
                    count++;
                }
                weights[2] = bits;

                bits = weights[3] & ~SKINWEIGHTINDEXMASK;
                index = indices[3];
                if (((RwMatrixWeights *)weights)->w3 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (index + 1) << 2;
                    count++;
                }
                weights[3] = bits;

                (*count)++;

                weights += 4;
                indices += 4;
            }
        }
        else
        {
            for (i = 0; i < numVertices; i++)
            {
                RwUInt32 *count = &SKINWEIGHTCOUNTS(skin)[0];

                weights[0] = SKINWEIGHTSETINDEX(weights[0], skin->skinSplitData.matrixRemapIndices[indices[0]]);

                bits = weights[1] & ~SKINWEIGHTINDEXMASK;
                index = indices[1];
                if (((RwMatrixWeights *)weights)->w1 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (skin->skinSplitData.matrixRemapIndices[index] + 1) << 2;
                    count++;
                }
                weights[1] = bits;

                bits = weights[2] & ~SKINWEIGHTINDEXMASK;
                index = indices[2];
                if (((RwMatrixWeights *)weights)->w2 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (skin->skinSplitData.matrixRemapIndices[index] + 1) << 2;
                    count++;
                }
                weights[2] = bits;

                bits = weights[3] & ~SKINWEIGHTINDEXMASK;
                index = indices[3];
                if (((RwMatrixWeights *)weights)->w3 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (skin->skinSplitData.matrixRemapIndices[index] + 1) << 2;
                    count++;
                }
                weights[3] = bits;

                (*count)++;

                weights += 4;
                indices += 4;
            }
        }
    }

    return geometry;
}

/* _rwStreamWriteVersionedChunkHeader */
extern RwStream *func_00332E50(RwStream *stream, RwInt32 type, RwInt32 size, RwUInt32 version, RwUInt32 buildNum);

/* _rpSkinGeometryNativeWrite (named after _rpSkinGeometryNativeRead). Not matched yet: the original has
   func_003753F8 inlined here (and keeps its size + 16 apart from the - 12 of the chunk header), while
   SkinGeometrySize calls it, so the two look to come from different files (the PS2 code, 0x00374E30-0x00375458,
   built with inlining), not this one unit. */
RwStream *func_003750C0(RwStream *stream, const RpGeometry *geometry)
{
    RwUInt32 platformID;
    RwUInt32 skinInfo;
    const RpSkin *skin;
    RwInt32 size;

    platformID = rwPLATFORM_PS2;

    size = func_003753F8(geometry);

    if (!func_00332E50(stream, rwID_STRUCT, size - rwCHUNKHEADERSIZE, rwLIBRARYCURRENTVERSION, 0xFFFF))
        return NULL;

    if (!func_00332F40(stream, (const RwInt32 *)&platformID, sizeof(platformID)))
        return NULL;

    skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, D_006011C0.geometryOffset);

    skinInfo = ((skin->vertexMaps.maxWeights << 16) & 0xFF0000) | ((skin->boneData.numUsedBones << 8) & 0xFF00) |
               (RwUInt8)skin->boneData.numBones;

    if (!func_00332F40(stream, (const RwInt32 *)&skinInfo, sizeof(skinInfo)))
        return NULL;

    if (!RwStreamWrite(stream, skin->boneData.usedBoneList, skin->boneData.numUsedBones))
        return NULL;

    if (!RwStreamWrite(stream, skin->boneData.invBoneToSkinMat, sizeof(RwMatrix) * skin->boneData.numBones))
        return NULL;

    if (!func_00332F40(stream, (const RwInt32 *)skin->platformData, sizeof(skin->platformData)))
        return NULL;

    if (!_rpSkinSplitDataStreamWrite(stream, skin))
        return NULL;

    return stream;
}

/* SkinGeometryWrite (name invented, from the PC build's rpskin.c) */
RwStream *func_00373D00(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                        RwInt32 sizeInObject)
{
    const RpGeometry *geometry;
    const RpSkin *skin;

    geometry = (const RpGeometry *)object;
    skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, D_006011C0.geometryOffset);

    if (skin != NULL)
    {
        RwUInt32 skinInfo;
        RwUInt32 numVertices;

        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            numVertices = RpGeometryGetNumVertices(geometry);

            skinInfo = ((skin->vertexMaps.maxWeights << 16) & 0xFF0000) | ((skin->boneData.numUsedBones << 8) & 0xFF00) |
                       (RwUInt8)skin->boneData.numBones;

            if (!func_00332F40(stream, (RwInt32 *)&skinInfo, sizeof(RwUInt32)))
                return NULL;

            if (!RwStreamWrite(stream, skin->boneData.usedBoneList, skin->boneData.numUsedBones))
                return NULL;

            if (!func_00332F40(stream, (const RwInt32 *)skin->vertexMaps.matrixIndices, sizeof(RwUInt32) * numVertices))
                return NULL;

            if (!RwStreamWriteReal(stream, (const RwReal *)skin->vertexMaps.matrixWeights,
                                   sizeof(RwMatrixWeights) * numVertices))
                return NULL;

            if (!RwStreamWriteReal(stream, (const RwReal *)skin->boneData.invBoneToSkinMat,
                                   sizeof(RwMatrix) * skin->boneData.numBones))
                return NULL;

            if (!_rpSkinSplitDataStreamWrite(stream, skin))
                return NULL;
        }
        else
        {
            if (!func_003750C0(stream, geometry))
                return NULL;
        }
    }

    return stream;
}

RwInt32 SkinGeometrySize(const void *object, RwInt32 offset, RwInt32 bytes)
{
    const RpGeometry *geometry;
    const RpSkin *skin;
    RwInt32 size = 0;

    geometry = (const RpGeometry *)object;
    skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, D_006011C0.geometryOffset);

    if (skin != NULL)
    {
        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            RwUInt32 numVertices;

            numVertices = RpGeometryGetNumVertices(geometry);

            size = sizeof(RwUInt32) + skin->boneData.numUsedBones;
            size += sizeof(RwUInt32) * numVertices;
            size += sizeof(RwMatrixWeights) * numVertices;
            size += sizeof(RwMatrix) * skin->boneData.numBones;

            size += _rpSkinSplitDataStreamGetSize(skin);
        }
        else
        {
            size = func_003753F8(geometry);
        }
    }

    return size;
}

extern RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack callback);

RwBool RpSkinPluginAttach(void)
{
    D_006011C0.engineOffset = RwEngineRegisterPlugin(0, rwID_SKINPLUGIN, SkinOpen, func_00374AC8);

    D_006011C0.atomicOffset = RpAtomicRegisterPlugin(sizeof(SkinAtomicData), rwID_SKINPLUGIN, SkinAtomicConstructor,
                                                         SkinAtomicDestructor, SkinAtomicCopy);

    RpAtomicRegisterPluginStream(rwID_SKINPLUGIN, func_003742A0, SkinAtomicWrite, SkinAtomicGetSize);

    RpAtomicSetStreamAlwaysCallBack(rwID_SKINPLUGIN, func_00374C20);

    RpAtomicSetStreamRightsCallBack(rwID_SKINPLUGIN, func_00374CF0);

    D_006011C0.geometryOffset = RpGeometryRegisterPlugin(sizeof(RpSkin *), rwID_SKINPLUGIN, SkinGeometryConstructor,
                                                             SkinGeometryDestructor, SkinGeometryCopy);

    RpGeometryRegisterPluginStream(rwID_SKINPLUGIN, func_00373E30, func_00373D00, SkinGeometrySize);

    return TRUE;
}

extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 size);

inline RpSkin *_rpSkinSplitDataCreate(RpSkin *skin, RwUInt32 boneLimit, RwUInt32 numMatrices, RwUInt32 numMeshes,
                                    RwUInt32 numRLE)
{
    SkinSplitData *skinSplitData;
    RwUInt32 size;
    RwUInt32 meshBytes;
    RwUInt8 *meshRLECount;

    skinSplitData = &skin->skinSplitData;

    _rpSkinSplitDataDestroy(skin);

    /* one buffer: the matrix remap indices, then two bytes per mesh (the RLE counts) and two per RLE entry */
    meshBytes = numMeshes * 2;
    size = numMatrices + meshBytes + numRLE * 2;
    skinSplitData->matrixRemapIndices = (RwUInt8 *)RwMalloc(size, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    if (skinSplitData->matrixRemapIndices == NULL)
        return NULL;

    memset(skinSplitData->matrixRemapIndices, 0, size);

    meshRLECount = &skinSplitData->matrixRemapIndices[numMatrices];
    skinSplitData->boneLimit = boneLimit;
    skinSplitData->numMeshes = numMeshes;
    skinSplitData->numRLE = numRLE;
    skinSplitData->meshRLECount = meshRLECount;
    skinSplitData->meshRLE = &meshRLECount[meshBytes];

    return skin;
}

RwStream *_rpSkinSplitDataStreamRead(RwStream *stream, RpSkin *skin)
{
    RwInt32 streamSize, numMeshes, numRLE, boneLimit;
    SkinSplitData *skinSplitData;

    skinSplitData = &skin->skinSplitData;

    if (!func_00332FE0(stream, &boneLimit, sizeof(RwInt32)))
        return NULL;

    if (!func_00332FE0(stream, &numMeshes, sizeof(RwInt32)))
        return NULL;

    if (!func_00332FE0(stream, &numRLE, sizeof(RwInt32)))
        return NULL;

    if (numMeshes > 0)
    {
        if (!_rpSkinSplitDataCreate(skin, boneLimit, skin->boneData.numBones, numMeshes, numRLE))
            return NULL;

        streamSize = skin->boneData.numBones + skinSplitData->numMeshes * 2 + skinSplitData->numRLE * 2;
        if (!RwStreamRead(stream, skinSplitData->matrixRemapIndices, streamSize))
        {
            /* The failed read frees the embedded split-data address (0x00373478). */
            RwFree(skinSplitData);
            return NULL;
        }
    }

    return stream;
}

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define SetSkinError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_SKINPLUGIN; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
    } while (0)

RwStream *_rpSkinGeometryNativeRead(RwStream *stream, RpGeometry *geometry)
{
    RwUInt32 size, version;
    RwUInt32 platformID;
    RwUInt32 skinInfo;
    RpSkin *skin;
    RwUInt32 matrixSize, usedBoneSize;
    RwUInt8 *aligned;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (version < rwLIBRARYBASEVERSION || version > rwLIBRARYCURRENTVERSION)
    {
        SetSkinError(E_RW_BADVERSION);
        return NULL;
    }

    if (!func_00332FE0(stream, &platformID, sizeof(platformID)))
    {
        return NULL;
    }

    if (platformID != rwPLATFORM_PS2)
    {
        return NULL;
    }

    skin = (RpSkin *)RWSRCGLOBAL(memoryAlloc)(D_006011C0.freeList, rwMEMHINTDUR_EVENT | rwID_SKINPLUGIN);
    memset(skin, 0, sizeof(RpSkin));

    if (!func_00332FE0(stream, &skinInfo, sizeof(skinInfo)))
    {
        return NULL;
    }

    /* The native writer at 0x003750C0 packs these three counts into one word. */
    skin->boneData.numBones = skinInfo & 0xFF;
    matrixSize = sizeof(RwMatrix) * skin->boneData.numBones;
    skin->boneData.numUsedBones = (skinInfo >> 8) & 0xFF;
    usedBoneSize = skin->boneData.numUsedBones;
    skin->vertexMaps.maxWeights = (skinInfo >> 16) & 0xFF;
    size = matrixSize + usedBoneSize;

    skin->unaligned = RwMalloc(size + 15, rwMEMHINTDUR_EVENT | rwID_SKINPLUGIN);
    aligned = (RwUInt8 *)(((RwUInt32)skin->unaligned + 15) & ~15);
    skin->boneData.usedBoneList = aligned + sizeof(RwMatrix) * skin->boneData.numBones;
    skin->boneData.invBoneToSkinMat = (RwMatrix *)aligned;

    if (RwStreamRead(stream, skin->boneData.usedBoneList, usedBoneSize) != usedBoneSize)
    {
        return NULL;
    }

    if (RwStreamRead(stream, skin->boneData.invBoneToSkinMat, matrixSize) != matrixSize)
    {
        return NULL;
    }

    if (func_00332FE0(stream, skin->platformData, sizeof(skin->platformData)) != stream)
    {
        return NULL;
    }

    if (!_rpSkinSplitDataStreamRead(stream, skin))
    {
        return NULL;
    }

    RpSkinGeometrySetSkin(geometry, skin);
    return stream;
}

#undef SetSkinError
