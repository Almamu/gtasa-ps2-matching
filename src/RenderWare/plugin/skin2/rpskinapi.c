#include <string.h>

#include "skin.h"
#include "bsplit.h"

/* The skin plugin's PS2 code (file name invented; the d3d9 build's equivalent is skind3d9.c), built with the same
   options as rpskin.c: the small functions come out after _rpSkinGeometryNativeRead */

/* The PS2 skinning code reads a vertex's bone index from the low bits of its weights: each used weight's low 10 bits
   are replaced with (bone index + 1) * 4 (the bone remapped through the split data's matrix remap indices when the
   skin is split) and an unused weight is cleared. The platform data counts the vertices by their number of weights. */
#define SKINWEIGHTCOUNTS(skin) ((RwUInt32 *)(skin)->platformData)
#define SKINWEIGHTINDEXMASK 0x3FF

/* _rpSkinInitialize. Each loop keeps its own weight bits and bone index; the remapped path needs a
 * different temporary lifetime while looking up each bone (0x00374FA8 onward). */
RpGeometry *_rpSkinInitialize(RpGeometry *geometry)
{
    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        RpSkin *skin;
        RwUInt32 numVertices;
        RwUInt32 *weights;
        RwUInt8 *indices;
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
                RwUInt32 bits;
                RwUInt32 index;
                RwUInt32 *count = &SKINWEIGHTCOUNTS(skin)[0];

                bits = weights[0];
                index = indices[0];
                bits &= ~SKINWEIGHTINDEXMASK;
                bits |= (index + 1) << 2;
                weights[0] = bits;

                bits = weights[1];
                bits &= ~SKINWEIGHTINDEXMASK;
                index = indices[1];
                if (((RwMatrixWeights *)weights)->w1 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (index + 1) << 2;
                    count++;
                }
                weights[1] = bits;

                bits = weights[2];
                bits &= ~SKINWEIGHTINDEXMASK;
                index = indices[2];
                if (((RwMatrixWeights *)weights)->w2 == 0.0f)
                    bits = 0;
                else
                {
                    bits |= (index + 1) << 2;
                    count++;
                }
                weights[2] = bits;

                bits = weights[3];
                bits &= ~SKINWEIGHTINDEXMASK;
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
                RwUInt32 bits;
                RwUInt32 index;
                RwUInt32 *count = &SKINWEIGHTCOUNTS(skin)[0];

                bits = weights[0];
                index = indices[0];
                bits &= ~SKINWEIGHTINDEXMASK;
                index = skin->skinSplitData.matrixRemapIndices[index];
                bits |= (index + 1) << 2;
                weights[0] = bits;

                bits = weights[1];
                bits &= ~SKINWEIGHTINDEXMASK;
                index = indices[1];
                if (((RwMatrixWeights *)weights)->w1 == 0.0f)
                    bits = 0;
                else
                {
                    index = skin->skinSplitData.matrixRemapIndices[index];
                    bits |= (index + 1) << 2;
                    count++;
                }
                weights[1] = bits;

                bits = weights[2];
                bits &= ~SKINWEIGHTINDEXMASK;
                index = indices[2];
                if (((RwMatrixWeights *)weights)->w2 == 0.0f)
                    bits = 0;
                else
                {
                    index = skin->skinSplitData.matrixRemapIndices[index];
                    bits |= (index + 1) << 2;
                    count++;
                }
                weights[2] = bits;

                bits = weights[3];
                bits &= ~SKINWEIGHTINDEXMASK;
                index = indices[3];
                if (((RwMatrixWeights *)weights)->w3 == 0.0f)
                    bits = 0;
                else
                {
                    index = skin->skinSplitData.matrixRemapIndices[index];
                    bits |= (index + 1) << 2;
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

RpGeometry *_rpSkinDeinitialize(RpGeometry *geometry)
{
    return geometry;
}

/* _rpSkinGeometryNativeSize (Android's skinmbr.h name) */
RwInt32 _rpSkinGeometryNativeSize(const RpGeometry *geometry)
{
    const RpSkin *skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, _rpSkinGlobals.geometryOffset);
    RwInt32 size;
    RwInt32 splitSize;

    /* The native writer at 0x003750C0 streams a chunk header, platform ID and packed skin info. */
    size = rwCHUNKHEADERSIZE + sizeof(RwUInt32) * 2;
    size += sizeof(RwMatrix) * skin->boneData.numBones;
    size += skin->boneData.numUsedBones;
    splitSize = _rpSkinSplitDataStreamGetSize(skin);
    size += sizeof(skin->platformData);
    size += splitSize;

    return size;
}

/* _rwStreamWriteVersionedChunkHeader */
extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwInt32 type, RwInt32 size, RwUInt32 version, RwUInt32 buildNum);

/* _rpSkinGeometryNativeWrite (named after _rpSkinGeometryNativeRead), with _rpSkinGeometryNativeSize inlined: its size, summed
   into the variable it returns, stays apart from the chunk header's - 12 (0x003750C0's + 16, then - 12) */
RwStream *_rpSkinGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry)
{
    RwUInt32 platformID;
    RwUInt32 skinInfo;
    const RpSkin *skin;
    RwInt32 size;

    platformID = rwPLATFORM_PS2;

    size = _rpSkinGeometryNativeSize(geometry);

    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, size - rwCHUNKHEADERSIZE, rwLIBRARYCURRENTVERSION, 0xFFFF))
        return NULL;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)&platformID, sizeof(platformID)))
        return NULL;

    skin = *RWPLUGINOFFSETCONST(RpSkin *, geometry, _rpSkinGlobals.geometryOffset);

    skinInfo = ((skin->vertexMaps.maxWeights << 16) & 0xFF0000) | ((skin->boneData.numUsedBones << 8) & 0xFF00) |
               (RwUInt8)skin->boneData.numBones;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)&skinInfo, sizeof(skinInfo)))
        return NULL;

    if (!RwStreamWrite(stream, skin->boneData.usedBoneList, skin->boneData.numUsedBones))
        return NULL;

    if (!RwStreamWrite(stream, skin->boneData.invBoneToSkinMat, sizeof(RwMatrix) * skin->boneData.numBones))
        return NULL;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)skin->platformData, sizeof(skin->platformData)))
        return NULL;

    if (!_rpSkinSplitDataStreamWrite(stream, skin))
        return NULL;

    return stream;
}

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

#define SetSkinError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_SKINPLUGIN; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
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

    if (!RwStreamReadInt32(stream, &platformID, sizeof(platformID)))
    {
        return NULL;
    }

    if (platformID != rwPLATFORM_PS2)
    {
        return NULL;
    }

    skin = (RpSkin *)RWSRCGLOBAL(memoryAlloc)(_rpSkinGlobals.freeList, rwMEMHINTDUR_EVENT | rwID_SKINPLUGIN);
    memset(skin, 0, sizeof(RpSkin));

    if (!RwStreamReadInt32(stream, &skinInfo, sizeof(skinInfo)))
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

    if (RwStreamReadInt32(stream, (RwInt32 *)skin->platformData, sizeof(skin->platformData)) != stream)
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

RwBool _rpSkinPipelinesCreate(RwUInt32 pipelines)
{
    return TRUE;
}

RwBool _rpSkinPipelinesDestroy(void)
{
    return TRUE;
}

#undef SetSkinError

/* The game's pipeline registry (Game/RwStuff/PS2PDSPipeline.h) */
extern RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);

/* Skinned atomics all get the game's skinned pipeline, 0x11002, whatever their skin type: the original still tests the
   type (0x00375458), but both of its arms ask for the same pipeline */
RpAtomic *_rpSkinPipelinesAttach(RpAtomic *atomic, RpSkinType type)
{
    if (type == rpNASKINTYPE || type == rpSKINTYPEMATFX || type < rpSKINTYPETOON)
        atomic->pipeline = GetPS2Pipeline(0x11002);
    else
        atomic->pipeline = GetPS2Pipeline(0x11002);

    return atomic;
}
