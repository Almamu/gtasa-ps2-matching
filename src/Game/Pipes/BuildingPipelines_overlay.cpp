#include "MBR/CustomBuildingPipeline.h"
#include "MBR/CustomBuildingDNPipeline.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include "../RwStuff/PS2DefaultMaterialPipeline.h"
#include <string.h>

static const RwUInt32 BUILDING_PDS_PIPELINE_ID = 0x53F20080;
static const RwUInt32 BUILDING_DAY_NIGHT_PDS_PIPELINE_ID = 0x53F20082;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

// the material pipelines' definitions (INIT.PM's .rodata, 0x8A2F70-0x8A3370; their names invented): each one's
// callbacks are the mesh instance test, RenderWare's resource entry allocator (0x392658), and the instance, bridge
// and post-mesh callbacks, the building pipelines' (MBR/); the VU programs' tables and counts are in main's small data
struct RxPS2AllPipeData;
typedef void (*PS2MaterialPipelineCallBack)();
extern "C" RwBool func_00392658();
RwBool BuildingMeshInstanceTest(RxPS2AllPipeData *pData);
RwBool BuildingInstanceCallBack(RxPS2AllPipeData *pData, void **clusterData, RwUInt32);
RwBool BuildingBridgeCallBack(RxPS2AllPipeData *pData);
RwBool BuildingPostMesh(RxPS2AllPipeData *);
RwBool BuildingDayNightMeshInstanceTest(RxPS2AllPipeData *pData);
RwBool BuildingDayNightInstanceCallBack(RxPS2AllPipeData *pData, void **clusterData, RwUInt32);
RwBool BuildingDayNightBridgeCallBack(RxPS2AllPipeData *pData);
RwBool BuildingDayNightPostMesh(RxPS2AllPipeData *);
RwBool BuildingEnvMapInstanceTest(RxPS2AllPipeData *pData);
RwBool BuildingEnvMapInstance(RxPS2AllPipeData *pData);
RwBool BuildingEnvMapBridgeCallBack(RxPS2AllPipeData *pData);
RwBool BuildingEnvMapPostMesh(RxPS2AllPipeData *);
RwBool BuildingDNEnvMapInstanceTest(RxPS2AllPipeData *pData);
RwBool BuildingDNEnvMapInstance(RxPS2AllPipeData *pData);
RwBool BuildingDNEnvMapBridgeCallBack(RxPS2AllPipeData *pData);
RwBool BuildingDNEnvMapPostMesh(RxPS2AllPipeData *);
RwBool BuildingUVAInstanceTest(RxPS2AllPipeData *pData);
RwBool BuildingUVAInstance(RxPS2AllPipeData *pData);
RwBool BuildingUVABridgeCallBack(RxPS2AllPipeData *pData);
RwBool BuildingUVAPostMesh(RxPS2AllPipeData *);
RwBool BuildingDNUVAInstanceTest(RxPS2AllPipeData *pData);
RwBool BuildingDNUVAInstance(RxPS2AllPipeData *pData);
RwBool BuildingDNUVABridgeCallBack(RxPS2AllPipeData *pData);
RwBool BuildingDNUVAPostMesh(RxPS2AllPipeData *);
extern RwUInt32 D_0066A5F8[];
extern RwUInt32 D_0066A600[];
extern RwUInt32 D_0066A608[];
extern RwUInt32 D_0066A610[];
extern RwUInt32 D_0066A618[];
extern RwUInt32 D_0066A620[];

RwBool BuildingAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
PS2MaterialCluster D_008566B0;
PS2MaterialCluster D_008566C0;
PS2MaterialCluster D_008566D0;
extern const RwUInt32 vu_005D5AA0[];
extern const RwUInt32 vu_005D8120[];

// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: the function below sets the programs it draws with
const RwUInt32 *D_00626130[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};
PS2MaterialCluster D_00857C80;
PS2MaterialCluster D_00857C90;
PS2MaterialCluster D_00857CA0;
extern const RwUInt32 vu_005D8150[];
const RwUInt32 *D_00626390[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

static const RwUInt32 BUILDING_MATERIAL_PIPELINE_ID = 0x53F20081;
static const RwUInt32 BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID = 0x53F20083;
static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;

static const PS2DefaultMaterialPipelineDefinition buildingMaterialDefinition = {  // 0x8A2F70: name invented
    rwID_PDSPLUGIN, BUILDING_MATERIAL_PIPELINE_ID,
    {{&D_008566B0, 6}, {&D_008566C0, 7}, {&D_008566D0, 8}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x51, 0x1B, 0xF3},
    D_0066A5F8,
    {(PS2MaterialPipelineCallBack)BuildingMeshInstanceTest,
     (PS2MaterialPipelineCallBack)func_00392658,
     (PS2MaterialPipelineCallBack)BuildingInstanceCallBack,
     (PS2MaterialPipelineCallBack)BuildingBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingPostMesh}
};

static const PS2DefaultMaterialPipelineDefinition buildingDayNightMaterialDefinition = {  // 0x8A3020: name invented
    rwID_PDSPLUGIN, BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID,
    {{&D_00857C80, 6}, {&D_00857C90, 7}, {&D_00857CA0, 8}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x51, 0x1B, 0xF3},
    D_0066A600,
    {(PS2MaterialPipelineCallBack)BuildingDayNightMeshInstanceTest,
     (PS2MaterialPipelineCallBack)func_00392658,
     (PS2MaterialPipelineCallBack)BuildingDayNightInstanceCallBack,
     (PS2MaterialPipelineCallBack)BuildingDayNightBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingDayNightPostMesh}
};

static inline RxPipeline *CreateBuildingMaterialPipeline(PS2MaterialCluster &position, PS2MaterialCluster &texCoords,
    PS2MaterialCluster &colour, RwUInt32 colourFormat, const PS2DefaultMaterialPipelineDefinition *definition,
    RwUInt32 pipelineId)
{
    memcpy(&position, &D_00601590, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(position, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&texCoords, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(texCoords, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&colour, &D_006015B0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(colour, VifUnpackCommand(colourFormat, VIF_UNPACK_UNSIGNED));

    PS2PipelineRegistration registration;
    registration.pDefinition = definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = pipelineId;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(pipelineId);
}


extern "C" RxPipeline *func_0089E550()
{
    D_00626130[0] = vu_005D5AA0;
    return CreateBuildingMaterialPipeline(D_008566B0, D_008566C0, D_008566D0,
        VIF_UNPACK_V4_8, &buildingMaterialDefinition, BUILDING_MATERIAL_PIPELINE_ID);
}

extern "C" RxPipeline *func_0089E7A0()
{
    D_00626390[0] = vu_005D8150;
    return CreateBuildingMaterialPipeline(D_00857C80, D_00857C90, D_00857CA0,
        VIF_UNPACK_V4_16, &buildingDayNightMaterialDefinition, BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID);
}

RwBool BuildingDayNightAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

template <RwUInt32 PipelineId, PS2AtomicSetupCallback Setup>
static inline RxPipeline *CreateBuildingAtomicPipeline(RxPipeline *pMaterialPipeline)
{
    if (pMaterialPipeline == NULL)
        return NULL;

    static PS2AtomicPipelineDefinition definition = {
        rwID_PDSPLUGIN, PipelineId, Setup, NULL, pMaterialPipeline
    };
    PS2PipelineRegistration registration;
    registration.pDefinition = &definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = PipelineId;
    registration.definitionType = PS2_ATOMIC_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(PipelineId);
}

RwBool CCustomBuildingPipeline::CreatePipe()
{
    MatPipeline = func_0089E550();
    if (MatPipeline == NULL)
        return FALSE;

    ObjPipeline = CreateBuildingAtomicPipeline<BUILDING_PDS_PIPELINE_ID, BuildingAtomicPipelineSetup>(MatPipeline);
    if (ObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    MatPipeline = func_0089E7A0();
    if (MatPipeline == NULL)
        return FALSE;

    ObjPipeline = CreateBuildingAtomicPipeline<BUILDING_DAY_NIGHT_PDS_PIPELINE_ID, BuildingDayNightAtomicPipelineSetup>(MatPipeline);
    if (ObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

static inline RxPipeline *CreateBuildingEnvMapMaterialPipeline(PS2MaterialCluster &position, PS2MaterialCluster &texCoords,
    PS2MaterialCluster &colour, PS2MaterialCluster &envMapColour, RwUInt32 colourFormat,
    const PS2DefaultMaterialPipelineDefinition *definition, RwUInt32 pipelineId)
{
    memcpy(&position, &D_00601590, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(position, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&texCoords, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(texCoords, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&colour, &D_006015B0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(colour, VifUnpackCommand(colourFormat, VIF_UNPACK_UNSIGNED));

    memcpy(&envMapColour, &D_006015C0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(envMapColour, VifUnpackCommand(VIF_UNPACK_V4_8));

    PS2PipelineRegistration registration;
    registration.pDefinition = definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = pipelineId;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(pipelineId);
}

PS2MaterialCluster D_0086BE40;
PS2MaterialCluster D_0086BE50;
PS2MaterialCluster D_0086BE60;
PS2MaterialCluster D_0086BE70;

static const PS2DefaultMaterialPipelineDefinition buildingEnvMapMaterialDefinition = {  // 0x8A30D0: name invented
    rwID_PDSPLUGIN, 0x53F2008D,
    {{&D_0086BE40, 6}, {&D_0086BE50, 7}, {&D_0086BE60, 8}, {&D_0086BE70, 9}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 4, 0x38, 0x12, 0xE0},
    D_0066A608,
    {(PS2MaterialPipelineCallBack)BuildingEnvMapInstanceTest,
     (PS2MaterialPipelineCallBack)func_00392658,
     (PS2MaterialPipelineCallBack)BuildingEnvMapInstance,
     (PS2MaterialPipelineCallBack)BuildingEnvMapBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingEnvMapPostMesh}
};
extern const RwUInt32 vu_005E0710[];
extern const RwUInt32 *gBuildingDNEnvMapVUPrograms[];  // (BuildingEnvMapPipelinePS2.cpp)

extern "C" RxPipeline *func_0089E9F0()
{
    // TODO(#672) Recover the original VU program table initializer.
    gBuildingDNEnvMapVUPrograms[4] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[5] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[1] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[6] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[7] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[2] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[3] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[12] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[13] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[8] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[9] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[14] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[15] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[10] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[11] = vu_005E0710;
    gBuildingDNEnvMapVUPrograms[0] = vu_005E0710;

    return CreateBuildingEnvMapMaterialPipeline(D_0086BE40, D_0086BE50, D_0086BE60, D_0086BE70,
        VIF_UNPACK_V4_8, &buildingEnvMapMaterialDefinition, 0x53F2008D);
}

RwBool BuildingEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066C91C;
extern RxPipeline *D_0066C920;

extern "C" RwBool func_0089EC50()
{
    D_0066C91C = func_0089E9F0();
    if (D_0066C91C == NULL)
        return FALSE;

    D_0066C920 = CreateBuildingAtomicPipeline<0x53F2008C, BuildingEnvMapAtomicPipelineSetup>(D_0066C91C);
    if (D_0066C920 == NULL)
        return FALSE;

    return TRUE;
}

PS2MaterialCluster D_0086BDC0;
PS2MaterialCluster D_0086BDD0;
PS2MaterialCluster D_0086BDE0;
PS2MaterialCluster D_0086BDF0;

static const PS2DefaultMaterialPipelineDefinition buildingDNEnvMapMaterialDefinition = {  // 0x8A3180: name invented
    rwID_PDSPLUGIN, 0x53F2008F,
    {{&D_0086BDC0, 6}, {&D_0086BDD0, 7}, {&D_0086BDE0, 8}, {&D_0086BDF0, 9}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 4, 0x38, 0x12, 0xE0},
    D_0066A610,
    {(PS2MaterialPipelineCallBack)BuildingDNEnvMapInstanceTest,
     (PS2MaterialPipelineCallBack)func_00392658,
     (PS2MaterialPipelineCallBack)BuildingDNEnvMapInstance,
     (PS2MaterialPipelineCallBack)BuildingDNEnvMapBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingDNEnvMapPostMesh}
};
extern const RwUInt32 vu_005E1FD0[];
extern const RwUInt32 *D_00629340[];

extern "C" RxPipeline *func_0089ED10()
{
    // TODO(#672) Recover the original VU program table initializer.
    D_00629340[4] = vu_005E1FD0;
    D_00629340[5] = vu_005E1FD0;
    D_00629340[0] = vu_005E1FD0;
    D_00629340[1] = vu_005E1FD0;
    D_00629340[6] = vu_005E1FD0;
    D_00629340[7] = vu_005E1FD0;
    D_00629340[2] = vu_005E1FD0;
    D_00629340[3] = vu_005E1FD0;
    D_00629340[12] = vu_005E1FD0;
    D_00629340[13] = vu_005E1FD0;
    D_00629340[8] = vu_005E1FD0;
    D_00629340[9] = vu_005E1FD0;
    D_00629340[14] = vu_005E1FD0;
    D_00629340[15] = vu_005E1FD0;
    D_00629340[10] = vu_005E1FD0;
    D_00629340[11] = vu_005E1FD0;

    return CreateBuildingEnvMapMaterialPipeline(D_0086BDC0, D_0086BDD0, D_0086BDE0, D_0086BDF0,
        VIF_UNPACK_V4_16, &buildingDNEnvMapMaterialDefinition, 0x53F2008F);
}

RwBool BuildingDayNightEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066C900;
extern RxPipeline *D_0066C904;

extern "C" RwBool func_0089EF70()
{
    D_0066C900 = func_0089ED10();
    if (D_0066C900 == NULL)
        return FALSE;

    D_0066C904 = CreateBuildingAtomicPipeline<0x53F2008E, BuildingDayNightEnvMapAtomicPipelineSetup>(D_0066C900);
    if (D_0066C904 == NULL)
        return FALSE;

    return TRUE;
}

PS2MaterialCluster D_0088D0A0;
PS2MaterialCluster D_0088D0B0;
PS2MaterialCluster D_0088D0C0;
static const PS2DefaultMaterialPipelineDefinition buildingUVAMaterialDefinition = {  // 0x8A3230: name invented
    rwID_PDSPLUGIN, 0x53F20091,
    {{&D_0088D0A0, 6}, {&D_0088D0B0, 7}, {&D_0088D0C0, 8}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x50, 0x1A, 0xF0},
    D_0066A618,
    {(PS2MaterialPipelineCallBack)BuildingUVAInstanceTest,
     (PS2MaterialPipelineCallBack)func_00392658,
     (PS2MaterialPipelineCallBack)BuildingUVAInstance,
     (PS2MaterialPipelineCallBack)BuildingUVABridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingUVAPostMesh}
};
extern const RwUInt32 vu_005E62D0[];
const RwUInt32 *D_0064A350[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

extern "C" RxPipeline *func_0089F030()
{
    D_0064A350[0] = vu_005E62D0;
    return CreateBuildingMaterialPipeline(D_0088D0A0, D_0088D0B0, D_0088D0C0,
        VIF_UNPACK_V4_8, &buildingUVAMaterialDefinition, 0x53F20091);
}

RwBool BuildingUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066CB48;
extern RxPipeline *D_0066CB4C;

extern "C" RwBool func_0089F1C0()
{
    D_0066CB48 = func_0089F030();
    if (D_0066CB48 == NULL)
        return FALSE;

    D_0066CB4C = CreateBuildingAtomicPipeline<0x53F20090, BuildingUVAtomicPipelineSetup>(D_0066CB48);
    if (D_0066CB4C == NULL)
        return FALSE;

    return TRUE;
}

PS2MaterialCluster D_0088D070;
PS2MaterialCluster D_0088D080;
PS2MaterialCluster D_0088D090;
static const PS2DefaultMaterialPipelineDefinition buildingDNUVAMaterialDefinition = {  // 0x8A32E0: name invented
    rwID_PDSPLUGIN, 0x53F20093,
    {{&D_0088D070, 6}, {&D_0088D080, 7}, {&D_0088D090, 8}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x50, 0x1A, 0xF0},
    D_0066A620,
    {(PS2MaterialPipelineCallBack)BuildingDNUVAInstanceTest,
     (PS2MaterialPipelineCallBack)func_00392658,
     (PS2MaterialPipelineCallBack)BuildingDNUVAInstance,
     (PS2MaterialPipelineCallBack)BuildingDNUVABridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingDNUVAPostMesh}
};
extern const RwUInt32 vu_005E89D0[];
const RwUInt32 *D_0064A2B0[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

extern "C" RxPipeline *func_0089F280()
{
    D_0064A2B0[0] = vu_005E89D0;
    return CreateBuildingMaterialPipeline(D_0088D070, D_0088D080, D_0088D090,
        VIF_UNPACK_V4_16, &buildingDNUVAMaterialDefinition, 0x53F20093);
}

RwBool BuildingDayNightUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066CB40;
extern RxPipeline *D_0066CB44;

extern "C" RwBool func_0089F410()
{
    D_0066CB40 = func_0089F280();
    if (D_0066CB40 == NULL)
        return FALSE;

    D_0066CB44 = CreateBuildingAtomicPipeline<0x53F20092, BuildingDayNightUVAtomicPipelineSetup>(D_0066CB40);
    if (D_0066CB44 == NULL)
        return FALSE;

    return TRUE;
}


bool RegisterBuildingPipelines()
{
    if (!CCustomBuildingPipeline::CreatePipe())
        return false;

    if (!CCustomBuildingDNPipeline::CreatePipe())
        return false;

    if (!func_0089EC50())
        return false;

    if (!func_0089EF70())
        return false;

    if (!func_0089F1C0())
        return false;

    if (!func_0089F410())
        return false;

    return true;
}

// each material pipeline's VU program table and its number of slots, as the definitions above take them (main's
// small data)
RwUInt32 D_0066A5F8[2] = { (RwUInt32)D_00626130, 32 };
RwUInt32 D_0066A600[2] = { (RwUInt32)D_00626390, 32 };
RwUInt32 D_0066A608[2] = { (RwUInt32)gBuildingDNEnvMapVUPrograms, 32 };
RwUInt32 D_0066A610[2] = { (RwUInt32)D_00629340, 32 };
RwUInt32 D_0066A618[2] = { (RwUInt32)D_0064A350, 32 };
RwUInt32 D_0066A620[2] = { (RwUInt32)D_0064A2B0, 32 };
