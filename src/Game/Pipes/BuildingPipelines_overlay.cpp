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
extern "C" RwBool RpMeshPS2AllResEntryAllocCallBack();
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
extern RwUInt32 gBuildingVU1CodeArray[];
extern RwUInt32 gBuildingDNVU1CodeArray[];
extern RwUInt32 gBuildingEnvMapVU1CodeArray[];
extern RwUInt32 gBuildingDNEnvMapVU1CodeArray[];
extern RwUInt32 gBuildingUVAVU1CodeArray[];
extern RwUInt32 gBuildingDNUVAVU1CodeArray[];

RwBool BuildingAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
PS2MaterialCluster gBuildingPositionCluster;
PS2MaterialCluster gBuildingTexCoordCluster;
PS2MaterialCluster gBuildingColourCluster;
extern const RwUInt32 vu_005D5AA0[];
extern const RwUInt32 vu_005D8120[];

// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: the function below sets the programs it draws with
const RwUInt32 *gBuildingVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};
PS2MaterialCluster gBuildingDNPositionCluster;
PS2MaterialCluster gBuildingDNTexCoordCluster;
PS2MaterialCluster gBuildingDNColourCluster;
extern const RwUInt32 vu_005D8150[];
const RwUInt32 *gBuildingDNVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

static const RwUInt32 BUILDING_MATERIAL_PIPELINE_ID = 0x53F20081;
static const RwUInt32 BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID = 0x53F20083;
static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;

static const PS2DefaultMaterialPipelineDefinition buildingMaterialDefinition = {  // 0x8A2F70: name invented
    rwID_PDSPLUGIN, BUILDING_MATERIAL_PIPELINE_ID,
    {{&gBuildingPositionCluster, 6}, {&gBuildingTexCoordCluster, 7}, {&gBuildingColourCluster, 8}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x51, 0x1B, 0xF3},
    gBuildingVU1CodeArray,
    {(PS2MaterialPipelineCallBack)BuildingMeshInstanceTest,
     (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
     (PS2MaterialPipelineCallBack)BuildingInstanceCallBack,
     (PS2MaterialPipelineCallBack)BuildingBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingPostMesh}
};

static const PS2DefaultMaterialPipelineDefinition buildingDayNightMaterialDefinition = {  // 0x8A3020: name invented
    rwID_PDSPLUGIN, BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID,
    {{&gBuildingDNPositionCluster, 6}, {&gBuildingDNTexCoordCluster, 7}, {&gBuildingDNColourCluster, 8}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x51, 0x1B, 0xF3},
    gBuildingDNVU1CodeArray,
    {(PS2MaterialPipelineCallBack)BuildingDayNightMeshInstanceTest,
     (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
     (PS2MaterialPipelineCallBack)BuildingDayNightInstanceCallBack,
     (PS2MaterialPipelineCallBack)BuildingDayNightBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingDayNightPostMesh}
};

static inline RxPipeline *RegisterBuildingMaterialPipeline(PS2MaterialCluster &position, PS2MaterialCluster &texCoords,
    PS2MaterialCluster &colour, RwUInt32 colourFormat, const PS2DefaultMaterialPipelineDefinition *definition,
    RwUInt32 pipelineId)
{
    memcpy(&position, &RxClPS2user1, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(position, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&texCoords, &RxClPS2user2, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(texCoords, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&colour, &RxClPS2user3, sizeof(PS2MaterialCluster));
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


extern "C" RxPipeline *CreateBuildingMaterialPipeline()
{
    gBuildingVUPrograms[0] = vu_005D5AA0;
    return RegisterBuildingMaterialPipeline(gBuildingPositionCluster, gBuildingTexCoordCluster, gBuildingColourCluster,
        VIF_UNPACK_V4_8, &buildingMaterialDefinition, BUILDING_MATERIAL_PIPELINE_ID);
}

extern "C" RxPipeline *CreateBuildingDNMaterialPipeline()
{
    gBuildingDNVUPrograms[0] = vu_005D8150;
    return RegisterBuildingMaterialPipeline(gBuildingDNPositionCluster, gBuildingDNTexCoordCluster,
        gBuildingDNColourCluster, VIF_UNPACK_V4_16, &buildingDayNightMaterialDefinition,
        BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID);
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
    MatPipeline = CreateBuildingMaterialPipeline();
    if (MatPipeline == NULL)
        return FALSE;

    ObjPipeline = CreateBuildingAtomicPipeline<BUILDING_PDS_PIPELINE_ID, BuildingAtomicPipelineSetup>(MatPipeline);
    if (ObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    MatPipeline = CreateBuildingDNMaterialPipeline();
    if (MatPipeline == NULL)
        return FALSE;

    ObjPipeline = CreateBuildingAtomicPipeline<BUILDING_DAY_NIGHT_PDS_PIPELINE_ID, BuildingDayNightAtomicPipelineSetup>(MatPipeline);
    if (ObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

static inline RxPipeline *RegisterBuildingEnvMapMaterialPipeline(PS2MaterialCluster &position,
    PS2MaterialCluster &texCoords, PS2MaterialCluster &colour, PS2MaterialCluster &envMapColour, RwUInt32 colourFormat,
    const PS2DefaultMaterialPipelineDefinition *definition, RwUInt32 pipelineId)
{
    memcpy(&position, &RxClPS2user1, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(position, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&texCoords, &RxClPS2user2, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(texCoords, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&colour, &RxClPS2user3, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(colour, VifUnpackCommand(colourFormat, VIF_UNPACK_UNSIGNED));

    memcpy(&envMapColour, &RxClPS2user4, sizeof(PS2MaterialCluster));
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

PS2MaterialCluster gBuildingEnvMapPositionCluster;
PS2MaterialCluster gBuildingEnvMapTexCoordCluster;
PS2MaterialCluster gBuildingEnvMapColourCluster;
PS2MaterialCluster gBuildingEnvMapNormalCluster;

static const PS2DefaultMaterialPipelineDefinition buildingEnvMapMaterialDefinition = {  // 0x8A30D0: name invented
    rwID_PDSPLUGIN, 0x53F2008D,
    {{&gBuildingEnvMapPositionCluster, 6}, {&gBuildingEnvMapTexCoordCluster, 7}, {&gBuildingEnvMapColourCluster, 8},
     {&gBuildingEnvMapNormalCluster, 9}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 4, 0x38, 0x12, 0xE0},
    gBuildingEnvMapVU1CodeArray,
    {(PS2MaterialPipelineCallBack)BuildingEnvMapInstanceTest,
     (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
     (PS2MaterialPipelineCallBack)BuildingEnvMapInstance,
     (PS2MaterialPipelineCallBack)BuildingEnvMapBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingEnvMapPostMesh}
};
extern const RwUInt32 vu_005E0710[];
extern const RwUInt32 *gBuildingEnvMapVUPrograms[];  // (BuildingEnvMapPipelinePS2.cpp)

extern "C" RxPipeline *CreateBuildingEnvMapMaterialPipeline()
{
    // TODO(#672) Recover the original VU program table initializer.
    gBuildingEnvMapVUPrograms[4] = vu_005E0710;
    gBuildingEnvMapVUPrograms[5] = vu_005E0710;
    gBuildingEnvMapVUPrograms[1] = vu_005E0710;
    gBuildingEnvMapVUPrograms[6] = vu_005E0710;
    gBuildingEnvMapVUPrograms[7] = vu_005E0710;
    gBuildingEnvMapVUPrograms[2] = vu_005E0710;
    gBuildingEnvMapVUPrograms[3] = vu_005E0710;
    gBuildingEnvMapVUPrograms[12] = vu_005E0710;
    gBuildingEnvMapVUPrograms[13] = vu_005E0710;
    gBuildingEnvMapVUPrograms[8] = vu_005E0710;
    gBuildingEnvMapVUPrograms[9] = vu_005E0710;
    gBuildingEnvMapVUPrograms[14] = vu_005E0710;
    gBuildingEnvMapVUPrograms[15] = vu_005E0710;
    gBuildingEnvMapVUPrograms[10] = vu_005E0710;
    gBuildingEnvMapVUPrograms[11] = vu_005E0710;
    gBuildingEnvMapVUPrograms[0] = vu_005E0710;

    return RegisterBuildingEnvMapMaterialPipeline(gBuildingEnvMapPositionCluster, gBuildingEnvMapTexCoordCluster,
        gBuildingEnvMapColourCluster, gBuildingEnvMapNormalCluster, VIF_UNPACK_V4_8, &buildingEnvMapMaterialDefinition,
        0x53F2008D);
}

RwBool BuildingEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *gBuildingEnvMapMatPipeline;
extern RxPipeline *gBuildingEnvMapObjPipeline;

extern "C" RwBool CreateBuildingEnvMapPipeline()
{
    gBuildingEnvMapMatPipeline = CreateBuildingEnvMapMaterialPipeline();
    if (gBuildingEnvMapMatPipeline == NULL)
        return FALSE;

    gBuildingEnvMapObjPipeline =
        CreateBuildingAtomicPipeline<0x53F2008C, BuildingEnvMapAtomicPipelineSetup>(gBuildingEnvMapMatPipeline);
    if (gBuildingEnvMapObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

PS2MaterialCluster gBuildingDNEnvMapPositionCluster;
PS2MaterialCluster gBuildingDNEnvMapTexCoordCluster;
PS2MaterialCluster gBuildingDNEnvMapColourCluster;
PS2MaterialCluster gBuildingDNEnvMapNormalCluster;

static const PS2DefaultMaterialPipelineDefinition buildingDNEnvMapMaterialDefinition = {  // 0x8A3180: name invented
    rwID_PDSPLUGIN, 0x53F2008F,
    {{&gBuildingDNEnvMapPositionCluster, 6}, {&gBuildingDNEnvMapTexCoordCluster, 7},
     {&gBuildingDNEnvMapColourCluster, 8}, {&gBuildingDNEnvMapNormalCluster, 9}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 4, 0x38, 0x12, 0xE0},
    gBuildingDNEnvMapVU1CodeArray,
    {(PS2MaterialPipelineCallBack)BuildingDNEnvMapInstanceTest,
     (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
     (PS2MaterialPipelineCallBack)BuildingDNEnvMapInstance,
     (PS2MaterialPipelineCallBack)BuildingDNEnvMapBridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingDNEnvMapPostMesh}
};
extern const RwUInt32 vu_005E1FD0[];
extern const RwUInt32 *gBuildingDNEnvMapVUPrograms[];  // (BuildingEnvMapPipelinePS2.cpp)

extern "C" RxPipeline *CreateBuildingDNEnvMapMaterialPipeline()
{
    // TODO(#672) Recover the original VU program table initializer.
    gBuildingDNEnvMapVUPrograms[4] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[5] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[0] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[1] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[6] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[7] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[2] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[3] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[12] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[13] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[8] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[9] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[14] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[15] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[10] = vu_005E1FD0;
    gBuildingDNEnvMapVUPrograms[11] = vu_005E1FD0;

    return RegisterBuildingEnvMapMaterialPipeline(gBuildingDNEnvMapPositionCluster, gBuildingDNEnvMapTexCoordCluster,
        gBuildingDNEnvMapColourCluster, gBuildingDNEnvMapNormalCluster, VIF_UNPACK_V4_16,
        &buildingDNEnvMapMaterialDefinition, 0x53F2008F);
}

RwBool BuildingDayNightEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *gBuildingDNEnvMapMatPipeline;
extern RxPipeline *gBuildingDNEnvMapObjPipeline;

extern "C" RwBool CreateBuildingDNEnvMapPipeline()
{
    gBuildingDNEnvMapMatPipeline = CreateBuildingDNEnvMapMaterialPipeline();
    if (gBuildingDNEnvMapMatPipeline == NULL)
        return FALSE;

    gBuildingDNEnvMapObjPipeline = CreateBuildingAtomicPipeline<0x53F2008E, BuildingDayNightEnvMapAtomicPipelineSetup>(
        gBuildingDNEnvMapMatPipeline);
    if (gBuildingDNEnvMapObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

PS2MaterialCluster gBuildingUVAPositionCluster;
PS2MaterialCluster gBuildingUVATexCoordCluster;
PS2MaterialCluster gBuildingUVAColourCluster;
static const PS2DefaultMaterialPipelineDefinition buildingUVAMaterialDefinition = {  // 0x8A3230: name invented
    rwID_PDSPLUGIN, 0x53F20091,
    {{&gBuildingUVAPositionCluster, 6}, {&gBuildingUVATexCoordCluster, 7}, {&gBuildingUVAColourCluster, 8},
     {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x50, 0x1A, 0xF0},
    gBuildingUVAVU1CodeArray,
    {(PS2MaterialPipelineCallBack)BuildingUVAInstanceTest,
     (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
     (PS2MaterialPipelineCallBack)BuildingUVAInstance,
     (PS2MaterialPipelineCallBack)BuildingUVABridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingUVAPostMesh}
};
extern const RwUInt32 vu_005E62D0[];
const RwUInt32 *gBuildingUVAVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

extern "C" RxPipeline *CreateBuildingUVAMaterialPipeline()
{
    gBuildingUVAVUPrograms[0] = vu_005E62D0;
    return RegisterBuildingMaterialPipeline(gBuildingUVAPositionCluster, gBuildingUVATexCoordCluster,
        gBuildingUVAColourCluster, VIF_UNPACK_V4_8, &buildingUVAMaterialDefinition, 0x53F20091);
}

RwBool BuildingUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *gBuildingUVAMatPipeline;
extern RxPipeline *gBuildingUVAObjPipeline;

extern "C" RwBool CreateBuildingUVAPipeline()
{
    gBuildingUVAMatPipeline = CreateBuildingUVAMaterialPipeline();
    if (gBuildingUVAMatPipeline == NULL)
        return FALSE;

    gBuildingUVAObjPipeline =
        CreateBuildingAtomicPipeline<0x53F20090, BuildingUVAtomicPipelineSetup>(gBuildingUVAMatPipeline);
    if (gBuildingUVAObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

PS2MaterialCluster gBuildingDNUVAPositionCluster;
PS2MaterialCluster gBuildingDNUVATexCoordCluster;
PS2MaterialCluster gBuildingDNUVAColourCluster;
static const PS2DefaultMaterialPipelineDefinition buildingDNUVAMaterialDefinition = {  // 0x8A32E0: name invented
    rwID_PDSPLUGIN, 0x53F20093,
    {{&gBuildingDNUVAPositionCluster, 6}, {&gBuildingDNUVATexCoordCluster, 7}, {&gBuildingDNUVAColourCluster, 8},
     {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
    {4, 3, 0x50, 0x1A, 0xF0},
    gBuildingDNUVAVU1CodeArray,
    {(PS2MaterialPipelineCallBack)BuildingDNUVAInstanceTest,
     (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
     (PS2MaterialPipelineCallBack)BuildingDNUVAInstance,
     (PS2MaterialPipelineCallBack)BuildingDNUVABridgeCallBack,
     (PS2MaterialPipelineCallBack)BuildingDNUVAPostMesh}
};
extern const RwUInt32 vu_005E89D0[];
const RwUInt32 *gBuildingDNUVAVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

extern "C" RxPipeline *CreateBuildingDNUVAMaterialPipeline()
{
    gBuildingDNUVAVUPrograms[0] = vu_005E89D0;
    return RegisterBuildingMaterialPipeline(gBuildingDNUVAPositionCluster, gBuildingDNUVATexCoordCluster,
        gBuildingDNUVAColourCluster, VIF_UNPACK_V4_16, &buildingDNUVAMaterialDefinition, 0x53F20093);
}

RwBool BuildingDayNightUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *gBuildingDNUVAMatPipeline;
extern RxPipeline *gBuildingDNUVAObjPipeline;

extern "C" RwBool CreateBuildingDNUVAPipeline()
{
    gBuildingDNUVAMatPipeline = CreateBuildingDNUVAMaterialPipeline();
    if (gBuildingDNUVAMatPipeline == NULL)
        return FALSE;

    gBuildingDNUVAObjPipeline =
        CreateBuildingAtomicPipeline<0x53F20092, BuildingDayNightUVAtomicPipelineSetup>(gBuildingDNUVAMatPipeline);
    if (gBuildingDNUVAObjPipeline == NULL)
        return FALSE;

    return TRUE;
}


bool RegisterBuildingPipelines()
{
    if (!CCustomBuildingPipeline::CreatePipe())
        return false;

    if (!CCustomBuildingDNPipeline::CreatePipe())
        return false;

    if (!CreateBuildingEnvMapPipeline())
        return false;

    if (!CreateBuildingDNEnvMapPipeline())
        return false;

    if (!CreateBuildingUVAPipeline())
        return false;

    if (!CreateBuildingDNUVAPipeline())
        return false;

    return true;
}

// each material pipeline's VU program table and its number of slots, as the definitions above take them (main's
// small data)
RwUInt32 gBuildingVU1CodeArray[2] = { (RwUInt32)gBuildingVUPrograms, 32 };
RwUInt32 gBuildingDNVU1CodeArray[2] = { (RwUInt32)gBuildingDNVUPrograms, 32 };
RwUInt32 gBuildingEnvMapVU1CodeArray[2] = { (RwUInt32)gBuildingEnvMapVUPrograms, 32 };
RwUInt32 gBuildingDNEnvMapVU1CodeArray[2] = { (RwUInt32)gBuildingDNEnvMapVUPrograms, 32 };
RwUInt32 gBuildingUVAVU1CodeArray[2] = { (RwUInt32)gBuildingUVAVUPrograms, 32 };
RwUInt32 gBuildingDNUVAVU1CodeArray[2] = { (RwUInt32)gBuildingDNUVAVUPrograms, 32 };
