// INIT.PM's part of the PS2's other vehicle pipeline (VehiclePipelinePS2.cpp): the pipelines' creation, which
// CVehicleRendererPS2::Initialise runs once. The clusters, tables and pipelines it fills are main's
#include "CarFXRenderer.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include "../RwStuff/PS2DefaultMaterialPipeline.h"
#include "../RwStuff/PS2GSState.h"
#include <rpadc.h>
#include <rpskin.h>
#include <rphanim.h>
#include <string.h>
#include <eekernel.h>
#include <eestruct.h>
#include "../ModelInfo/VehicleModelInfo.h"
#include "../RwStuff/VisibilityPlugins.h"
// the building pipelines' bridge parts, and their inline DI and EI (BuildingEnvMapPipelinePS2.cpp)
#include "MBR/PS2BuildingBridge.h"

static const RwUInt32 VEHICLE_PDS_PIPELINE_ID = 0x53F20084;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

extern PS2MaterialCluster gVehiclePositionCluster;
extern PS2MaterialCluster gVehicleTexCoordCluster;
extern PS2MaterialCluster gVehicleColourCluster;
extern PS2MaterialCluster gVehicleNormalCluster;
extern const RwUInt32 vu_005DA980[];
extern const RwUInt32 vu_005DA950[];
extern const RwUInt32 vu_005CE630[];
extern const RwUInt32 *gVehicleVUPrograms[32];
extern const RwUInt32 *gVehicleEnvMapVUPrograms[32];
extern RwUInt32 gVehicleVU1CodeArray[];
extern RwUInt32 gVehicleEnvMapVU1CodeArray[];
extern RxPipeline *gVehicleEnvMapMatPipeline;
extern RxPipeline *gVehicleEnvMapUV2MatPipeline;
extern RxPipeline *gVehicleEnvMapObjPipeline;
extern RwFrame *gEnvMapFrame1;
extern RwFrame *gEnvMapFrame2;
extern PS2MaterialCluster gVehicleEnvMapPositionCluster;
extern PS2MaterialCluster gVehicleEnvMapTexCoordCluster;
extern PS2MaterialCluster gVehicleEnvMapTexCoord2Cluster;
extern PS2MaterialCluster gVehicleEnvMapColourCluster;
extern PS2MaterialCluster gVehicleEnvMapNormalCluster;

static const RwUInt32 VEHICLE_MATERIAL_PIPELINE_ID = 0x53F20085;
static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;

// the material pipelines' callbacks (VehiclePipelinePS2.cpp's): the mesh instance test, the resource entry allocator
// (RenderWare's, 0x392658), the instance, bridge and post-mesh callbacks
extern "C" RwBool RpMeshPS2AllResEntryAllocCallBack();
RwBool VehicleMeshInstanceTest(rwPS2AllPipeData *pData);
RwBool VehicleMeshInstance(rwPS2AllPipeData *pData, void *);
RwBool VehiclePostMesh(rwPS2AllPipeData *);
RwBool VehicleEnvMapMeshInstanceTest(rwPS2AllPipeData *pData);
RwBool VehicleEnvMapMeshInstance(rwPS2AllPipeData *pData, void *);
RwBool VehicleEnvMapUV2MeshInstance(rwPS2AllPipeData *pData, void *);
RwBool VehicleEnvMapPostMesh(rwPS2AllPipeData *);

typedef void (*PS2MaterialPipelineCallBack)();

extern "C" RwBool RxPS2AllDefaultAtomicSetup(rwPS2AllPipeData *pData,
    RwMatrix **ppViewMatrix);  // 0x00392368, name invented
static const RwUInt32 VEHICLE_ENV_MAP_MATERIAL_ID = 0x53F20087;
static const RwUInt32 VEHICLE_SPECULAR_MATERIAL_ID = 0x53F2008B;

RxPipeline *CreateVehicleEnvMapMaterialPipelines(RxPipeline **pMaterial, RxPipeline **pSpecularMaterial)
{
    // TODO(#672) Recover the original VU program table initializer.
    gVehicleEnvMapVUPrograms[4] = vu_005CE630;
    gVehicleEnvMapVUPrograms[5] = vu_005CE630;
    gVehicleEnvMapVUPrograms[0] = vu_005CE630;
    gVehicleEnvMapVUPrograms[1] = vu_005CE630;
    gVehicleEnvMapVUPrograms[6] = vu_005CE630;
    gVehicleEnvMapVUPrograms[7] = vu_005CE630;
    gVehicleEnvMapVUPrograms[2] = vu_005CE630;
    gVehicleEnvMapVUPrograms[3] = vu_005CE630;
    gVehicleEnvMapVUPrograms[12] = vu_005CE630;
    gVehicleEnvMapVUPrograms[13] = vu_005CE630;
    gVehicleEnvMapVUPrograms[8] = vu_005CE630;
    gVehicleEnvMapVUPrograms[9] = vu_005CE630;
    gVehicleEnvMapVUPrograms[14] = vu_005CE630;
    gVehicleEnvMapVUPrograms[15] = vu_005CE630;
    gVehicleEnvMapVUPrograms[10] = vu_005CE630;
    gVehicleEnvMapVUPrograms[11] = vu_005CE630;

    memcpy(&gVehicleEnvMapPositionCluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleEnvMapPositionCluster, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&gVehicleEnvMapTexCoordCluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleEnvMapTexCoordCluster, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&gVehicleEnvMapTexCoord2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleEnvMapTexCoord2Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&gVehicleEnvMapColourCluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleEnvMapColourCluster, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED),
        16);

    memcpy(&gVehicleEnvMapNormalCluster, &RxClPS2user4, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleEnvMapNormalCluster, VifUnpackCommand(VIF_UNPACK_V4_8));

    // (0x8A2CE0, 0x8A2D70)
    static PS2DefaultMaterialPipelineDefinition materialDefinition = {
        rwID_PDSPLUGIN, VEHICLE_ENV_MAP_MATERIAL_ID,
        {{&gVehicleEnvMapPositionCluster, 6}, {&gVehicleEnvMapTexCoordCluster, 7}, {&gVehicleEnvMapColourCluster, 8},
         {&gVehicleEnvMapNormalCluster, 9}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
        {4, 4, 0x38, 0x12, 0xE0},
        gVehicleEnvMapVU1CodeArray,
        {(PS2MaterialPipelineCallBack)VehicleEnvMapMeshInstanceTest, (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
         (PS2MaterialPipelineCallBack)VehicleEnvMapMeshInstance,
         (PS2MaterialPipelineCallBack)CVehiclePipelinePS2::EnvMapBridgeCallBack,
         (PS2MaterialPipelineCallBack)VehicleEnvMapPostMesh}
    };
    static PS2DefaultMaterialPipelineDefinition specularDefinition = {
        rwID_PDSPLUGIN, VEHICLE_SPECULAR_MATERIAL_ID,
        {{&gVehicleEnvMapPositionCluster, 6}, {&gVehicleEnvMapTexCoord2Cluster, 7},
         {&gVehicleEnvMapColourCluster, 8}, {&gVehicleEnvMapNormalCluster, 9}, {NULL, 10}, {NULL, 10}, {NULL, 10},
         {NULL, 10}, {NULL, 0}, {NULL, 0}},
        {4, 4, 0x38, 0x12, 0xE0},
        gVehicleEnvMapVU1CodeArray,
        {(PS2MaterialPipelineCallBack)VehicleEnvMapMeshInstanceTest, (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
         (PS2MaterialPipelineCallBack)VehicleEnvMapUV2MeshInstance,
         (PS2MaterialPipelineCallBack)CVehiclePipelinePS2::EnvMapBridgeCallBack,
         (PS2MaterialPipelineCallBack)VehicleEnvMapPostMesh}
    };
    PS2PipelineRegistration materialRegistration;
    materialRegistration.pDefinition = &materialDefinition;
    materialRegistration.materialPipelineId = 0;
    materialRegistration.pipelineId = VEHICLE_ENV_MAP_MATERIAL_ID;
    materialRegistration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    materialRegistration.pPipeline = NULL;
    RegisterPS2Pipeline(&materialRegistration);
    RxPipeline *material = GetPS2Pipeline(VEHICLE_ENV_MAP_MATERIAL_ID);

    PS2PipelineRegistration specularRegistration;
    *pMaterial = material;
    specularRegistration.pDefinition = &specularDefinition;
    specularRegistration.materialPipelineId = 0;
    specularRegistration.pipelineId = VEHICLE_SPECULAR_MATERIAL_ID;
    specularRegistration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    specularRegistration.pPipeline = NULL;
    RegisterPS2Pipeline(&specularRegistration);
    *pSpecularMaterial = GetPS2Pipeline(VEHICLE_SPECULAR_MATERIAL_ID);
    return material;
}

static const RwUInt32 VEHICLE_ENVMAP_PDS_PIPELINE_ID = 0x53F20086;

static inline RxPipeline *CreateEnvMapAtomicPipeline(RxPipeline *pMaterialPipeline)
{
    if (pMaterialPipeline == NULL)
        return NULL;

    static PS2AtomicPipelineDefinition definition = {
        rwID_PDSPLUGIN, VEHICLE_ENVMAP_PDS_PIPELINE_ID, RxPS2AllDefaultAtomicSetup, NULL, NULL
    };
    PS2PipelineRegistration registration;
    registration.pDefinition = &definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = VEHICLE_ENVMAP_PDS_PIPELINE_ID;
    registration.definitionType = PS2_ATOMIC_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(VEHICLE_ENVMAP_PDS_PIPELINE_ID);
}

RwBool CreateVehicleEnvMapPipeline()
{
    CreateVehicleEnvMapMaterialPipelines(&gVehicleEnvMapMatPipeline, &gVehicleEnvMapUV2MatPipeline);
    if (!gVehicleEnvMapMatPipeline || !gVehicleEnvMapUV2MatPipeline)
        return FALSE;

    gVehicleEnvMapObjPipeline = CreateEnvMapAtomicPipeline(gVehicleEnvMapMatPipeline);
    if (gVehicleEnvMapObjPipeline == NULL)
        return FALSE;

    if (gEnvMapFrame1 == NULL)
    {
        gEnvMapFrame1 = RwFrameCreate();
        RwV3d xAxis = {1.0f, 0.0f, 0.0f};
        RwV3d yAxis = {0.0f, 1.0f, 0.0f};
        RwV3d zAxis = {0.0f, 0.0f, 1.0f};
        RwMatrix *pMatrix = RwFrameGetMatrix(gEnvMapFrame1);
        RwMatrixRotate(pMatrix, &xAxis, 33.0f, rwCOMBINEREPLACE);
        RwMatrixRotate(pMatrix, &yAxis, -33.0f, rwCOMBINEPOSTCONCAT);
        RwMatrixRotate(pMatrix, &zAxis, 66.0f, rwCOMBINEPOSTCONCAT);
        RwFrameUpdateObjects(gEnvMapFrame1);
        RwFrameGetLTM(gEnvMapFrame1);
    }

    if (gEnvMapFrame2 == NULL)
    {
        gEnvMapFrame2 = RwFrameCreate();
        RwFrameSetIdentity(gEnvMapFrame2);
        RwFrameUpdateObjects(gEnvMapFrame2);
    }

    CCustomCarEnvMapPipeline::m_gEnvMapPipeMatDataPool =
        new CustomEnvMapPipeMaterialDataPool(768, "CustomEnvMapPipeMatDataPool");
    CCustomCarEnvMapPipeline::m_gEnvMapPipeAtmDataPool =
        new CustomEnvMapPipeAtomicDataPool(512, "CustomEnvMapPipeAtmDataPool");
    CCustomCarEnvMapPipeline::m_gSpecMapPipeMatDataPool =
        new CustomSpecMapPipeMaterialDataPool(512, "CustomSpecMapPipeMaterialDataPool");
    return TRUE;
}

RxPipeline *CreateVehicleMaterialPipeline()
{
    gVehicleVUPrograms[0] = vu_005DA980;
    gVehicleVUPrograms[1] = vu_005DA980;
    gVehicleVUPrograms[2] = vu_005DA980;

    memcpy(&gVehiclePositionCluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehiclePositionCluster, VifUnpackCommand(VIF_UNPACK_V4_16), 1);

    memcpy(&gVehicleTexCoordCluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleTexCoordCluster, VifUnpackCommand(VIF_UNPACK_V2_16), 1);

    memcpy(&gVehicleColourCluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleColourCluster, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED), 16);

    memcpy(&gVehicleNormalCluster, &RxClPS2user4, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gVehicleNormalCluster, VifUnpackCommand(VIF_UNPACK_V4_8), 1);

    // (0x8A2EC0)
    static PS2DefaultMaterialPipelineDefinition definition = {
        rwID_PDSPLUGIN, VEHICLE_MATERIAL_PIPELINE_ID,
        {{&gVehiclePositionCluster, 6}, {&gVehicleTexCoordCluster, 7}, {&gVehicleColourCluster, 8},
         {&gVehicleNormalCluster, 9}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 0}, {NULL, 0}},
        {4, 4, 0x45, 0x17, 0x114},
        gVehicleVU1CodeArray,
        {(PS2MaterialPipelineCallBack)VehicleMeshInstanceTest, (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
         (PS2MaterialPipelineCallBack)VehicleMeshInstance, (PS2MaterialPipelineCallBack)CVehiclePipelinePS2::BridgeCallBack,
         (PS2MaterialPipelineCallBack)VehiclePostMesh}
    };
    PS2PipelineRegistration registration;
    registration.pDefinition = &definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = VEHICLE_MATERIAL_PIPELINE_ID;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(VEHICLE_MATERIAL_PIPELINE_ID);
}

static inline RxPipeline *CreateVehicleAtomicPipeline(RxPipeline *pMaterialPipeline)
{
    if (pMaterialPipeline == NULL)
        return NULL;

    static PS2AtomicPipelineDefinition definition = {
        rwID_PDSPLUGIN, VEHICLE_PDS_PIPELINE_ID, RxPS2AllDefaultAtomicSetup, NULL, pMaterialPipeline
    };
    PS2PipelineRegistration registration;
    registration.pDefinition = &definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = VEHICLE_PDS_PIPELINE_ID;
    registration.definitionType = PS2_ATOMIC_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(VEHICLE_PDS_PIPELINE_ID);
}

RwBool CVehiclePipelinePS2::CreatePipe()
{
    MatPipeline = CreateVehicleMaterialPipeline();
    if (MatPipeline == NULL)
        return FALSE;

    ObjPipeline = CreateVehicleAtomicPipeline(MatPipeline);
    if (ObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

// each material pipeline's VU program table and its number of slots, as the definitions above take them: the overlay's
// small data, in main's .sdata after PC_PlantsMgr_overlay.cpp's and ahead of BuildingPipelines_overlay.cpp's, as the
// original has them (0x0066A5E8)
RwUInt32 gVehicleEnvMapVU1CodeArray[2] = { (RwUInt32)gVehicleEnvMapVUPrograms, 32 };
RwUInt32 gVehicleVU1CodeArray[2] = { (RwUInt32)gVehicleVUPrograms, 32 };
