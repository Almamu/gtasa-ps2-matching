#include "PC_GrassRenderer.h"

#include "../Renderer/PS2Im3D.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850800-8508a0, PC #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include "MBR/PS2BuildingBridge.h"
#include "../Renderer/PS2Im3DAtomicSetup.h"
#include "../RwStuff/PS2MaterialPipeline.h"

extern const RwUInt32 vu_005D1F50[];

// The main PS2 initializer sets the grass camera position to zero at 0x0065A5C0.
CVector CGrassRenderer::m_vecCameraPos(0.0f, 0.0f, 0.0f);
float CGrassRenderer::m_windBending;
float CGrassRenderer::m_farDist = 60.0f * 60.0f;
float CGrassRenderer::m_closeDist = 30.0f * 30.0f;
CGrassRenderer::CGrassRenderer()
{
}

CGrassRenderer::~CGrassRenderer()
{
}

void CGrassRenderer::Shutdown()
{
}

// The following draw state names are inferred from the PS2 grass pipeline (PC_PlantsMgr_overlay.cpp creates the
// pipelines).
RwMatrix *gGrassIdentityMatrix;
RxPipeline *gGrassMaterialPipeline;
RxPipeline *gGrassAtomicPipeline;
PPTriPlant *gGrassTriangles;
RwInt32 gGrassTextureIndex;
RpAtomic **gGrassPlantModels;

extern RwUInt128 *_rwDMAPktPtr;
extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);

union PS2GrassDmaPacket
{
    RwUInt128 qword;
    RwUInt64 dword[2];
    RwUInt32 word[4];
    RwReal real[4];
};

// The grass material pipeline's instance callback (CreateGrassMaterialPipeline sets it): each triangle DrawTriPlants
// handed over as the Im3D pool's vertices goes into the six clusters, gGrassTriangles moving past them. The model and
// plant count, and the two intensities, are packed in 11 bits each into the float slot after a vector. Name
// invented; the 0x2C pointer is RW's mesh, whose index count is the number of triangles
extern "C" RwBool GrassInstanceCallBack(void *pData, void **ppClusters)
{
    const RpMesh *pMesh = *reinterpret_cast<RpMesh **>(reinterpret_cast<RwUInt8 *>(pData) + 0x2C);
    RwReal *pV1 = static_cast<RwReal *>(ppClusters[0]);
    RwReal *pV2 = static_cast<RwReal *>(ppClusters[1]);
    RwUInt8 *pColor = static_cast<RwUInt8 *>(ppClusters[2]);
    RwReal *pV3 = static_cast<RwReal *>(ppClusters[3]);
    RwReal *pScale = static_cast<RwReal *>(ppClusters[4]);
    RwReal *pSeed = static_cast<RwReal *>(ppClusters[5]);
    PPTriPlant *pTri = gGrassTriangles;
    RwInt32 numTriPlants = pMesh->numIndices;

    for (RwInt32 i = 0; i < numTriPlants; i++)
    {
        union
        {
            RwUInt32 u;
            RwReal f;
        } packed;

        *pV1++ = pTri->V1.x;
        *pV1++ = pTri->V1.y;
        *pV1++ = pTri->V1.z;
        *pV1++ = pTri->wind_bend_var;

        *pV2++ = pTri->V2.x;
        *pV2++ = pTri->V2.y;
        *pV2++ = pTri->V2.z;
        // the model's half is a variable of its own: the game's or takes it first (0x48bab4: or t4,t5,t4)
        RwUInt32 model = (pTri->model_id * 48) & 0x7FF;
        packed.u = (model << 11) | (pTri->num_plants & 0x7FF);
        *pV2++ = packed.f;

        *pV3++ = pTri->V3.x;
        *pV3++ = pTri->V3.y;
        *pV3++ = pTri->V3.z;
        *pV3++ = pTri->wind_bend_scale;

        *pColor++ = pTri->color.red;
        *pColor++ = pTri->color.green;
        *pColor++ = pTri->color.blue;
        *pColor++ = pTri->color.alpha;

        *pScale++ = pTri->scale.x;
        *pScale++ = pTri->scale.y;
        *pScale++ = pTri->texture_offset.x;
        *pScale++ = pTri->texture_offset.y;

        *pSeed++ = pTri->seed;
        *pSeed++ = pTri->scale_var_xy;
        *pSeed++ = pTri->scale_var_z;
        packed.u = ((pTri->intensity_var & 0x7FF) << 11) | (pTri->intensity & 0x7FF);
        *pSeed++ = packed.f;

        pTri++;
    }

    gGrassTriangles = pTri;
    return TRUE;
}

RwBool8 CGrassRenderer::WriteSetupPacket(const PS2GrassMesh *pMesh)
{
    const RwBool available = _rwDMAOpenVIFPkt(0, 6);
    if (available)
    {
        PS2GrassDmaPacket packet;
        RwUInt128 *pDma = _rwDMAPktPtr;
        const RwUInt32 dmaTagCnt = 1u << 28;
        const RwUInt32 dmaTagRef = 3u << 28;
        const RwUInt32 vifStCycl4 = (1u << 24) | (4u << 8) | 4;
        const RwUInt32 vifUnpackV4_32 = 0x6Cu << 24;
        const RwUInt32 vifUnpackV4_16 = 0x6Du << 24;
        const RwUInt32 vuConstantsAddress = 0x2DD;
        const RwUInt32 vuMeshAddress = 0x2E0;
        packet.word[0] = dmaTagCnt | 3;
        packet.word[1] = 0;
        packet.word[2] = vifStCycl4;
        packet.word[3] = vifUnpackV4_32 | (3u << 16) | vuConstantsAddress;
        *pDma++ = packet.qword;

        // A strip uses one RGBAQ for all four vertices, each with ST and XYZF2.
        const RwUInt32 gsST = 2;
        const RwUInt32 gsRGBAQ = 1;
        const RwUInt32 gsXYZF2 = 4;
        const RwUInt32 vertexRegisters = gsST | (gsXYZF2 << 4);
        const RwUInt32 packedRegistersLow = gsST | (gsRGBAQ << 4) | (gsXYZF2 << 8)
            | (vertexRegisters << 12) | (vertexRegisters << 20) | (gsST << 28);
        const RwUInt64 prim = 4 | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6);
        const RwUInt64 packedRegisterCount = 9;
        const RwUInt64 pre = 1;
        // TODO(#692) Recover the GIFtag type that emits pcpyld before the 64-bit store.
        const RwUInt128 gifTag = (packedRegisterCount << 60) | (prim << 47) | (pre << 46);
        packet.dword[1] = packedRegistersLow | (static_cast<RwUInt64>(gsXYZF2) << 32);
        packet.dword[0] = gifTag;
        *pDma++ = packet.qword;

        const RwReal fadeRange = m_farDist - m_closeDist;
        packet.real[0] = m_farDist / fadeRange;
        packet.real[1] = -1.0f / fadeRange;
        packet.real[2] = m_windBending;
        packet.real[3] = 1.0f;
        *pDma++ = packet.qword;

        const RwV3d camera = m_vecCameraPos;
        packet.real[0] = camera.x;
        packet.real[1] = camera.y;
        packet.real[2] = camera.z;
        packet.word[3] = 1;
        *pDma++ = packet.qword;

        // Reference the mesh's 96 DMA quadwords as 192 V4-16 vectors.
        packet.word[0] = dmaTagRef | 96;
        packet.word[1] = reinterpret_cast<RwUInt32>(pMesh);
        packet.word[2] = vifStCycl4;
        packet.word[3] = vifUnpackV4_16 | (192u << 16) | vuMeshAddress;
        *pDma++ = packet.qword;
        _rwDMAPktPtr = pDma;
    }
    return available;
}

// The grass material pipeline's bridge callback (the overlay's plant pipeline setup sets it as callback 4): the
// grass's own constants when there are plant models, then RenderWare's default bridge (PS2BuildingBridge.h) with an
// alpha test of its own and the VU1 code gGrassTextureIndex picks. Name invented
extern "C" RwBool GrassBridgeCallBack(RxPS2AllPipeData *pData)
{
    if (gGrassPlantModels)
        CGrassRenderer::WriteSetupPacket((const PS2GrassMesh *)gGrassPlantModels);

    BuildingBridgeTexture(pData);

    // the alpha test (TEST_1's low half): pass where alpha >= 0x3F, else write the colour only; no destination alpha
    // test. The game ors each field in at run time, the destination test's first (0x0048BE8C)
    {
        // dest is unsigned (andi 0xFFFF, 0x0048BE70); the 64-bit first term makes the fields' ors 64-bit, so their
        // values are daddiu constants and ate's 1 isn't numExtraQW's
        RwUInt16 dest = 0;
        RwUInt32 ate = 1, atst = 5 << 1, aref = 0x3F << 4, afail = 3 << 12;
        // the fields in a local of their own, as PS2WaterSetup.cpp's alphaTest: the PS2 works skyTest_1's half out
        // first (its load and mask are numbered ahead of the fields' value), which a single expression reverses
        RwUInt64 alphaTest = (RwUInt64)((dest & 1) << 15) | ((dest & 1) << 14) | afail | aref | atst | ate;
        skyTest_1 = (skyTest_1 & ~0xFFFFL) | (alphaTest & 0xFFFF);
    }

    // start the VIF uploads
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

    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = gGrassTextureIndex;
    BuildingBridgeCode(pData);
    // counted as cleared once already, so that BuildingBridgeEnd's count never asks for the instance data's clear
    PS2AllResEntryHeader *pHeader = (PS2AllResEntryHeader *)(*pData->cacheEntryRef + 1);
    pHeader->clrCnt = 1;
    return BuildingBridgeEnd(pData);
}

// the grass material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: PC_PlantsMgr_overlay.cpp's CreateGrassMaterialPipeline sets the programs it draws with
const RwUInt32 *gGrassVUPrograms[32] = {
    vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50,
    vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50, vu_005D1F50
};
// the immediate-mode mesh's material (untextured white, alpha 254)
RpMaterial gGrassMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

// the grass material pipeline's clusters (PC_PlantsMgr_overlay.cpp sets them up)
PS2MaterialCluster gGrassVertex1Cluster;
PS2MaterialCluster gGrassVertex2Cluster;
PS2MaterialCluster gGrassVertex3Cluster;
PS2MaterialCluster gGrassColourCluster;
PS2MaterialCluster gGrassScaleCluster;
PS2MaterialCluster gGrassSeedCluster;

RwBool GrassAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gGrassMeshMaterial);
}

RwBool CGrassRenderer::DrawTriPlants(PPTriPlant *triPlants, RwInt32 numTriPlants, RpAtomic **plantModelsTab,
                                     RwMatrix *pLTM)
{
    if (!gGrassIdentityMatrix)
    {
        gGrassIdentityMatrix = RwMatrixCreate();
        RwMatrixSetIdentity(gGrassIdentityMatrix);
    }

    if (!pLTM)
        pLTM = gGrassIdentityMatrix;

    if (triPlants)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gGrassTriangles = triPlants;
        PS2Im3DPool *pool = _rwIm3DGetPool();
        pool->elements = gGrassTriangles;
        pool->stride = sizeof(PPTriPlant);
        pool->stash.ltm = pLTM;
        pool->stash.flags = 0;
        pool->stash.pipeline = gGrassAtomicPipeline;
        pool->stash.primType = rwPRIMTYPETRILIST;
        pool->stash.indices = NULL;
        pool->numElements = numTriPlants;
        pool->stash.numIndices = numTriPlants;
        pool->stash.numVerts = numTriPlants;
        gGrassPlantModels = plantModelsTab;
        gGrassTextureIndex = 0;
        RpSkySelectTrueTLClipper(FALSE);
        RxPipelineExecute(gGrassAtomicPipeline, &pool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}

void CGrassRenderer::SetGlobalCameraPos(const CVector &camPos)
{
    m_vecCameraPos = camPos;
}

void CGrassRenderer::SetCloseFarAlphaDist(float closeDist, float farDist)
{
    m_closeDist = closeDist * closeDist;
    m_farDist = farDist * farDist;
}

void CGrassRenderer::SetGlobalWindBending(float bending)
{
    m_windBending = bending;
}
