// The screen-sprite pipeline (3c3780-3c4350): its instance, packet header, bridge, atomic setup and render functions,
// with the material pipeline's VU program table, the mesh's material and the clusters AtomicMaterialPipelines_overlay.cpp
// (INIT.PM) creates its pipelines with. The other sprite pipelines are files of their own: SpriteQuadsPipelinePS2.cpp,
// TexturedTrianglesPipelinePS2.cpp, SpriteCornersPipelinePS2.cpp and TexturedTrianglesAlternatePipelinePS2.cpp
#include "PS2SpritePipeline.h"

extern const RwUInt32 vu_005CB390[];

// the material pipelines' VU program tables (32 slots, the first 16 the default program to begin with, which the
// init overlay's pipeline functions set) and the immediate-mode meshes' materials (untextured white, alpha 254)
const RwUInt32 *gSprite2dVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
RpMaterial gPS2Sprite2dMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

// each pipeline's vertices for its instance callback, its material and atomic pipelines and its render state
RxPipeline *gPS2Sprite2dMaterialPipeline;
RxPipeline *gPS2Sprite2dAtomicPipeline;
const PS2SpriteVertex *gPS2Sprite2dVertices;
RwBool gbPS2Sprite2dAlternateCode;

// the material pipelines' clusters (AtomicMaterialPipelines_overlay.cpp sets them up)
PS2MaterialCluster gSprite2dXyzCluster;
PS2MaterialCluster gSprite2dRgbaCluster;
PS2MaterialCluster gSprite2dUser1Cluster;
PS2MaterialCluster gSprite2dUser2Cluster;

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

RwBool PS2Sprite2dAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2Sprite2dMeshMaterial);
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
