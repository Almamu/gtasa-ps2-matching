#pragma once

#include <rpworld.h>

// Partial layout of the PS2 material pipeline callback data.
struct RxPS2AllPipeData
{
    RwUInt8 pad0[8];
    void *sourceObject;  // 0x08, the RpAtomic in the environment-map callback (0x00506580)
    RwUInt8 pad1[0x20];
    RpMesh *mesh;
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
