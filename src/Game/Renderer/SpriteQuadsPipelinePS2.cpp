// The sprite-quad pipelines, the alternate one and the plain one (4ac0b0-4ad8c0), as SpritePipelinePS2.cpp has the
// screen sprites' (name invented)
#include "PS2SpritePipeline.h"

extern const RwUInt32 vu_005CB390[];

// the material pipelines' VU program tables (32 slots, the first 16 the default program to begin with, which the
// init overlay's pipeline functions set) and the immediate-mode meshes' materials (untextured white, alpha 254)
const RwUInt32 *gSpriteQuadsAlternateVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
RpMaterial gPS2SpriteQuadsAlternateMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };
const RwUInt32 *gSpriteQuadsVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
RpMaterial gPS2SpriteQuadsMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

// each pipeline's vertices for its instance callback, its material and atomic pipelines and its render state
RxPipeline *gPS2SpriteQuadsAlternateMaterialPipeline;
RxPipeline *gPS2SpriteQuadsAlternateAtomicPipeline;
const PS2SpriteCorners *gPS2SpriteQuadsAlternateVertices;
RxPipeline *gPS2SpriteQuadsMaterialPipeline;
RxPipeline *gPS2SpriteQuadsAtomicPipeline;
const PS2SpriteQuad *gPS2SpriteQuadsVertices;
RwBool8 gbPS2SpriteQuadsFog;

// the material pipelines' clusters (AtomicMaterialPipelines_overlay.cpp sets them up)
PS2MaterialCluster gSpriteQuadsAlternateXyzCluster;
PS2MaterialCluster gSpriteQuadsAlternateUser3Cluster;
PS2MaterialCluster gSpriteQuadsAlternateUser4Cluster;
PS2MaterialCluster gSpriteQuadsAlternateRgbaCluster;
PS2MaterialCluster gSpriteQuadsAlternateUser1Cluster;
PS2MaterialCluster gSpriteQuadsAlternateUser2Cluster;
PS2MaterialCluster gSpriteQuadsAlternateXyzwCluster;
PS2MaterialCluster gSpriteQuadsXyzCluster;
PS2MaterialCluster gSpriteQuadsRgbaCluster;
PS2MaterialCluster gSpriteQuadsUser1Cluster;
PS2MaterialCluster gSpriteQuadsUser2Cluster;
PS2MaterialCluster gSpriteQuadsUser3Cluster;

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

RwBool PS2SpriteQuadsAlternateAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteQuadsAlternateMeshMaterial);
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

RwBool PS2SpriteQuadsAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2SpriteQuadsMeshMaterial);
}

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
