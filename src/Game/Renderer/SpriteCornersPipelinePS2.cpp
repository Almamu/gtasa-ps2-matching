// The sprite-corner and sprite pipelines (58cb10-58e340), as SpritePipelinePS2.cpp has the screen sprites' (name
// invented)
#include "PS2SpritePipeline.h"

extern const RwUInt32 vu_005CB390[];

// the material pipelines' VU program tables (32 slots, the first 16 the default program to begin with, which the
// init overlay's pipeline functions set) and the immediate-mode meshes' materials (untextured white, alpha 254)
const RwUInt32 *gSpriteCornersVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
RpMaterial gPS2SpriteCornersMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };
const RwUInt32 *gSpriteVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
RpMaterial gPS2SpriteMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

// each pipeline's vertices for its instance callback, its material and atomic pipelines and its render state
RxPipeline *gPS2SpriteCornersMaterialPipeline;
RxPipeline *gPS2SpriteCornersAtomicPipeline;
const PS2SpriteCorners *gPS2SpriteCornersVertices;
RwUInt8 gbPS2SpriteCornersFog;
RwUInt8 gbPS2SpriteCornersAlternateCode;
RxPipeline *gPS2SpriteMaterialPipeline;
RxPipeline *gPS2SpriteAtomicPipeline;
const PS2SpriteVertex *gPS2SpriteVertices;

// the material pipelines' clusters (AtomicMaterialPipelines_overlay.cpp sets them up)
PS2MaterialCluster gSpriteCornersXyzCluster;
PS2MaterialCluster gSpriteCornersUser3Cluster;
PS2MaterialCluster gSpriteCornersUser4Cluster;
PS2MaterialCluster gSpriteCornersRgbaCluster;
PS2MaterialCluster gSpriteCornersUser1Cluster;
PS2MaterialCluster gSpriteCornersUser2Cluster;
PS2MaterialCluster gSpriteCornersXyzwCluster;
PS2MaterialCluster gSpriteXyzCluster;
PS2MaterialCluster gSpriteRgbaCluster;
PS2MaterialCluster gSpriteUser1Cluster;
PS2MaterialCluster gSpriteUser2Cluster;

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

RwBool PS2SpriteCornersAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteCornersMeshMaterial);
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

RwBool PS2SpriteAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteMeshMaterial);
}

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
