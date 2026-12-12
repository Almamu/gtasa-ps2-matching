#pragma once

#include <rpworld.h>

// Only the mesh field of the PS2 material pipeline's callback data is used here.
struct RxPS2AllPipeData
{
    RwUInt8 pad[0x2C];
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
