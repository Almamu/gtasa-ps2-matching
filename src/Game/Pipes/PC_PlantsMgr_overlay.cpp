#include "PC_PlantsMgr.h"
#include "PC_GrassRenderer.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../Core/SurfaceTable.h"
#include "../Renderer/color.h"
#include "../RwStuff/PS2AtomicPipelineBuilder.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../VU/CustomGrassPipe/PlantSurfPropMgr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// the original's file works out Camera.h's constants at startup (8509a0, #383)
#include "../Core/Camera.h"

// The numbers left bare in this file (#4452): LoadPlantsDat's `case`s are plants.dat's columns in order
// (NUM_PLANT_CONFIG_FIELDS of them, each case naming its field), the grass slots' subscripts are written out one by
// one, and the rest are buffer sizes, full white, the grass meshes' 8 packets per model and their alpha distances

// The grass models' clumps, which LoadGrassModelSetPS2 instances for the PS2's grass pipeline
static inline RpClump *ReadGrassClump(const char *pPath)
{
    RpClump *pClump = NULL;
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pPath);

    if (pStream && RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        pClump = RpClumpStreamRead(pStream);

    RwStreamClose(pStream, NULL);

    return pClump;
}

static inline CPlantSurfProp *AllocatePlantSurface(uint16 surface, uint32 &count,
                                                  CPlantSurfProp *properties, CPlantSurfProp **propertyBySurface)
{
    if (count >= PLANTSURFPROP_MAX_PROPS)
    {
        return NULL;
    }

    CPlantSurfProp *pSurfProp = &properties[count];
    count++;

    propertyBySurface[surface] = pSurfProp;

    return pSurfProp;
}

CPlantSurfProp *CPlantSurfPropMgr::AllocSurfProperties(uint16 nSurfaceType, bool8 restartAlloc)
{
    if (restartAlloc)
    {
        m_countSurfPropsAllocated = 0;
        return NULL;
    }

    return AllocatePlantSurface(nSurfaceType, m_countSurfPropsAllocated, m_SurfPropTab, m_SurfPropPtrTab);
}

// Each line of PLANTS.DAT describes one plant variant for a surface using 18 fields.
int32 CPlantSurfPropMgr::LoadPlantsDat(const char *pFilename)
{
    CFileMgr::SetDir("DATA");
    s_native fd = CFileMgr::OpenFile(pFilename, "r");
    CFileMgr::SetDir("");

    int32 lineNum = 0;
    char *pLine;
    while ((pLine = CFileLoader::LoadLine(fd)) != NULL)
    {
        lineNum++;

        if (!strcmp(pLine, ";the end"))
            break;

        if (pLine[0] == ';')
            continue;

        uint32 field = 0;
        char delimiters[] = " \t";
        char *pToken = strtok(pLine, delimiters);
        struct PlantLineState
        {
            CPlantSurfProp *pSurfProp;
            CPlantSurfPropPlantData *pPlantData;
        };
        PlantLineState state;
        state.pSurfProp = NULL;
        state.pPlantData = NULL;
        do
        {
            switch (field)
            {
            case 0:
            {
                uint16 nSurfaceType = g_surfaceInfos.GetSurfaceIdFromName(pToken);
                if (nSurfaceType == 0)
                {
                    char errorMsg[128];
                    sprintf(errorMsg, "Unknown surface name '%s' in 'Plants.dat' (line %d)! See Andrzej to fix this.", pToken, lineNum);
                    return false;
                }

                state.pSurfProp = GetSurfProperties(nSurfaceType);
                if (state.pSurfProp == NULL)
                    state.pSurfProp = AllocatePlantSurface(nSurfaceType, m_countSurfPropsAllocated,
                                                           m_SurfPropTab, m_SurfPropPtrTab);
                if (state.pSurfProp == NULL)
                    return false;
                break;
            }
            case 1:
            {
                uint16 nPlant = atoi(pToken);
                if (nPlant > 2)
                    nPlant = 0;
                state.pPlantData = &state.pSurfProp->m_PlantData[nPlant];
                break;
            }
            case 2:
                state.pSurfProp->m_nPlantSlotID = atoi(pToken);
                break;
            case 3:
                state.pPlantData->m_nModelID = atoi(pToken);
                break;
            case 4:
            {
                uint32 textureId = static_cast<uint16>(atoi(pToken));
                state.pPlantData->m_textureOffset.x = 0.0f;
                state.pPlantData->m_textureOffset.y = textureId * 0.25f;
                break;
            }
            case 5:
                state.pPlantData->m_rgbaColor.red = atoi(pToken);
                break;
            case 6:
                state.pPlantData->m_rgbaColor.green = atoi(pToken);
                break;
            case 7:
                state.pPlantData->m_rgbaColor.blue = atoi(pToken);
                break;
            case 8:
                state.pPlantData->m_nIntensity = atoi(pToken);
                break;
            case 9:
                state.pPlantData->m_nIntensityVar = atoi(pToken);
                break;
            case 10:
                state.pPlantData->m_rgbaColor.alpha = atoi(pToken);
                break;
            case 11:
                state.pPlantData->m_fScaleXY = atof(pToken);
                break;
            case 12:
                state.pPlantData->m_fScaleZ = atof(pToken);
                break;
            case 13:
                state.pPlantData->m_fScaleVarXY = atof(pToken);
                break;
            case 14:
                state.pPlantData->m_fScaleVarZ = atof(pToken);
                break;
            case 15:
                state.pPlantData->m_fWindBendScale = atof(pToken);
                break;
            case 16:
                state.pPlantData->m_fWindBendVar = atof(pToken);
                break;
            case 17:
                state.pPlantData->m_fDensity = atof(pToken);
                break;
            }

            pToken = strtok(NULL, delimiters);
            field++;
        } while (pToken);

        if (field < NUM_PLANT_CONFIG_FIELDS)
            return false;
    }

    CFileMgr::CloseFile(fd);
    return true;
}

extern RxPipeline *gGrassMaterialPipeline;
extern RxPipeline *gGrassAtomicPipeline;
extern "C" RxNodeDefinition *func_00395758();
extern "C" void func_003954D8(RxPipelineNode *, const PS2MaterialCluster *, RwUInt32);
extern "C" void func_00395768(RxPipelineNode *, RwUInt32, RwUInt32, RwUInt32);
extern "C" void func_00395AE0(RxPipelineNode *, RwUInt32);
extern "C" void func_00395B10(RxPipelineNode *, const RwUInt32 **, RwUInt32);
extern "C" void func_00395B90(RxPipelineNode *, RwUInt32, void *);
extern "C" RwBool func_00394E38(void *);
extern "C" RwBool func_0048BA10(void *, void **);
extern "C" RwBool func_0048BD10(void *);

extern const PS2MaterialCluster D_00601540;
extern const PS2MaterialCluster D_00601560;
extern const PS2MaterialCluster D_00601570;
extern PS2MaterialCluster D_00846B20;
extern PS2MaterialCluster D_00846B30;
extern PS2MaterialCluster D_00846B40;
extern PS2MaterialCluster D_00846B50;
extern PS2MaterialCluster D_00846B60;
extern PS2MaterialCluster D_00846B70;

extern const RwUInt32 vu_005D1F80[];
extern const RwUInt32 *D_00625AF0[];

static const RwUInt32 VIF_UNPACK_V4_32 = 12;
static inline void SetGrassVertexClusterFlags(PS2MaterialCluster &cluster)
{
    cluster.vifCommand &= ~0x2000;
    cluster.vifCommand |= 4;
    cluster.vifCommand |= 1;
    cluster.vifCommand |= 8;
}

RxPipeline *CreateGrassMaterialPipeline()  // 0x0089CB00, name invented
{
    RxNodeDefinition *pDefinition;
    RxPipelineNode *pNode;

    RxPipeline *pPipeline = RxPipelineCreate();
    if (pPipeline)
    {
        RxLockedPipe *pLocked = RxPipelineLock(pPipeline);
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&D_00846B20, &D_00601540, sizeof(PS2MaterialCluster));
        SetGrassVertexClusterFlags(D_00846B20);
        memcpy(&D_00846B30, &D_00601560, sizeof(PS2MaterialCluster));
        SetGrassVertexClusterFlags(D_00846B30);
        memcpy(&D_00846B50, &D_00601570, sizeof(PS2MaterialCluster));
        SetGrassVertexClusterFlags(D_00846B50);
        memcpy(&D_00846B40, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00846B40, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&D_00846B60, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00846B60, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&D_00846B70, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00846B70, VifUnpackCommand(VIF_UNPACK_V4_32));

        func_003954D8(pNode, &D_00846B20, 1);
        func_003954D8(pNode, &D_00846B30, 3);
        func_003954D8(pNode, &D_00846B50, 4);
        func_003954D8(pNode, &D_00846B40, 6);
        func_003954D8(pNode, &D_00846B60, 7);
        func_003954D8(pNode, &D_00846B70, 8);
        func_00395768(pNode, 6, 12, 4);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 72);
        for (int32 i = 0; i < 32; i++)
            D_00625AF0[i] = vu_005D1F80;
        func_00395B10(pNode, D_00625AF0, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(func_0048BA10));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(func_0048BD10));
    }
    return pPipeline;
}

RwBool GrassAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);  // 0x0048C470, name invented

DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateGrassAtomicPipeline, GrassAtomicSetup)

RwBool CreateGrassPipelines()
{
    gGrassMaterialPipeline = CreateGrassMaterialPipeline();
    if (gGrassMaterialPipeline == NULL)
        return FALSE;

    gGrassAtomicPipeline = CreateGrassAtomicPipeline(gGrassMaterialPipeline);
    return gGrassAtomicPipeline != NULL;
}

bool CGrassRenderer::Initialise()
{
    return CreateGrassPipelines() != FALSE;
}

bool8 CPlantSurfPropMgr::Initialise()
{
    AllocSurfProperties(0, true);

    for (int32 i = 0; i < PLANTSURFPROP_NUM_SURFACE_TYPES; i++)
        m_SurfPropPtrTab[i] = NULL;

    for (int32 i = 0; i < PLANTSURFPROP_MAX_PROPS; i++)
    {
        CPlantSurfProp *pSurfProp = &m_SurfPropTab[i];

        pSurfProp->m_nPlantSlotID = 0;

        for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
        {
            pSurfProp->m_PlantData[n].m_nModelID = 0xFFFF;

            pSurfProp->m_PlantData[n].m_textureOffset.x = 0.0f;
            pSurfProp->m_PlantData[n].m_textureOffset.y = 0.0f;
            pSurfProp->m_PlantData[n].m_rgbaColor = CRGBA(255, 255, 255, 255);

            pSurfProp->m_PlantData[n].m_nIntensity = 255;
            pSurfProp->m_PlantData[n].m_nIntensityVar = 0;

            pSurfProp->m_PlantData[n].m_fScaleXY = 1.0f;
            pSurfProp->m_PlantData[n].m_fScaleZ = 1.0f;

            pSurfProp->m_PlantData[n].m_fScaleVarXY = 0.0f;
            pSurfProp->m_PlantData[n].m_fScaleVarZ = 0.0f;
            pSurfProp->m_PlantData[n].m_fWindBendScale = 0.0f;
            pSurfProp->m_PlantData[n].m_fWindBendVar = 0.0f;
            pSurfProp->m_PlantData[n].m_fDensity = 0.0f;
        }
    }

    // PC loads the plants here, where Android's Initialise ends with the defaults
    return LoadPlantsDat("PLANTS.DAT") != false;
}

bool8 CPlantMgr::ReloadConfig()
{
    // PC stops if the surface properties don't load
    if (!CPlantSurfPropMgr::Initialise())
        return false;

    for (int32 i = 0; i < NUM_PLANT_SLOTS; i++)
        m_CloseLocTriListHead[i] = NULL;

    m_UnusedLocTriListHead = &m_LocTrisTab[0];

    for (int32 i = 0; i < MAX_NUM_PLANT_LOCTRIS; i++)
    {
        CPlantLocTri *pLocTri = &m_LocTrisTab[i];

        // Android zeroes each coordinate; PC copies a zero vector, which cl builds once on the stack
        pLocTri->m_V1 = CVector(0.0f, 0.0f, 0.0f);
        pLocTri->m_V2 = CVector(0.0f, 0.0f, 0.0f);
        pLocTri->m_V3 = CVector(0.0f, 0.0f, 0.0f);
        pLocTri->m_Center = CVector(0.0f, 0.0f, 0.0f);

        pLocTri->m_nSurfaceType = 0;
        for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
            pLocTri->m_nMaxNumPlants[n] = 0;

        // The links are set through the array with an if each, where Android has ternaries through pLocTri: the
        // original stores the next link at [i * 54h + m_LocTrisTab + 4Ch] where pLocTri's fields above go through its
        // register, and the i == 0 arm stores straight to m_LocTrisTab[0].m_pPrevTri, which only a store of its own
        // in that arm, written through the array, gives (cl folds the index there)
        if (i == 0)
            m_LocTrisTab[i].m_pPrevTri = NULL;
        else
            m_LocTrisTab[i].m_pPrevTri = &m_LocTrisTab[i - 1];

        if (i == MAX_NUM_PLANT_LOCTRIS - 1)
            m_LocTrisTab[i].m_pNextTri = NULL;
        else
            m_LocTrisTab[i].m_pNextTri = &m_LocTrisTab[i + 1];
    }

    m_CloseColEntListHead = NULL;
    m_UnusedColEntListHead = &m_ColEntCacheTab[0];

    for (int32 i = 0; i < MAX_NUM_PLANT_COLENTRIES; i++)
    {
        CPlantColEntEntry *pEntry = &m_ColEntCacheTab[i];

        pEntry->m_pEntity = NULL;
        pEntry->m_LocTriArray = NULL;
        pEntry->m_nNumTris = 0;

        // the links through the array with an if each, as above: the i == 0 arm stores straight to m_ColEntCacheTab[0]
        if (i == 0)
            m_ColEntCacheTab[i].m_pPrevEntry = NULL;
        else
            m_ColEntCacheTab[i].m_pPrevEntry = &m_ColEntCacheTab[i - 1];

        if (i == MAX_NUM_PLANT_COLENTRIES - 1)
            m_ColEntCacheTab[i].m_pNextEntry = NULL;
        else
            m_ColEntCacheTab[i].m_pNextEntry = &m_ColEntCacheTab[i + 1];
    }

    return true;
}

struct PS2GrassPosition
{
    int16 x;
    int16 y;
    int16 z;
    int16 w;
};

struct PS2GrassTexCoord
{
    int16 u;
    int16 v;
};

struct PS2GrassMesh
{
    PS2GrassPosition positions01[2];
    PS2GrassTexCoord texCoords01[2];
    PS2GrassPosition positions23[2];
    PS2GrassTexCoord texCoords23[2];
};

static inline void PackGrassPosition(PS2GrassPosition &out, const RwV3d &in)
{
    const CVector position(in);
    const float fixedScale = 4096.0f;
    out.x = position.x * fixedScale;
    out.y = position.y * fixedScale;
    out.z = position.z * fixedScale;
    out.w = 0;
}

static inline void PackGrassTexCoord(PS2GrassTexCoord &out, const RwTexCoords &in,
    const RwV2d &scale, const RwV2d &offset)
{
    const float fixedScale = 4096.0f;
    const float u = offset.x + scale.x * in.u;
    const float v = offset.y + scale.y * in.v;
    out.u = u * fixedScale;
    out.v = v * fixedScale;
}

PS2GrassMesh *InstanceGrassMesh(PS2GrassMesh *pMesh, RpAtomic *pAtomic, const RwV2d *pTexScale,
    const RwV2d *pTexOffset)  // 0x0089BB30, name invented
{
    RpGeometry *geometry = RpAtomicGetGeometry(pAtomic);
    const RwTexCoords *texCoords = RpGeometryGetVertexTexCoords(geometry, rwTEXTURECOORDINATEINDEX0);
    const RwV3d *positions = RpGeometryGetMorphTarget(geometry, 0)->verts;
    const RpMeshHeader *header = geometry->mesh;
    const RpMesh *mesh = reinterpret_cast<const RpMesh *>(
        reinterpret_cast<const RwUInt8 *>(header) + header->firstMeshOffset + sizeof(RpMeshHeader));

    const int32 numGrassModelVertices = 32;
    const int32 numVerticesPerPacket = 4;
    for (int32 i = 0; i < numGrassModelVertices; i += numVerticesPerPacket, ++pMesh)
    {
        const RwImVertexIndex *indices = mesh->indices + i;
        const int32 index0 = indices[0];
        const int32 index1 = indices[1];
        const int32 index2 = indices[2];
        const int32 index3 = indices[3];

        PackGrassPosition(pMesh->positions01[0], positions[index0]);
        PackGrassPosition(pMesh->positions01[1], positions[index1]);
        PackGrassTexCoord(pMesh->texCoords01[0], texCoords[index0], *pTexScale, *pTexOffset);
        PackGrassTexCoord(pMesh->texCoords01[1], texCoords[index1], *pTexScale, *pTexOffset);

        PackGrassPosition(pMesh->positions23[0], positions[index2]);
        PackGrassPosition(pMesh->positions23[1], positions[index3]);
        PackGrassTexCoord(pMesh->texCoords23[0], texCoords[index2], *pTexScale, *pTexOffset);
        PackGrassTexCoord(pMesh->texCoords23[1], texCoords[index3], *pTexScale, *pTexOffset);
    }
    return pMesh;
}

bool8 LoadGrassModelSetPS2(PS2GrassMesh *pModels, const char **ppNames)  // 0x0089BF30, name invented
{
    RpClump *clumps[NUM_PLANT_MODELS_PER_SET] = {NULL};
    RpAtomic *atomics[NUM_PLANT_MODELS_PER_SET] = {NULL};

    char path[128];
    for (int32 i = 0; i < NUM_PLANT_MODELS_PER_SET; ++i)
    {
        sprintf(path, "models\\grass\\%s", ppNames[i]);
        clumps[i] = ReadGrassClump(path);
        atomics[i] = GetFirstAtomic(clumps[i]);
    }

    RwV2d texScale;
    RwV2d texOffset;
    texOffset.x = 0.0f;
    texOffset.y = 0.0f;
    texScale.x = 1.0f;
    texScale.y = 0.25f;
    for (int32 i = 0; i < NUM_PLANT_MODELS_PER_SET; ++i)
        pModels = InstanceGrassMesh(pModels, atomics[i], &texScale, &texOffset);

    for (int32 i = 0; i < NUM_PLANT_MODELS_PER_SET; ++i)
    {
        RpClumpDestroy(clumps[i]);
        clumps[i] = NULL;
        atomics[i] = NULL;
    }
    return true;
}

// Inferred names (#245): the grass texture rasters (0x00845EF0), the two model sets' instanced meshes (0x00845F00,
// 0x00846500) and the slot table pointing at them (0x00846B00), all in the main executable's .bss
extern RwRaster *gGrassSlotRasters[NUM_PLANT_SLOTS];
extern PS2GrassMesh gGrassModelsTab0[NUM_PLANT_MODELS_PER_SET * 8];
extern PS2GrassMesh gGrassModelsTab1[NUM_PLANT_MODELS_PER_SET * 8];
extern PS2GrassMesh *gGrassModelSlotTab[NUM_PLANT_SLOTS];
void SetPlantAlphaDistances(float closeDist, float farDist);

// The PS2's: the grass textures come from the particle txd, and each model set is instanced into a mesh of its own
bool8 CPlantMgr::Initialise()
{
    if (!ReloadConfig())
        return false;

    int32 txdSlot = CTxdStore::FindTxdSlot("particle");
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(txdSlot);
    gGrassSlotRasters[0] = RwTextureGetRaster(RwTextureRead("txgrassbig0", NULL));
    gGrassSlotRasters[1] = RwTextureGetRaster(RwTextureRead("txgrassbig1", NULL));
    CTxdStore::PopCurrentTxd();

    gGrassModelSlotTab[0] = gGrassModelsTab0;
    gGrassModelSlotTab[1] = gGrassModelsTab1;
    gGrassModelSlotTab[2] = gGrassModelsTab0;
    gGrassModelSlotTab[3] = gGrassModelsTab1;

    const char *names[NUM_PLANT_MODELS_PER_SET];
    names[0] = "grass0_1.dff";
    names[1] = "grass0_2.dff";
    names[2] = "grass0_3.dff";
    names[3] = "grass0_4.dff";
    if (!LoadGrassModelSetPS2(gGrassModelSlotTab[0], names))
        return false;

    names[0] = "grass1_1.dff";
    names[1] = "grass1_2.dff";
    names[2] = "grass1_3.dff";
    names[3] = "grass1_4.dff";
    if (!LoadGrassModelSetPS2(gGrassModelSlotTab[1], names))
        return false;

    names[0] = "grass2_1.dff";
    names[1] = "grass2_2.dff";
    names[2] = "grass2_3.dff";
    names[3] = "grass2_4.dff";
    if (!LoadGrassModelSetPS2(gGrassModelSlotTab[2], names))
        return false;

    names[0] = "grass3_1.dff";
    names[1] = "grass3_2.dff";
    names[2] = "grass3_3.dff";
    names[3] = "grass3_4.dff";
    if (!LoadGrassModelSetPS2(gGrassModelSlotTab[3], names))
        return false;

    // original bug: the last two get slots 3 and 4, one past the table's end (0x0089C320 reads the word after it,
    // CGrassRenderer::m_vecCameraPos.x)
    CGrassRenderer::SetPlantModelsTab(0, (RpAtomic **)gGrassModelSlotTab[0]);
    CGrassRenderer::SetPlantModelsTab(1, (RpAtomic **)gGrassModelSlotTab[1]);
    CGrassRenderer::SetPlantModelsTab(2, (RpAtomic **)gGrassModelSlotTab[3]);
    CGrassRenderer::SetPlantModelsTab(3, (RpAtomic **)gGrassModelSlotTab[4]);
    SetPlantAlphaDistances(5.0f, 78.0f);

    return true;
}
