// The textured-triangle pipeline (4b0a60-4b1700), as SpritePipelinePS2.cpp has the screen sprites' (name invented)
#include "PS2SpritePipeline.h"

extern const RwUInt32 vu_005CB390[];

// the material pipelines' VU program tables (32 slots, the first 16 the default program to begin with, which the
// init overlay's pipeline functions set) and the immediate-mode meshes' materials (untextured white, alpha 254)
const RwUInt32 *gTexturedTrianglesVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
RpMaterial gPS2TexturedTrianglesMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

// each pipeline's vertices for its instance callback, its material and atomic pipelines and its render state
bool gbPS2TexturedTrianglesTextured = true;
RxPipeline *gPS2TexturedTrianglesMaterialPipeline;
RxPipeline *gPS2TexturedTrianglesAtomicPipeline;
const PS2TexturedTriangle *gPS2TexturedTrianglesTriangles;
RwBool8 gbPS2TexturedTrianglesFog;

// the material pipelines' clusters (AtomicMaterialPipelines_overlay.cpp sets them up)
PS2MaterialCluster gTexturedTrianglesXyzCluster;
PS2MaterialCluster gTexturedTrianglesXyzwCluster;
PS2MaterialCluster gTexturedTrianglesUv2Cluster;
PS2MaterialCluster gTexturedTrianglesRgbaCluster;
PS2MaterialCluster gTexturedTrianglesUser1Cluster;
PS2MaterialCluster gTexturedTrianglesUser2Cluster;
PS2MaterialCluster gTexturedTrianglesUser3Cluster;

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

RwBool PS2TexturedTrianglesAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2TexturedTrianglesMeshMaterial);
}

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
