#include "PS2Im3D.h"
#include "../RwStuff/PS2GSState.h"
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

// Each pipeline's variables (names invented): the vertices its instance callback reads next, its material and atomic
// pipelines, and the render function's fog, texture and alternate-code state for its bridge callback
const PS2SpriteVertex *gPS2SpriteVertices;

// The init overlay assigns the sprite instance callbacks at 0x896FA8 and 0x897A30.
// The two instance and two render function names are invented.
RwBool PS2SpriteInstance(PS2SpriteMeshData *pData, void **clusters)
{
    RpMesh *pMesh = pData->mesh;
    RwReal *pPosition = (RwReal *)clusters[0];
    RwUInt8 *pColour = (RwUInt8 *)clusters[1];
    RwReal *pShape = (RwReal *)clusters[2];
    RwInt16 *pTexCoords = (RwInt16 *)clusters[3];
    const PS2SpriteVertex *pVertex = gPS2SpriteVertices;

    for (RwUInt32 i = 0; i < pMesh->numIndices; i++, pVertex++)
    {
        *pPosition++ = pVertex->position.x;
        *pPosition++ = pVertex->position.y;
        *pPosition++ = pVertex->position.z;
        *pColour++ = pVertex->colour.red;
        *pColour++ = pVertex->colour.green;
        *pColour++ = pVertex->colour.blue;
        *pColour++ = pVertex->colour.alpha;
        *pShape++ = pVertex->halfSize.x;
        *pShape++ = pVertex->halfSize.y;
        *pShape++ = pVertex->sine;
        *pShape++ = pVertex->cosine;
        *pTexCoords++ = pVertex->u1;
        *pTexCoords++ = pVertex->v1;
        *pTexCoords++ = pVertex->u2;
        *pTexCoords++ = pVertex->v2;
    }
    gPS2SpriteVertices = pVertex;
    return TRUE;
}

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

const PS2SpriteCorners *gPS2SpriteCornersVertices;

RwBool PS2SpriteCornersInstance(PS2SpriteMeshData *pData, void **clusters)
{
    RwReal *pPosition = (RwReal *)clusters[0];
    RwReal *pRectangle = (RwReal *)clusters[1];
    RwUInt8 *pColour = (RwUInt8 *)clusters[2];
    RwReal *pSecondPosition = (RwReal *)clusters[3];
    RwReal *pThirdPosition = (RwReal *)clusters[4];
    RwInt16 *pTopUV = (RwInt16 *)clusters[5];
    RwInt16 *pBottomUV = (RwInt16 *)clusters[6];
    const PS2SpriteCorners *pVertex = gPS2SpriteCornersVertices;
    RwInt32 count = pData->mesh->numIndices;

    for (RwInt32 i = 0; i < count; i++, pVertex++)
    {
        *pPosition++ = pVertex->position[0].x;
        *pPosition++ = pVertex->position[0].y;
        *pPosition++ = pVertex->position[0].z;
        *pRectangle++ = pVertex->rectangle[0];
        *pRectangle++ = pVertex->rectangle[1];
        *pRectangle++ = pVertex->rectangle[2];
        *pRectangle++ = pVertex->rectangle[3];
        *pColour++ = pVertex->colour.red;
        *pColour++ = pVertex->colour.green;
        *pColour++ = pVertex->colour.blue;
        *pColour++ = pVertex->colour.alpha;
        *pSecondPosition++ = pVertex->position[1].x;
        *pSecondPosition++ = pVertex->position[1].y;
        *pSecondPosition++ = pVertex->position[1].z;
        *pThirdPosition++ = pVertex->position[2].x;
        *pThirdPosition++ = pVertex->position[2].y;
        *pThirdPosition++ = pVertex->position[2].z;
        *pTopUV++ = pVertex->topUV[0];
        *pTopUV++ = pVertex->topUV[1];
        *pTopUV++ = pVertex->topUV[2];
        *pTopUV++ = pVertex->topUV[3];
        *pBottomUV++ = pVertex->bottomUV[0];
        *pBottomUV++ = pVertex->bottomUV[1];
        *pBottomUV++ = pVertex->bottomUV[2];
        *pBottomUV++ = pVertex->bottomUV[3];
    }
    gPS2SpriteCornersVertices = pVertex;
    return TRUE;
}

RxPipeline *gPS2SpriteAtomicPipeline;
RxPipeline *gPS2SpriteCornersAtomicPipeline;
RwUInt8 gbPS2SpriteCornersFog;
RwUInt8 gbPS2SpriteCornersAlternateCode;

RwBool PS2SpriteRender(PS2SpriteVertex *pVerts, RwUInt32 count, RwMatrix *matrix)
{
    if (pVerts)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2SpriteVertices = pVerts;
        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2SpriteVertices;
        pPool->stride = sizeof(PS2SpriteVertex);
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gPS2SpriteAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        RpSkySelectTrueTLClipper(TRUE);
        RxPipelineExecute(gPS2SpriteAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}

RwBool PS2SpriteCornersRender(PS2SpriteCorners *pVerts, RwUInt32 count, RwMatrix *matrix, RwBool alternateState)
{
    if (pVerts)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2SpriteCornersVertices = pVerts;
        gbPS2SpriteCornersFog = (skyPrim_State & 0x20) != 0;
        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2SpriteCornersVertices;
        // The RenderWare pool uses an 80-byte stride (0x58D874).
        pPool->stride = 0x50;
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gPS2SpriteCornersAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        if (alternateState)
            gbPS2SpriteCornersAlternateCode = TRUE;
        else
            gbPS2SpriteCornersAlternateCode = FALSE;
        RpSkySelectTrueTLClipper(TRUE);
        RxPipelineExecute(gPS2SpriteCornersAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}

struct PS2TexturedTriangle
{
    RwV3d positions[3];
    RwInt16 uv[3][2];
    RwRGBA colors[3];
};

const PS2TexturedTriangle *gPS2TexturedTrianglesAlternateTriangles;
RxPipeline *gPS2TexturedTrianglesAlternateAtomicPipeline;
RwBool8 gbPS2TexturedTrianglesAlternateFog;
bool gbPS2TexturedTrianglesAlternateTextured = true;

// The init overlay assigns the alternate triangle callbacks at 0x898CA4 and 0x898CB8.
// The instance and packet writer names are invented.
RwBool PS2TexturedTrianglesAlternateInstance(PS2SpriteMeshData *pData, void **clusters)
{
    RwReal *pPosition = (RwReal *)clusters[0];
    RwReal *pSecondPosition = (RwReal *)clusters[1];
    RwReal *pThirdPosition = (RwReal *)clusters[2];
    RwUInt32 *pFirstColour = (RwUInt32 *)clusters[3];
    RwInt16 *pTexCoords = (RwInt16 *)clusters[4];
    RwUInt32 *pSecondColour = (RwUInt32 *)clusters[5];
    RwUInt32 *pThirdColour = (RwUInt32 *)clusters[6];
    const RwInt32 count = pData->mesh->numIndices;
    const PS2TexturedTriangle *pTriangle = gPS2TexturedTrianglesAlternateTriangles;
    const RwReal uvScale = 1.0f / 4096.0f;

    for (RwInt32 i = 0; i < count; i++, pTriangle++)
    {
        *pPosition++ = pTriangle->positions[0].x;
        *pPosition++ = pTriangle->positions[0].y;
        *pPosition++ = pTriangle->positions[0].z;
        *pSecondPosition++ = pTriangle->positions[1].x;
        *pSecondPosition++ = pTriangle->positions[1].y;
        *pSecondPosition++ = pTriangle->positions[1].z;
        *pSecondPosition++ = uvScale * pTriangle->uv[2][0];
        *pThirdPosition++ = pTriangle->positions[2].x;
        *pThirdPosition++ = pTriangle->positions[2].y;
        *pThirdPosition++ = pTriangle->positions[2].z;
        *pThirdPosition++ = uvScale * pTriangle->uv[2][1];
        *pFirstColour++ = *(const RwUInt32 *)&pTriangle->colors[0];
        *pTexCoords++ = pTriangle->uv[0][0];
        *pTexCoords++ = pTriangle->uv[0][1];
        *pTexCoords++ = pTriangle->uv[1][0];
        *pTexCoords++ = pTriangle->uv[1][1];
        *pSecondColour++ = *(const RwUInt32 *)&pTriangle->colors[1];
        *pThirdColour++ = *(const RwUInt32 *)&pTriangle->colors[2];
    }
    gPS2TexturedTrianglesAlternateTriangles = pTriangle;
    return TRUE;
}

RwBool PS2TexturedTrianglesAlternateRender(PS2TexturedTriangle *triangles, RwInt32 count, RwMatrix *matrix)
{
    if (triangles)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2TexturedTrianglesAlternateTriangles = triangles;
        const RwUInt64 primitive = skyPrim_State;
        gbPS2TexturedTrianglesAlternateFog = (primitive & 0x20) != 0;
        const RwBool textured = (primitive & 0x10) != 0;
        gbPS2TexturedTrianglesAlternateTextured = textured;

        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2TexturedTrianglesAlternateTriangles;
        pPool->stride = sizeof(PS2TexturedTriangle);
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gPS2TexturedTrianglesAlternateAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        RpSkySelectTrueTLClipper(TRUE);
        RxPipelineExecute(gPS2TexturedTrianglesAlternateAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}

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

// The sprite-corners bridge (0x0058CD40) starts with this triangle GIF tag with optional fog. The name is inferred.
RwBool8 PS2SpriteCornersWritePacket()
{
    const RwBool8 available = _rwDMAOpenVIFPkt(0, 3);
    if (available)
    {
        SpritePacketWord packet;
        packet.word[0] = DMA_TAG_CNT | 1;
        packet.word[1] = 0;
        packet.word[2] = VifStCycl(4, 4);
        packet.word[3] = VifUnpack(VU_GIFTAG_ADDRESS, 1, VIF_UNPACK_V4_32);
        RwUInt32 primitive = SPRITE_PRIM;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        if (gbPS2SpriteCornersFog)
            primitive |= 1 << PRIM_FOG_SHIFT;
        packet.dword[1] = GIF_ST_RGBAQ_XYZF2 | ((RwUInt64)GIF_ST_RGBAQ_XYZF2 << 12) |
                          ((RwUInt64)GIF_ST_RGBAQ_XYZF2 << 24);
        const RwInt64 primitiveField = primitive << 15;
        const RwInt32 gifTagFields = static_cast<RwInt32>((9u << 28) | (1u << 14));
        packet.dword[0] = static_cast<RwUInt64>(primitiveField | gifTagFields) << 32;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

// Registered by the sprite-corners material pipeline (0x008975C0). Name invented
RwBool PS2SpriteCornersBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2SpriteCornersWritePacket();
    SpriteBridgeMaterialColour(pData);
    BuildingBridgeTexture(pData);
    // alpha test: pass from 0x40 up, the rest only writes the frame buffer
    RwUInt32 alphaTest = SCE_GS_SET_TEST(1, SCE_GS_ALPHA_GEQUAL, 0x40, SCE_GS_AFAIL_FB_ONLY, 0, 0, 0, 0);
    skyTest_1 = (skyTest_1 & ~0xFFFF) | alphaTest;
    SpriteBridgeStartUploads();
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    // the second VU1 code for the render function's alternate state
    pData->vu1CodeIndex = gbPS2SpriteCornersAlternateCode;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    return BuildingBridgeEnd(pData);
}

RwBool8 PS2TexturedTrianglesAlternateWritePacket()
{
    const RwBool available = _rwDMAOpenVIFPkt(0, 3);
    if (available)
    {
        SpritePacketWord packet;
        packet.word[0] = DMA_TAG_CNT | 1;
        packet.word[1] = 0;
        packet.word[2] = VifStCycl(4, 4);
        packet.word[3] = VifUnpack(VU_GIFTAG_ADDRESS, 1, VIF_UNPACK_V4_32);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        // Repeat ST, RGBAQ, XYZF2 for the triangle's three vertices.
        packet.dword[1] = GIF_ST_RGBAQ_XYZF2 | ((RwUInt64)GIF_ST_RGBAQ_XYZF2 << 12) |
                          ((RwUInt64)GIF_ST_RGBAQ_XYZF2 << 24);
        const RwUInt64 fog = (RwUInt32)(gbPS2TexturedTrianglesAlternateFog << PRIM_FOG_SHIFT);
        const RwUInt64 texture = (RwUInt32)(gbPS2TexturedTrianglesAlternateTextured << PRIM_TEXTURE_SHIFT);
        const RwUInt64 primitive =
            (fog | PRIM_ALPHA_BLEND) | texture | PRIM_TRIANGLE_LIST | PRIM_GOURAUD_SHADING;
        packet.dword[0] = GifPackedTag(primitive, 9);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

// Registered by the alternate textured triangle material pipeline (0x00898700). Name invented
RwBool PS2TexturedTrianglesAlternateBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2TexturedTrianglesAlternateWritePacket();
    SpriteBridgeMaterialColour(pData);
    BuildingBridgeTexture(pData);
    // RenderWare's GIF tag and colour scale without the texture: the packet header gives the triangles' primitive
    skyPrim_State &= ~0x10;
    SpriteBridgeStartUploads();
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    BuildingBridgeEnd(pData);
    // the texture bit back as the render function found it
    if (gbPS2TexturedTrianglesAlternateTextured)
        skyPrim_State |= 0x10;
    else
        skyPrim_State &= ~0x10;
    return TRUE;
}

// The sprite bridge (0x58D930) starts with this seven-register GIF tag for sprite quads.
RwBool8 PS2SpriteWritePacket()
{
    const RwBool8 available = _rwDMAOpenVIFPkt(0, 3);
    if (available)
    {
        SpritePacketWord packet;
        packet.word[0] = DMA_TAG_CNT | 1;
        packet.word[1] = 0;
        packet.word[2] = VifStCycl(4, 4);
        packet.word[3] = VifUnpack(VU_GIFTAG_ADDRESS, 1, VIF_UNPACK_V4_32);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        packet.dword[1] = GIF_ST_RGBAQ_XYZF2 | (GIF_ST_XYZF2 << 12) | (GIF_ST_XYZF2 << 20);
        packet.dword[0] = GifPackedTag(SPRITE_PRIM, 7);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

// Registered by the sprite material pipeline (0x00896CB0). Name invented
RwBool PS2SpriteBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2SpriteWritePacket();
    SpriteBridgeMaterialColour(pData);
    BuildingBridgeTexture(pData);
    // alpha test: pass from 0x40 up, the rest only writes the frame buffer
    RwUInt32 alphaTest = SCE_GS_SET_TEST(1, SCE_GS_ALPHA_GEQUAL, 0x40, SCE_GS_AFAIL_FB_ONLY, 0, 0, 0, 0);
    skyTest_1 = (skyTest_1 & ~0xFFFF) | alphaTest;
    SpriteBridgeStartUploads();
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    return BuildingBridgeEnd(pData);
}

const PS2TexturedTriangle *gPS2TexturedTrianglesTriangles;
RxPipeline *gPS2TexturedTrianglesAtomicPipeline;
RwBool8 gbPS2TexturedTrianglesFog;
bool gbPS2TexturedTrianglesTextured = true;

RwBool PS2TexturedTrianglesRender(PS2TexturedTriangle *triangles, RwInt32 count, RwMatrix *matrix)
{
    if (triangles)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2TexturedTrianglesTriangles = triangles;
        const RwUInt64 primitive = skyPrim_State;
        gbPS2TexturedTrianglesFog = (primitive & 0x20) != 0;
        RwBool textured = (primitive & 0x10) != 0;
        gbPS2TexturedTrianglesTextured = textured;

        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2TexturedTrianglesTriangles;
        pPool->stride = sizeof(PS2TexturedTriangle);
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gPS2TexturedTrianglesAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        RpSkySelectTrueTLClipper(FALSE);
        RxPipelineExecute(gPS2TexturedTrianglesAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}


struct PS2SpriteQuad
{
    RwV3d position[3];
    RwUInt8 pad24[12];
    RwReal rectangle[4];
    RwRGBA colour;
    RwUInt8 pad44[12];
};

const PS2SpriteQuad *gPS2SpriteQuadsVertices;
RxPipeline *gPS2SpriteQuadsAtomicPipeline;
RwBool8 gbPS2SpriteQuadsFog;
const PS2SpriteCorners *gPS2SpriteQuadsAlternateVertices;
RxPipeline *gPS2SpriteQuadsAlternateAtomicPipeline;
const PS2SpriteVertex *gPS2Sprite2dVertices;
RxPipeline *gPS2Sprite2dAtomicPipeline;
RwBool gbPS2Sprite2dAlternateCode;

// the material pipelines AtomicMaterialPipelines_overlay.cpp creates (each with the atomic pipeline after it)
RxPipeline *gPS2Sprite2dMaterialPipeline;
RxPipeline *gPS2SpriteQuadsAlternateMaterialPipeline;
RxPipeline *gPS2SpriteQuadsMaterialPipeline;
RxPipeline *gPS2TexturedTrianglesMaterialPipeline;
RxPipeline *gPS2SpriteCornersMaterialPipeline;
RxPipeline *gPS2SpriteMaterialPipeline;
RxPipeline *gPS2TexturedTrianglesAlternateMaterialPipeline;

RwBool PS2SpriteQuadsRender(PS2SpriteQuad *vertices, RwInt32 count, RwMatrix *matrix, RwBool fog)
{
    if (vertices)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2SpriteQuadsVertices = vertices;
        gbPS2SpriteQuadsFog = fog;
        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2SpriteQuadsVertices;
        pPool->stride = sizeof(PS2SpriteQuad);
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gPS2SpriteQuadsAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        RpSkySelectTrueTLClipper(FALSE);
        RxPipelineExecute(gPS2SpriteQuadsAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}

RwBool PS2SpriteQuadsAlternateRender(PS2SpriteCorners *vertices, RwInt32 count, RwMatrix *matrix)
{
    if (vertices)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2SpriteQuadsAlternateVertices = vertices;
        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2SpriteQuadsAlternateVertices;
        pPool->stride = sizeof(PS2SpriteCorners);
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gPS2SpriteQuadsAlternateAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        RpSkySelectTrueTLClipper(FALSE);
        RxPipelineExecute(gPS2SpriteQuadsAlternateAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}

RwBool PS2Sprite2dRender(PS2SpriteVertex *vertices, RwInt32 count, RwMatrix *matrix, RwBool alternate)
{
    if (vertices)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2Sprite2dVertices = vertices;
        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2Sprite2dVertices;
        pPool->stride = sizeof(PS2SpriteVertex);
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gPS2Sprite2dAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        if (alternate)
            gbPS2Sprite2dAlternateCode = TRUE;
        else
            gbPS2Sprite2dAlternateCode = FALSE;
        RpSkySelectTrueTLClipper(FALSE);
        RxPipelineExecute(gPS2Sprite2dAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}


RwBool PS2SpriteQuadsAlternateInstance(PS2SpriteMeshData *pData, void **clusters)
{
    const RpMesh *pMesh = pData->mesh;
    RwReal *pPosition = (RwReal *)clusters[0];
    RwReal *pRectangle = (RwReal *)clusters[1];
    RwUInt8 *pColour = (RwUInt8 *)clusters[2];
    RwReal *pSecondPosition = (RwReal *)clusters[3];
    RwReal *pThirdPosition = (RwReal *)clusters[4];
    RwInt16 *pTopUV = (RwInt16 *)clusters[5];
    RwInt16 *pBottomUV = (RwInt16 *)clusters[6];
    const PS2SpriteCorners *pVertex = gPS2SpriteQuadsAlternateVertices;
    RwInt32 count = pMesh->numIndices;

    for (RwInt32 i = 0; i < count; i++, pVertex++)
    {
        *pPosition++ = pVertex->position[0].x;
        *pPosition++ = pVertex->position[0].y;
        *pPosition++ = pVertex->position[0].z;
        *pRectangle++ = pVertex->rectangle[0];
        *pRectangle++ = pVertex->rectangle[1];
        *pRectangle++ = pVertex->rectangle[2];
        *pRectangle++ = pVertex->rectangle[3];
        *pColour++ = pVertex->colour.red;
        *pColour++ = pVertex->colour.green;
        *pColour++ = pVertex->colour.blue;
        *pColour++ = pVertex->colour.alpha;
        *pSecondPosition++ = pVertex->position[1].x;
        *pSecondPosition++ = pVertex->position[1].y;
        *pSecondPosition++ = pVertex->position[1].z;
        *pThirdPosition++ = pVertex->position[2].x;
        *pThirdPosition++ = pVertex->position[2].y;
        *pThirdPosition++ = pVertex->position[2].z;
        *pTopUV++ = pVertex->topUV[0];
        *pTopUV++ = pVertex->topUV[1];
        *pTopUV++ = pVertex->topUV[2];
        *pTopUV++ = pVertex->topUV[3];
        *pBottomUV++ = pVertex->bottomUV[0];
        *pBottomUV++ = pVertex->bottomUV[1];
        *pBottomUV++ = pVertex->bottomUV[2];
        *pBottomUV++ = pVertex->bottomUV[3];
    }
    gPS2SpriteQuadsAlternateVertices = pVertex;
    return TRUE;
}


RwBool PS2TexturedTrianglesInstance(PS2SpriteMeshData *pData, void **clusters)
{
    const RpMesh *pMesh = pData->mesh;
    RwReal *pPosition = (RwReal *)clusters[0];
    RwReal *pSecondPosition = (RwReal *)clusters[1];
    RwReal *pThirdPosition = (RwReal *)clusters[2];
    RwUInt32 *pFirstColour = (RwUInt32 *)clusters[3];
    RwInt16 *pTexCoords = (RwInt16 *)clusters[4];
    RwUInt32 *pSecondColour = (RwUInt32 *)clusters[5];
    RwUInt32 *pThirdColour = (RwUInt32 *)clusters[6];
    const RwInt32 count = pMesh->numIndices;
    const PS2TexturedTriangle *pTriangle = gPS2TexturedTrianglesTriangles;
    const RwReal uvScale = 1.0f / 4096.0f;

    for (RwInt32 i = 0; i < count; i++, pTriangle++)
    {
        *pPosition++ = pTriangle->positions[0].x;
        *pPosition++ = pTriangle->positions[0].y;
        *pPosition++ = pTriangle->positions[0].z;
        *pSecondPosition++ = pTriangle->positions[1].x;
        *pSecondPosition++ = pTriangle->positions[1].y;
        *pSecondPosition++ = pTriangle->positions[1].z;
        *pSecondPosition++ = uvScale * pTriangle->uv[2][0];
        *pThirdPosition++ = pTriangle->positions[2].x;
        *pThirdPosition++ = pTriangle->positions[2].y;
        *pThirdPosition++ = pTriangle->positions[2].z;
        *pThirdPosition++ = uvScale * pTriangle->uv[2][1];
        *pFirstColour++ = *(const RwUInt32 *)&pTriangle->colors[0];
        *pTexCoords++ = pTriangle->uv[0][0];
        *pTexCoords++ = pTriangle->uv[0][1];
        *pTexCoords++ = pTriangle->uv[1][0];
        *pTexCoords++ = pTriangle->uv[1][1];
        *pSecondColour++ = *(const RwUInt32 *)&pTriangle->colors[1];
        *pThirdColour++ = *(const RwUInt32 *)&pTriangle->colors[2];
    }
    gPS2TexturedTrianglesTriangles = pTriangle;
    return TRUE;
}

RwBool PS2Sprite2dInstance(PS2SpriteMeshData *pData, void **clusters)
{
    RpMesh *pMesh = pData->mesh;
    RwReal *pPosition = (RwReal *)clusters[0];
    RwUInt8 *pColour = (RwUInt8 *)clusters[1];
    RwReal *pShape = (RwReal *)clusters[2];
    RwInt16 *pTexCoords = (RwInt16 *)clusters[3];
    const PS2SpriteVertex *pVertex = gPS2Sprite2dVertices;

    for (RwUInt32 i = 0; i < pMesh->numIndices; i++, pVertex++)
    {
        *pPosition++ = pVertex->position.x;
        *pPosition++ = pVertex->position.y;
        *pPosition++ = pVertex->position.z;
        *pColour++ = pVertex->colour.red;
        *pColour++ = pVertex->colour.green;
        *pColour++ = pVertex->colour.blue;
        *pColour++ = pVertex->colour.alpha;
        *pShape++ = pVertex->halfSize.x;
        *pShape++ = pVertex->halfSize.y;
        *pShape++ = pVertex->sine;
        *pShape++ = pVertex->cosine;
        *pTexCoords++ = pVertex->u1;
        *pTexCoords++ = pVertex->v1;
        *pTexCoords++ = pVertex->u2;
        *pTexCoords++ = pVertex->v2;
    }
    gPS2Sprite2dVertices = pVertex;
    return TRUE;
}

RwBool PS2SpriteQuadsInstance(PS2SpriteMeshData *pData, void **clusters)
{
    const RpMesh *pMesh = pData->mesh;
    RwReal *pPosition = (RwReal *)clusters[0];
    RwUInt8 *pColour = (RwUInt8 *)clusters[1];
    RwReal *pSecondPosition = (RwReal *)clusters[2];
    RwReal *pThirdPosition = (RwReal *)clusters[3];
    RwReal *pRectangle = (RwReal *)clusters[4];
    const PS2SpriteQuad *pVertex = gPS2SpriteQuadsVertices;
    const RwInt32 count = pMesh->numIndices;

    for (RwInt32 i = 0; i < count; i++, pVertex++)
    {
        *pPosition++ = pVertex->position[0].x;
        *pPosition++ = pVertex->position[0].y;
        *pPosition++ = pVertex->position[0].z;
        *pColour++ = pVertex->colour.red;
        *pColour++ = pVertex->colour.green;
        *pColour++ = pVertex->colour.blue;
        *pColour++ = pVertex->colour.alpha;
        *pSecondPosition++ = pVertex->position[1].x;
        *pSecondPosition++ = pVertex->position[1].y;
        *pSecondPosition++ = pVertex->position[1].z;
        *pThirdPosition++ = pVertex->position[2].x;
        *pThirdPosition++ = pVertex->position[2].y;
        *pThirdPosition++ = pVertex->position[2].z;
        *pRectangle++ = pVertex->rectangle[0];
        *pRectangle++ = pVertex->rectangle[1];
        *pRectangle++ = pVertex->rectangle[2];
        *pRectangle++ = pVertex->rectangle[3];
    }
    gPS2SpriteQuadsVertices = pVertex;
    return TRUE;
}

RwBool8 PS2TexturedTrianglesWritePacket()
{
    const RwBool available = _rwDMAOpenVIFPkt(0, 3);
    if (available)
    {
        SpritePacketWord packet;
        packet.word[0] = DMA_TAG_CNT | 1;
        packet.word[1] = 0;
        packet.word[2] = VifStCycl(4, 4);
        packet.word[3] = VifUnpack(VU_GIFTAG_ADDRESS, 1, VIF_UNPACK_V4_32);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        // Repeat ST, RGBAQ, XYZF2 for the triangle's three vertices.
        packet.dword[1] = GIF_ST_RGBAQ_XYZF2 | ((RwUInt64)GIF_ST_RGBAQ_XYZF2 << 12) |
                          ((RwUInt64)GIF_ST_RGBAQ_XYZF2 << 24);
        const RwUInt64 fog = (RwUInt32)(gbPS2TexturedTrianglesFog << PRIM_FOG_SHIFT);
        const RwUInt64 texture = (RwUInt32)(gbPS2TexturedTrianglesTextured << PRIM_TEXTURE_SHIFT);
        const RwUInt64 primitive =
            (fog | PRIM_ALPHA_BLEND) | texture | PRIM_TRIANGLE_LIST | PRIM_GOURAUD_SHADING;
        packet.dword[0] = GifPackedTag(primitive, 9);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

// Registered by the textured triangle material pipeline (0x00898130). Name invented
RwBool PS2TexturedTrianglesBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2TexturedTrianglesWritePacket();
    SpriteBridgeMaterialColour(pData);
    BuildingBridgeTexture(pData);
    // RenderWare's GIF tag and colour scale without the texture: the packet header gives the triangles' primitive
    skyPrim_State &= ~0x10;
    SpriteBridgeStartUploads();
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    // the second VU1 code: the fogging one
    if (gbPS2TexturedTrianglesFog)
        pData->vu1CodeIndex = 1;
    else
        pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    BuildingBridgeEnd(pData);
    // the texture bit back as the render function found it
    if (gbPS2TexturedTrianglesTextured)
        skyPrim_State |= 0x10;
    else
        skyPrim_State &= ~0x10;
    return TRUE;
}

RwBool8 PS2Sprite2dWritePacket()
{
    const RwBool8 available = _rwDMAOpenVIFPkt(0, 3);
    if (available)
    {
        SpritePacketWord packet;
        packet.word[0] = DMA_TAG_CNT | 1;
        packet.word[1] = 0;
        packet.word[2] = VifStCycl(4, 4);
        packet.word[3] = VifUnpack(VU_GIFTAG_ADDRESS, 1, VIF_UNPACK_V4_32);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        packet.dword[1] = GIF_ST_RGBAQ_XYZF2 | (GIF_ST_XYZF2 << 12) | (GIF_ST_XYZF2 << 20) |
                          ((RwUInt64)GS_XYZF2 << 28) | ((RwUInt64)GIF_ST_XYZF2 << 32) |
                          ((RwUInt64)GIF_ST_XYZF2 << 40);
        packet.dword[0] = GifPackedTag(SPRITE_PRIM, 12);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

// Registered by the screen-sprite material pipeline (0x00896860). Name invented
RwBool PS2Sprite2dBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2Sprite2dWritePacket();
    SpriteBridgeMaterialColour(pData);
    BuildingBridgeTexture(pData);
    SpriteBridgeStartUploads();
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    // the second VU1 code for the render function's alternate state
    pData->vu1CodeIndex = gbPS2Sprite2dAlternateCode;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    return BuildingBridgeEnd(pData);
}

RwBool8 PS2SpriteQuadsAlternateWritePacket()
{
    const RwBool available = _rwDMAOpenVIFPkt(0, 3);
    if (available)
    {
        SpritePacketWord packet;
        packet.word[0] = DMA_TAG_CNT | 1;
        packet.word[1] = 0;
        packet.word[2] = VifStCycl(4, 4);
        packet.word[3] = VifUnpack(VU_GIFTAG_ADDRESS, 1, VIF_UNPACK_V4_32);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        packet.dword[1] = GIF_ST_RGBAQ_XYZF2 | (GIF_ST_XYZF2 << 12) | (GIF_ST_XYZF2 << 20) |
                          ((RwUInt64)GS_XYZF2 << 28) | ((RwUInt64)GIF_ST_XYZF2 << 32) |
                          ((RwUInt64)GIF_ST_XYZF2 << 40);
        packet.dword[0] = GifPackedTag(SPRITE_PRIM, 12);
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

// Registered by the alternate sprite-quad material pipeline (0x00897B80). Name invented
RwBool PS2SpriteQuadsAlternateBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2SpriteQuadsAlternateWritePacket();
    SpriteBridgeMaterialColour(pData);
    BuildingBridgeTexture(pData);
    SpriteBridgeStartUploads();
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    return BuildingBridgeEnd(pData);
}

RwBool8 PS2SpriteQuadsWritePacket()
{
    const RwBool available = _rwDMAOpenVIFPkt(0, 3);
    if (available)
    {
        SpritePacketWord packet;
        packet.word[0] = DMA_TAG_CNT | 1;
        packet.word[1] = 0;
        packet.word[2] = VifStCycl(4, 4);
        packet.word[3] = VifUnpack(VU_GIFTAG_ADDRESS, 1, VIF_UNPACK_V4_32);
        RwUInt32 prim = SPRITE_PRIM;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        if (gbPS2SpriteQuadsFog)
            prim |= 1 << PRIM_FOG_SHIFT;
        const RwUInt64 primitiveField = (RwUInt32)(prim << 15);
        packet.dword[1] = GIF_ST_RGBAQ_XYZF2 | (GIF_ST_XYZF2 << 12) | (GIF_ST_XYZF2 << 20) |
                          ((RwUInt64)GS_XYZF2 << 28) | ((RwUInt64)GIF_ST_XYZF2 << 32) |
                          ((RwUInt64)GIF_ST_XYZF2 << 40);
        packet.dword[0] = (primitiveField | ((RwUInt64)12 << 28) | ((RwUInt64)1 << 14)) << 32;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

// Registered by the sprite-quad material pipeline (0x008970F0). Name invented
RwBool PS2SpriteQuadsBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2SpriteQuadsWritePacket();
    SpriteBridgeMaterialColour(pData);
    BuildingBridgeTexture(pData);
    SpriteBridgeStartUploads();
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    // the second VU1 code: the fogging one
    if (gbPS2SpriteQuadsFog)
        pData->vu1CodeIndex = 1;
    else
        pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    return BuildingBridgeEnd(pData);
}

// The immediate-mode setup initializes a one-mesh cache (0x394EE0).
struct PS2ImmediateModeMeshState
{
    RwUInt32 flags;
    RwUInt32 reserved4;
    RwUInt32 count;
    RwUInt32 reservedC;
    RwImVertexIndex *indices;
    RwUInt32 numIndices;
    const RpMaterial *material;
};

struct rwPS2AllPipeData
{
    RwUInt32 reserved0[3];
    PS2ImmediateModeMeshState *meshState;
    RwMeshCache *meshCache;
    RwUInt32 pipelineFlags;
    RwUInt32 reserved18[4];
    RwUInt8 vifFlags;
    RwUInt8 primitiveGroupSize;
};

struct PS2ImmediateModeGlobals
{
    RwUInt8 reserved0[0x27];
    RwUInt8 primitiveFlags[rwPRIMTYPEPOINTLIST + 1];
};

extern PS2ImmediateModeMeshState skyIm3DMeshHeader;
extern RwMeshCache skyIm3DMeshCache;
extern RwInt32 meshModule;
extern RwUInt8 skyTransType;
// the immediate-mode pipelines' meshes' materials (untextured white, alpha 254), in .data after each material
// pipeline's VU program table
RpMaterial gPS2TexturedTrianglesAlternateMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

enum
{
    PS2_IMMEDIATE_CLIP = 1,
    PS2_IMMEDIATE_NO_CLIP = 2,
};

#pragma push
#pragma auto_inline on
static inline void SetImmediateModeClipMode(const PS2Im3DStash &stash, RwInt32 *pMode)
{
    if (stash.flags & rwIM3D_NOCLIP)
        *pMode = PS2_IMMEDIATE_NO_CLIP;
}
static inline RwBool SetupPS2ImmediateModeAtomic(rwPS2AllPipeData *pObject, RwMatrix **pMatrix,
                                                 const RpMaterial *pMaterial)
{
    PS2Im3DPool *pPool = _rwIm3DGetPool();
    PS2Im3DStash &stash = pPool->stash;
    pObject->meshCache = &skyIm3DMeshCache;
    pObject->meshState = &skyIm3DMeshHeader;
    pObject->meshState->count = stash.numIndices;
    pObject->meshState->reservedC = 0;
    pObject->meshState->flags = 0;
    const PS2ImmediateModeGlobals *pGlobals =
        (const PS2ImmediateModeGlobals *)((const RwUInt8 *)RwEngineInstance + meshModule);
    RwUInt8 primType = stash.primType;
    pObject->meshState->flags = (pObject->meshState->flags & ~0xFF) | pGlobals->primitiveFlags[primType];
    if (!stash.indices)
        pObject->meshState->flags |= 0x100;
    pObject->meshCache->meshes[0] = NULL;
    PS2ImmediateModeMeshState *pMeshState = pObject->meshState;
    pMeshState->material = pMaterial;
    pMeshState->indices = stash.indices;
    pMeshState->numIndices = stash.numIndices;
    pObject->pipelineFlags = 0x7FFF8;
    RwMatrix *pView = RwCameraGetViewMatrix((RwCamera *)RWSRCGLOBAL(curCamera));
    if (stash.ltm)
        RwMatrixMultiply(*pMatrix, stash.ltm, pView);
    else
        *pMatrix = pView;

    RwInt32 clipMode = PS2_IMMEDIATE_CLIP;
    // TODO(#638) Recover the original storage for this clip-mode output parameter.
    RwInt32 *pMode = &clipMode;
    SetImmediateModeClipMode(stash, pMode);

    const RwUInt32 flags = pObject->meshState->flags;
    const RwInt32 mode = clipMode;
    if ((flags & 1) == 1)
    {
        pObject->primitiveGroupSize = 4;
        pObject->vifFlags = skyTransType;
    }
    else if ((flags & 0xFF) == 0 || (flags & 2) == 2)
    {
        pObject->primitiveGroupSize = 3;
        pObject->vifFlags = skyTransType | 4;
    }
    else if ((flags & 0x10) == 0x10)
    {
        pObject->primitiveGroupSize = 4;
        pObject->vifFlags = skyTransType;
    }
    else if ((flags & 8) == 8)
    {
        pObject->primitiveGroupSize = 2;
        pObject->vifFlags = skyTransType | 0x10;
    }
    else
    {
        pObject->primitiveGroupSize = 1;
        pObject->vifFlags = skyTransType | 0x14;
    }
    if (mode != PS2_IMMEDIATE_NO_CLIP)
        pObject->vifFlags |= 2;
    return TRUE;
}
#pragma pop

RwBool PS2TexturedTrianglesAlternateAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2TexturedTrianglesAlternateMeshMaterial);
}

RpMaterial gPS2SpriteMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };
RpMaterial gPS2SpriteCornersMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };
RpMaterial gPS2Sprite2dMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };
RpMaterial gImmediateMode3DMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

RwBool PS2SpriteAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteMeshMaterial);
}

RwBool PS2SpriteCornersAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteCornersMeshMaterial);
}

RwBool PS2Sprite2dAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2Sprite2dMeshMaterial);
}

RwBool ImmediateMode3DAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gImmediateMode3DMeshMaterial);
}

RpMaterial gGrassMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

RwBool GrassAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gGrassMeshMaterial);
}

RpMaterial gPS2SpriteQuadsAlternateMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

RwBool PS2SpriteQuadsAlternateAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteQuadsAlternateMeshMaterial);
}

RpMaterial gPS2SpriteQuadsMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

RwBool PS2SpriteQuadsAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteQuadsMeshMaterial);
}

RpMaterial gPS2TexturedTrianglesMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

RwBool PS2TexturedTrianglesAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2TexturedTrianglesMeshMaterial);
}
