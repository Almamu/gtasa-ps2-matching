// The alternate textured-triangle pipeline (5a15b0-5a2230), as SpritePipelinePS2.cpp has the screen sprites' (name
// invented)
#include "PS2SpritePipeline.h"

extern const RwUInt32 vu_005CB390[];

// the material pipelines' VU program tables (32 slots, the first 16 the default program to begin with, which the
// init overlay's pipeline functions set) and the immediate-mode meshes' materials (untextured white, alpha 254)
const RwUInt32 *gTexturedTrianglesAlternateVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
RpMaterial gPS2TexturedTrianglesAlternateMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

// each pipeline's vertices for its instance callback, its material and atomic pipelines and its render state
bool gbPS2TexturedTrianglesAlternateTextured = true;
RxPipeline *gPS2TexturedTrianglesAlternateMaterialPipeline;
RxPipeline *gPS2TexturedTrianglesAlternateAtomicPipeline;
const PS2TexturedTriangle *gPS2TexturedTrianglesAlternateTriangles;
RwBool8 gbPS2TexturedTrianglesAlternateFog;

// the material pipelines' clusters (AtomicMaterialPipelines_overlay.cpp sets them up)
PS2MaterialCluster gTexturedTrianglesAlternateXyzCluster;
PS2MaterialCluster gTexturedTrianglesAlternateXyzwCluster;
PS2MaterialCluster gTexturedTrianglesAlternateUv2Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateRgbaCluster;
PS2MaterialCluster gTexturedTrianglesAlternateUser1Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateUser2Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateUser3Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateUvCluster;
PS2MaterialCluster gTexturedTrianglesAlternateNormalCluster;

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

RwBool PS2TexturedTrianglesAlternateAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gPS2TexturedTrianglesAlternateMeshMaterial);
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
