#include <string.h>

#include "skin.h"
#include "bsplit.h"

#include "../../src/plcore/bamemory.h"
#include "../../src/plcore/batkreg.h"

/* The PS2 build of rpskin.c, at -O3 -funroll-loops (as bsplit.c and the PS2 code are): the static helpers are
   inlined into their callers (SkinFindMaxWeights' loop unrolled by two, the matrix copy by four), and the small
   callbacks come out after the API functions. The executable keeps no RCS id for it. */

/* The stream readers' error exits, as a RenderWare 3.6 MACRO_START/MACRO_STOP statement macro: its loop note keeps
   each return its own block where gcc would merge them, so the readers' shared return-NULL block is the one plain
   `return NULL` left in each, where the original has it (0x00373EC8, 0x00374340). TODO(#1475): which exits the SDK
   wrote with which form is inferred from the code (as RpWorldUnlock's, #1457), not known */
#define RWRETURN(result) \
    MACRO_START          \
    {                    \
        return (result); \
    }                    \
    MACRO_STOP

/* the skin free list's creation parameters (RpSkinSetFreeListCreateParams) and the free list */
RwInt32 _rpSkinFreeListBlockSize = 20;
RwInt32 _rpSkinFreeListPreallocBlocks = 1;
RwFreeList _rpSkinFreeList;

/* _rpSkinGlobals, in .data */
SkinGlobals _rpSkinGlobals = {0};

extern RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID);
extern RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack callback);

static void SkinFindMaxWeights(RpSkin *skin, RwMatrixWeights *matrixWeights, RwUInt32 numVertices)
{
    RwUInt32 i;

    skin->vertexMaps.maxWeights = 1;

    for (i = 0; i < numVertices; i++)
    {
        RwUInt32 j;

        for (j = skin->vertexMaps.maxWeights; j < rpSKINMAXWEIGHTS; j++)
        {
            if (((RwUInt32 *)&matrixWeights[i])[j])
            {
                skin->vertexMaps.maxWeights++;
                if (skin->vertexMaps.maxWeights == rpSKINMAXWEIGHTS)
                    return;
            }
            else
                break;
        }
    }
}
static void SkinFindNumUsedBones(RpSkin *skin, RwUInt32 *indices, RwMatrixWeights *weights, RwUInt8 *usedBoneList,
                                 RwUInt32 *numUsedBones, RwUInt32 numVertices)
{
    RwUInt32 i;

    *numUsedBones = 0;

    for (i = 0; i < numVertices; i++)
    {
        RwUInt32 j;

        for (j = 0; j < skin->vertexMaps.maxWeights; j++)
        {
            if (((RwUInt32 *)&weights[i])[j] != 0)
            {
                RwUInt32 k;
                RwUInt32 index;
                RwBool newBone;

                /* a vertex's matrix index packs its four bone indices a byte each */
                index = (indices[i] >> (j * 8)) & 0xFF;
                newBone = TRUE;

                for (k = 0; k < *numUsedBones; k++)
                {
                    if (index == usedBoneList[k])
                    {
                        newBone = FALSE;
                        break;
                    }
                }

                if (newBone)
                {
                    usedBoneList[*numUsedBones] = (RwUInt8)index;
                    (*numUsedBones)++;
                }
            }
        }
    }
}

static RwBool SkinCreateSkinData(RpSkin *skin, RwUInt32 numBones, RwUInt32 numUsedBones, RwUInt32 numVertices,
                                 RwUInt8 *usedBoneList, RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices,
                                 RwMatrix *inverseMatrices)
{
    RwUInt32 size;

    /* the 15 bytes leave room to align the matrices to 16 */
    size =
        (sizeof(RwMatrix) * numBones + (sizeof(RwUInt32) + sizeof(RwMatrixWeights)) * numVertices + numUsedBones) + 15;

    skin->unaligned = RwMalloc(size, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    if (skin->unaligned == NULL)
        return FALSE;

    memset(skin->unaligned, 0, size);

    skin->boneData.numBones = numBones;
    skin->boneData.numUsedBones = numUsedBones;
    skin->boneData.usedBoneList = (RwUInt8 *)skin->unaligned;
    skin->boneData.invBoneToSkinMat = (RwMatrix *)(((RwUInt32)(skin->boneData.usedBoneList + numUsedBones) + 15) & ~15);
    skin->vertexMaps.matrixIndices = (RwUInt32 *)(skin->boneData.invBoneToSkinMat + numBones);
    skin->vertexMaps.matrixWeights = (RwMatrixWeights *)(skin->vertexMaps.matrixIndices + numVertices);

    if ((NULL != usedBoneList) && numUsedBones)
        memcpy(skin->boneData.usedBoneList, usedBoneList, numUsedBones);

    if (inverseMatrices)
    {
        RwUInt32 iBone;

        iBone = skin->boneData.numBones;
        while (iBone--)
            skin->boneData.invBoneToSkinMat[iBone] = inverseMatrices[iBone];
    }

    if (vertexIndices)
    {
        RwUInt32 size;

        size = sizeof(RwUInt32) * numVertices;
        memcpy(skin->vertexMaps.matrixIndices, vertexIndices, size);
    }

    if (vertexWeights)
    {
        RwUInt32 size;

        size = sizeof(RwMatrixWeights) * numVertices;
        memcpy(skin->vertexMaps.matrixWeights, vertexWeights, size);
    }

    return TRUE;
}

/* SkinCreate (name from the PC build's rpskin.c): too big to inline, so RpSkinCreate, SkinGeometryRead and
   SkinAtomicRead call it */
RpSkin *SkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwUInt32 numBonesUsed, RwUInt32 maxWeights,
                      RwMatrixWeights *vertexWeights, RwUInt32 *vertexIndices, RwMatrix *inverseMatrices)
{
    RwUInt8 usedBoneList[rpSKINMAXBONES];
    RpSkin *skin;

    skin = (RpSkin *)RWSRCGLOBAL(memoryAlloc)(_rpSkinGlobals.freeList, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    memset(skin, 0, sizeof(RpSkin));

    if (!maxWeights)
        SkinFindMaxWeights(skin, vertexWeights, numVertices);

    if (!numBonesUsed)
        SkinFindNumUsedBones(skin, vertexIndices, vertexWeights, usedBoneList, &numBonesUsed, numVertices);

    if (!SkinCreateSkinData(skin, numBones, numBonesUsed, numVertices, usedBoneList, vertexWeights, vertexIndices,
                            inverseMatrices))
    {
        RWSRCGLOBAL(memoryFree)(_rpSkinGlobals.freeList, skin);
        return NULL;
    }

    return skin;
}

void *SkinOpen(void *instance, RwInt32 offset, RwInt32 pluginSize)
{
    if (_rpSkinGlobals.module.numInstances == 0)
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

        _rpSkinGlobals.freeList =
            RwFreeListCreateAndPreallocateSpace(sizeof(RpSkin), _rpSkinFreeListBlockSize, sizeof(RwUInt32), _rpSkinFreeListPreallocBlocks, &_rpSkinFreeList,
                          rwID_SKINPLUGIN | rwMEMHINTDUR_GLOBAL);

        size = sizeof(RwMatrix) * rpSKINMAXBONES + 15;
        _rpSkinGlobals.unalignedMatrixCache = RwMalloc(size, rwID_SKINPLUGIN | rwMEMHINTDUR_GLOBAL);
        memset(_rpSkinGlobals.unalignedMatrixCache, 0, size);
        _rpSkinGlobals.alignedMatrixCache = (RwMatrix *)(((RwUInt32)_rpSkinGlobals.unalignedMatrixCache + 15) & ~15);
    }

    _rpSkinGlobals.module.numInstances++;

    return instance;
}

/* SkinClose (Android's name) */
void *SkinClose(void *instance, RwInt32 offset, RwInt32 size)
{
    SkinGlobals *globals = &_rpSkinGlobals;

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

void *SkinGeometryConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    *RPSKINGEOMETRYGETDATA(object) = NULL;
    return object;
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

static RwBool MatfxPluginIsAttached(void)
{
    return RwEngineGetPluginOffset(rwID_MATERIALEFFECTSPLUGIN) != -1;
}

static RwBool ToonPluginIsAttached(void)
{
    return RwEngineGetPluginOffset(rwID_TOONPLUGIN) != -1;
}

static RpAtomic *SkinAtomicAttachBestPipeForAttachedPlugins(RpAtomic *atomic, RpSkinType type)
{
    if (!MatfxPluginIsAttached() && type == rpSKINTYPEMATFX)
        type = rpSKINTYPEGENERIC;
    else if (!ToonPluginIsAttached() && type == rpSKINTYPETOON)
        type = rpSKINTYPEGENERIC;

    return _rpSkinPipelinesAttach(atomic, type);
}

static RpAtomic *SkinAtomicSetup(RpAtomic *atomic, RpSkinType type)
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

/* SkinAtomicAlways (Android's rpskin.cpp name) */
RwBool SkinAtomicAlways(void *object, RwInt32 offset, RwInt32 size)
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

/* SkinAtomicRights (Android's rpskin.cpp name) */
RwBool SkinAtomicRights(void *object, RwInt32 offset, RwInt32 size, RwUInt32 extraData)
{
    RpAtomic *atomic;
    RpSkinType type;

    atomic = (RpAtomic *)object;
    type = (RpSkinType)extraData;

    SkinAtomicSetup(atomic, type);

    return TRUE;
}

/* SkinGeometryWrite (Android's rpskin.cpp name). The original writes this where it's defined, as too big for ee-gcc to
   hold back for inlining. TODO(#1599): the RWASSERTs are what makes ours as big (see rwplcore.h), not evidenced */
RwStream *SkinGeometryWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                        RwInt32 sizeInObject)
{
    const RpGeometry *geometry;
    const RpSkin *skin;

    RWASSERT(stream);
    RWASSERT(object);
    RWASSERT(_rpSkinGlobals.geometryOffset > 0);

    geometry = (const RpGeometry *)object;
    skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, _rpSkinGlobals.geometryOffset);

    if (skin != NULL)
    {
        RwUInt32 skinInfo;
        RwUInt32 numVertices;

        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
        {
            numVertices = RpGeometryGetNumVertices(geometry);

            skinInfo = ((skin->vertexMaps.maxWeights << 16) & 0xFF0000) | ((skin->boneData.numUsedBones << 8) & 0xFF00) |
                       (RwUInt8)skin->boneData.numBones;

            if (!RwStreamWriteInt32(stream, (RwInt32 *)&skinInfo, sizeof(RwUInt32)))
                return NULL;

            if (!RwStreamWrite(stream, skin->boneData.usedBoneList, skin->boneData.numUsedBones))
                return NULL;

            if (!RwStreamWriteInt32(stream, (const RwInt32 *)skin->vertexMaps.matrixIndices, sizeof(RwUInt32) * numVertices))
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
            if (!_rpSkinGeometryNativeWrite(stream, geometry))
                return NULL;
        }
    }

    return stream;
}

/* SkinGeometryRead (Android's rpskin.cpp name) */
RwStream *SkinGeometryRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                        RwInt32 sizeInObject)
{
    RpGeometry *geometry;

    geometry = (RpGeometry *)object;

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        RwUInt32 skinInfo;
        RwUInt32 maxWeights;
        RwUInt32 numBones;
        RwUInt32 numUsedBones;
        RwUInt32 numVertices;
        RpSkin *skin;
        RwStream *success;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&skinInfo, sizeof(RwUInt32)))
            RWRETURN(NULL);

        /* skinInfo packs the bone, used bone and weight counts a byte each */
        numBones = skinInfo & 0xFF;
        numUsedBones = (skinInfo >> 8) & 0xFF;
        maxWeights = (skinInfo >> 16) & 0xFF;
        numVertices = RpGeometryGetNumVertices(geometry);

        /* a zero maxWeights marks the older layout: no used-bone list, each bone's matrix after a word to skip, and the
           weight and used-bone counts worked out after reading */
        if (!maxWeights)
        {
            skin = SkinCreate(numVertices, numBones, numBones, rpSKINMAXWEIGHTS, NULL, NULL, NULL);
            if (!skin)
                return NULL;
        }
        else
        {
            skin = SkinCreate(numVertices, numBones, numUsedBones, maxWeights, NULL, NULL, NULL);
            if (!skin)
                RWRETURN(NULL);

            if (RwStreamRead(stream, skin->boneData.usedBoneList, numUsedBones) != numUsedBones)
                RWRETURN(NULL);
        }

        {
            RwUInt32 size;

            size = sizeof(RwUInt32) * numVertices;
            success = RwStreamReadInt32(stream, (RwInt32 *)skin->vertexMaps.matrixIndices, size);
            if (!success)
                RWRETURN(NULL);
        }

        if (!RwStreamReadReal(stream, (RwReal *)skin->vertexMaps.matrixWeights, sizeof(RwMatrixWeights) * numVertices))
            RWRETURN(NULL);

        if (!maxWeights)
        {
            RwUInt32 i;

            for (i = 0; i < skin->boneData.numBones; i++)
            {
                if (!RwStreamSkip(stream, sizeof(RwInt32)))
                    RWRETURN(NULL);

                success = RwStreamReadReal(stream, (RwReal *)&skin->boneData.invBoneToSkinMat[i], sizeof(RwMatrix));
                if (!success)
                    RWRETURN(NULL);
            }

            SkinFindMaxWeights(skin, skin->vertexMaps.matrixWeights, numVertices);
            SkinFindNumUsedBones(skin, skin->vertexMaps.matrixIndices, skin->vertexMaps.matrixWeights,
                                 skin->boneData.usedBoneList, &skin->boneData.numUsedBones, numVertices);
        }
        else
        {
            skin->vertexMaps.maxWeights = maxWeights;

            if (!RwStreamReadReal(stream, (RwReal *)skin->boneData.invBoneToSkinMat,
                                  sizeof(RwMatrix) * skin->boneData.numBones))
                RWRETURN(NULL);

            if (!_rpSkinSplitDataStreamRead(stream, skin))
                RWRETURN(NULL);
        }

        RpSkinGeometrySetSkin(geometry, skin);
    }
    else
    {
        if (!_rpSkinGeometryNativeRead(stream, geometry))
            RWRETURN(NULL);
    }

    return stream;
}

RwInt32 SkinGeometrySize(const void *object, RwInt32 offset, RwInt32 bytes)
{
    const RpGeometry *geometry;
    const RpSkin *skin;
    RwInt32 size = 0;

    geometry = (const RpGeometry *)object;
    skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, _rpSkinGlobals.geometryOffset);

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
            size = _rpSkinGeometryNativeSize(geometry);
        }
    }

    return size;
}

/* SkinAtomicRead (Android's rpskin.cpp name) */
RwStream *SkinAtomicRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                        RwInt32 sizeInObject)
{
    RpAtomic *atomic;
    RpGeometry *geometry;
    RpSkin *skin;
    RwStream *success;

    atomic = (RpAtomic *)object;
    geometry = RpAtomicGetGeometry(atomic);
    skin = RpSkinGeometryGetSkin(geometry);

    /* older files keep the skin in the atomic's extension: read it into the geometry when that has none */
    if (skin == NULL)
    {
        RwUInt32 numBones;
        RwUInt32 numVertices;
        RwUInt32 iBone;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&numBones, sizeof(RwInt32)))
            RWRETURN(NULL);

        numVertices = RpGeometryGetNumVertices(geometry);

        skin = SkinCreate(numVertices, numBones, numBones, rpSKINMAXWEIGHTS, NULL, NULL, NULL);

        if (!RwStreamSkip(stream, sizeof(RwInt32)))
            RWRETURN(NULL);

        if (!RwStreamReadInt32(stream, (RwInt32 *)skin->vertexMaps.matrixIndices, sizeof(RwUInt32) * numVertices))
            RWRETURN(NULL);

        if (!RwStreamReadReal(stream, (RwReal *)skin->vertexMaps.matrixWeights, sizeof(RwMatrixWeights) * numVertices))
            return NULL;

        for (iBone = 0; iBone < skin->boneData.numBones; iBone++)
        {
            if (!RwStreamSkip(stream, sizeof(RwInt32) * 3))
                RWRETURN(NULL);

            success = RwStreamReadReal(stream, (RwReal *)&skin->boneData.invBoneToSkinMat[iBone], sizeof(RwMatrix));
            if (!success)
                RWRETURN(NULL);
        }

        SkinFindMaxWeights(skin, skin->vertexMaps.matrixWeights, numVertices);
        SkinFindNumUsedBones(skin, skin->vertexMaps.matrixIndices, skin->vertexMaps.matrixWeights,
                             skin->boneData.usedBoneList, &skin->boneData.numUsedBones, numVertices);

        RpSkinGeometrySetSkin(geometry, skin);
    }
    else
    {
        success = RwStreamSkip(stream, sizeInObject);
        if (!success)
            RWRETURN(NULL);
    }

    return stream;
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

RwBool RpSkinPluginAttach(void)
{
    _rpSkinGlobals.engineOffset = RwEngineRegisterPlugin(0, rwID_SKINPLUGIN, SkinOpen, SkinClose);

    _rpSkinGlobals.atomicOffset = RpAtomicRegisterPlugin(sizeof(SkinAtomicData), rwID_SKINPLUGIN, SkinAtomicConstructor,
                                                         SkinAtomicDestructor, SkinAtomicCopy);

    RpAtomicRegisterPluginStream(rwID_SKINPLUGIN, SkinAtomicRead, SkinAtomicWrite, SkinAtomicGetSize);

    RpAtomicSetStreamAlwaysCallBack(rwID_SKINPLUGIN, SkinAtomicAlways);

    RpAtomicSetStreamRightsCallBack(rwID_SKINPLUGIN, SkinAtomicRights);

    _rpSkinGlobals.geometryOffset = RpGeometryRegisterPlugin(sizeof(RpSkin *), rwID_SKINPLUGIN, SkinGeometryConstructor,
                                                             SkinGeometryDestructor, SkinGeometryCopy);

    RpGeometryRegisterPluginStream(rwID_SKINPLUGIN, SkinGeometryRead, SkinGeometryWrite, SkinGeometrySize);

    return TRUE;
}

void RpSkinSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpSkinFreeListBlockSize = blockSize;
    _rpSkinFreeListPreallocBlocks = numBlocksToPrealloc;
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
        if (skin && !_rpSkinInitialize(geometry))
        {
            return NULL;
        }
    }

    return geometry;
}

RpSkin *RpSkinGeometryGetSkin(RpGeometry *geometry)
{
    return *RPSKINGEOMETRYGETDATA(geometry);
}

RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *vertexWeights,
                     RwUInt32 *vertexIndices, RwMatrix *inverseMatrices)
{
    return SkinCreate(numVertices, numBones, 0, 0, vertexWeights, vertexIndices, inverseMatrices);
}

RpSkin *RpSkinDestroy(RpSkin *skin)
{
    if (skin->unaligned)
    {
        RwFree(skin->unaligned);
    }

    _rpSkinSplitDataDestroy(skin);
    RWSRCGLOBAL(memoryFree)(_rpSkinGlobals.freeList, skin);
    return NULL;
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

RwMatrix *_rpSkinGetAlignedMatrixCache(void)
{
    return _rpSkinGlobals.alignedMatrixCache;
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 skinUnused0 = 0;
static const RwInt32 skinUnused1 = 0;
