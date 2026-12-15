#pragma once

#include <rpworld.h>

// RenderWare's PS2 all-in-one material pipeline data (RxPS2AllPipeData), as the material callbacks read it
struct RxPS2AllMatPvtData
{
    void *callbacks[5];
    RwInt32 vifOffset;
    void **vu1CodeArray;
};

struct RxPS2AllPipeData
{
    void *objPvtData;
    RxPS2AllMatPvtData *matPvtData;
    void *sourceObject;  // 0x08, the RpAtomic in the environment-map callback (0x00506580)
    const RpMeshHeader *meshHeader;
    void *meshCache;
    RwUInt32 objInstance;
    RwUInt32 objIdentifier;
    RwReal spExtra;
    RwInt32 numMorphTargets;
    RwUInt32 fastMorphing;
    RwUInt8 transType;
    RwUInt8 primType;
    RwUInt8 matModulate;
    RwUInt8 vu1CodeIndex;
    RpMesh *mesh;
    RwResEntry **cacheEntryRef;
    RwUInt32 meshInstance;
    RwUInt32 meshIdentifier;
    const RwSurfaceProperties *surfProps;
    RwTexture *texture;
    RwRGBA matCol;
};

struct BuildingVertex
{
    RwUInt16 position[3];
    RwUInt16 adc;
};

// The ADC plugin packs one flag per mesh index in mesh order.
template <class Vertex>
static inline RwBool ApplyPS2VertexADC(const RxPS2AllPipeData *pData, const RwInt8 *pADC,
                                       const RpMeshHeader *pHeader, Vertex *pVertex)
{
    const RwUInt16 numMeshes = pHeader->numMeshes;
    const RpMesh *pMesh = pData->mesh;
    const RpMesh *pCurrentMesh = reinterpret_cast<const RpMesh *>(pHeader + 1);
    for (RwInt32 i = 0; i < numMeshes; ++i, ++pCurrentMesh)
    {
        if (pCurrentMesh == pMesh)
            break;

        pADC += pCurrentMesh->numIndices;
    }

    const RwInt32 numIndices = pMesh->numIndices;
    for (RwInt32 i = 0; i < numIndices; ++i)
    {
        if (*pADC++)
            (pVertex++)->adc = 0x8000;
        else
            (pVertex++)->adc = 0;
    }

    return TRUE;
}
