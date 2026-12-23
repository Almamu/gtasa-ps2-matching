#pragma once

// The sprite pipelines' shared parts (SpritePipelinePS2.cpp and the other sprite pipeline files): the PS2All instance
// data, the vertex records each render function takes, and the bridge callbacks' packet helpers. (name invented)
#include "PS2Im3D.h"
#include "PS2Im3DAtomicSetup.h"
#include "../RwStuff/PS2GSState.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include "../Pipes/MBR/PS2BuildingBridge.h"
#include <eestruct.h>
#include <libgraph.h>

// The PS2All instancing callbacks read the mesh pointer at offset 0x2C.
struct PS2SpriteMeshData
{
    RwUInt32 privateData[11];
    RpMesh *mesh;
};

// Sprite-buffer mode 2 uses this 40-byte record (0x3C4350, 0x3C4F50).
struct PS2SpriteVertex
{
    RwV3d position;
    RwV2d halfSize;
    RwInt16 u1, v1, u2, v2;
    RwRGBA colour;
    RwReal sine, cosine;
};

// Mode 5 fills these fields in each 96-byte record (0x3C4880, 0x3C4FAC).
struct PS2SpriteCorners
{
    RwV3d position[3];
    RwUInt8 pad24[12];
    RwReal rectangle[4];
    RwInt16 topUV[4];
    RwInt16 bottomUV[4];
    RwRGBA colour;
    RwUInt8 pad54[12];
};

struct PS2TexturedTriangle
{
    RwV3d positions[3];
    RwInt16 uv[3][2];
    RwRGBA colors[3];
};

extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern RwUInt128 *_rwDMAPktPtr;

union SpritePacketWord
{
    RwUInt128 qword;
    RwUInt64 dword[2];
    RwUInt32 word[4];
};

enum
{
    DMA_TAG_CNT = 1u << 28,
    VIF_UNPACK_V4_32 = 12,
    VU_GIFTAG_ADDRESS = 0x3CF,
    PRIM_TRIANGLE_LIST = 3,
    PRIM_GOURAUD_SHADING = 1 << 3,
    PRIM_TEXTURE_SHIFT = 4,
    PRIM_FOG_SHIFT = 5,
    PRIM_ALPHA_BLEND = 1 << 6,
    SPRITE_PRIM = PRIM_TRIANGLE_LIST | PRIM_GOURAUD_SHADING | (1 << PRIM_TEXTURE_SHIFT) | PRIM_ALPHA_BLEND,
    GS_RGBAQ = 1,
    GS_ST = 2,
    GS_XYZF2 = 4,
    GIF_ST_RGBAQ_XYZF2 = GS_ST | (GS_RGBAQ << 4) | (GS_XYZF2 << 8),
    GIF_ST_XYZF2 = GS_ST | (GS_XYZF2 << 4)
};

#pragma push
#pragma auto_inline on
static inline RwUInt32 VifStCycl(RwUInt32 cl, RwUInt32 wl)
{
    return cl | (wl << 8) | (1u << 24);
}

static inline RwUInt32 VifUnpack(RwUInt32 addr, RwUInt32 count, RwUInt32 format)
{
    return addr | (count << 16) | ((0x60u | format) << 24);
}

static inline RwUInt64 GifPackedTag(RwUInt64 primitive, RwUInt32 registerCount)
{
    const RwUInt32 primitiveField = (RwUInt32)primitive << 15;
    const RwUInt64 pre = 1u << 14;
    const RwUInt64 registerCountField = (RwUInt64)registerCount << 28;
    return (primitiveField | pre | registerCountField) << 32;
}
#pragma pop

// The sprite pipelines' bridge callbacks (the fourth callback of the templates in AtomicMaterialPipelines_overlay.cpp)
// write the pipeline's packet header, then RenderWare's default bridge (PS2BuildingBridge.h) for a plain grey
// material. Each one sets its resource entry's clear count to 1 first, so the end of the uploads never hands the
// entry to _rwDMAAddPURef (the immediate-mode instance data is presumably made again for every batch)
static inline void SpriteBridgeMaterialColour(RxPS2AllPipeData *pData)
{
    pData->matCol.red = pData->matCol.green = pData->matCol.blue = 128;
    pData->matCol.alpha = 254;
}

// start the VIF uploads
static inline void SpriteBridgeStartUploads()
{
    RwUInt32 numInitialQW = 15;
    RwUInt32 numExtraQW = 1;
    _rwDMAOpenVIFPkt(0, numInitialQW + 2 + numExtraQW);
    if (numInitialQW)
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = (1 << 28) | (RwUInt64)numInitialQW;
        MAKE128(ltmp, 0L, tmp);
        ADD_TO_PKT(ltmp);
    }
}

struct PS2SpriteQuad
{
    RwV3d position[3];
    RwUInt8 pad24[12];
    RwReal rectangle[4];
    RwRGBA colour;
    RwUInt8 pad44[12];
};
