// The PS2's other vehicle pipeline (4ffce0-500700): see CarFXRenderer.h. Its names are invented; only its atomic and
// material setup are written yet, the car pipeline's (CarFXRenderer.cpp's 510250, 510300) for its own pipelines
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

RxPipeline *CVehiclePipelinePS2::ObjPipeline;
RxPipeline *CVehiclePipelinePS2::MatPipeline;

static const RwUInt32 VEHICLE_PDS_PIPELINE_ID = 0x53F20084;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

PS2MaterialCluster gVehiclePositionCluster;
PS2MaterialCluster gVehicleTexCoordCluster;
PS2MaterialCluster gVehicleColourCluster;
PS2MaterialCluster gVehicleNormalCluster;
extern const RwUInt32 vu_005DA980[];
extern const RwUInt32 vu_005DA950[];
// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: CreateVehicleMaterialPipeline sets the programs it draws with
const RwUInt32 *gVehicleVUPrograms[32] = {
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950,
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950
};
// the VU programs' tables and their counts, in main's small data (0x66A5F0, 0x66A5E8)
extern RwUInt32 gVehicleVU1CodeArray[];
extern RwUInt32 gVehicleEnvMapVU1CodeArray[];

static const RwUInt32 VEHICLE_MATERIAL_PIPELINE_ID = 0x53F20085;
static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;

// the material pipelines' callbacks (defined below): the mesh instance test, the resource entry allocator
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
    static const PS2DefaultMaterialPipelineDefinition definition = {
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

extern "C" RwBool RxPS2AllDefaultAtomicSetup(rwPS2AllPipeData *pData,
    RwMatrix **ppViewMatrix);  // 0x00392368, name invented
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

// the environment-map pipelines CreateVehicleEnvMapPipeline makes (CustomCarEnvMapPipeline.cpp's material setup sets
// the material ones), and the two frames whose inverted LTMs CCustomCarEnvMapPipeline::PreRenderUpdate keeps
RxPipeline *gVehicleEnvMapMatPipeline;
RxPipeline *gVehicleEnvMapUV2MatPipeline;
RxPipeline *gVehicleEnvMapObjPipeline;
RwFrame *gEnvMapFrame1;
RwFrame *gEnvMapFrame2;
PS2MaterialCluster gVehicleEnvMapPositionCluster;
PS2MaterialCluster gVehicleEnvMapTexCoordCluster;
PS2MaterialCluster gVehicleEnvMapTexCoord2Cluster;
PS2MaterialCluster gVehicleEnvMapColourCluster;
PS2MaterialCluster gVehicleEnvMapNormalCluster;
extern const RwUInt32 vu_005CE630[];
extern const RwUInt32 vu_005DA950[];

// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: the function below sets the programs it draws with
const RwUInt32 *gVehicleEnvMapVUPrograms[32] = {
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950,
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950
};

// each table and its number of slots, as the pipeline definitions take them (main's small data)
RwUInt32 gVehicleEnvMapVU1CodeArray[2] = { (RwUInt32)gVehicleEnvMapVUPrograms, 32 };
RwUInt32 gVehicleVU1CodeArray[2] = { (RwUInt32)gVehicleVUPrograms, 32 };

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
    static const PS2DefaultMaterialPipelineDefinition materialDefinition = {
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
    static const PS2DefaultMaterialPipelineDefinition specularDefinition = {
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

    static const PS2AtomicPipelineDefinition definition = {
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

// a tristripped geometry gets its ADC flags first (500620)
RpAtomic *CVehiclePipelinePS2::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    if (pAtomic && ObjPipeline)
    {
        RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
        if (!(RpGeometryGetFlags(pGeometry) & rpGEOMETRYNATIVE) &&
            (RpGeometryGetFlags(pGeometry) & rpGEOMETRYTRISTRIP))
        {
            if (ADCGeometryGetFlags(pGeometry) == NULL)
            {
                if (!ADCGeometryConvertStrips(pGeometry))
                    return NULL;
                ADCGeometryGetFlags(pGeometry);
            }
        }

        pAtomic->pipeline = ObjPipeline;
        return pAtomic;
    }

    return NULL;
}

// 5006d0
RpMaterial *CVehiclePipelinePS2::CustomPipeMaterialSetup(RpMaterial *pMaterial)
{
    if (pMaterial && MatPipeline)
    {
        pMaterial->pipeline = MatPipeline;
        return pMaterial;
    }

    return NULL;
}

extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(rwPS2AllPipeData *pData);
void RestoreEnvMapGSState();
extern "C" RwBool DebugPipelineMeshInstance(rwPS2AllPipeData *pData, const char *pName);

// Names invented. Callbacks for the vehicle material templates at 0x008A2EC0, 0x008A2CE0 and 0x008A2D70.
RwBool VehicleMeshInstanceTest(rwPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool VehiclePostMesh(rwPS2AllPipeData *)
{
    return TRUE;
}

RwBool VehicleMeshInstance(rwPS2AllPipeData *pData, void *)
{
    DebugPipelineMeshInstance(pData, "CVCarPipe");
    return FALSE;
}

RwBool VehicleEnvMapMeshInstanceTest(rwPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool VehicleEnvMapPostMesh(rwPS2AllPipeData *)
{
    RestoreEnvMapGSState();
    return TRUE;
}

RwBool VehicleEnvMapMeshInstance(rwPS2AllPipeData *pData, void *)
{
    DebugPipelineMeshInstance(pData, "CVCarEnvMapPipe");
    return FALSE;
}

RwBool VehicleEnvMapUV2MeshInstance(rwPS2AllPipeData *pData, void *)
{
    DebugPipelineMeshInstance(pData, "CVCarEnvMapUV2Pipe");
    return FALSE;
}

// a DMA quadword written a word or a float at a time
union VehicleEnvMapDmaPacket
{
    RwUInt128 qword;
    RwUInt64 dword[2];
    RwUInt32 word[4];
    RwReal real[4];
};

extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern "C" void _rwDMAAddPURef(PS2AllResEntryHeader *header);
extern "C" void skyTexCachePrefetchRaster(RwRaster *raster);
extern "C" RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool wait);
extern "C" void _rpMeshPS2AllMatColourUpload(const RwRGBA *colour, RwReal scale);
extern "C" void _rpMeshPS2AllSurfacePropertiesUpload(const RwSurfaceProperties *surfProps, RwReal extra);
extern RwRaster *GetRasterTex0(RwRaster *raster, uint32 *high, uint32 *low);
void SetVehiclePipelineTextureState(RwTexture *texture);
extern RwFrame *GetEnvMapMatrix(const RxPS2AllPipeData *pipeData, RwFrame *envMapFrame,
                                const RwMatrix *inverseEnvMapMatrix, RwMatrix *matrix);
extern RwBool GetEnvMapTranslation(const RxPS2AllPipeData *pipeData, const RwMatrix *matrix,
                                   CustomEnvMapPipeMaterialData *material, CustomEnvMapPipeAtomicData *atomicData,
                                   RwV2d *result);
extern RwBool GetCameraSpaceEnvMapLighting(const RxPS2AllPipeData *pipeData, RwMatrix *matrix, RwV4d *direction);
extern RwUInt128 *_rwDMAPktPtr;
extern RwRaster *skyTextureRaster;
extern RwBool skyVertexAlpha;
extern RwInt32 skyCullMode;
extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwUInt32 skyUserSwitch1;
extern RwUInt32 skyUserSwitch2;
extern void *skyUploadedCode;
extern long skyFogcol;
extern long skyTex1_1;
extern long skyAlpha_1;
extern long gEnvMapSavedTest1;
extern long gEnvMapSavedAlpha1;
extern long gEnvMapSavedFogCol;
extern RwUInt128 gifTag128;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;
extern RwFrame *gEnvMapFrame1;
extern RwFrame *gEnvMapFrame2;
extern RwMatrix gInvEnvMapMatrix1;  // CustomCarEnvMapPipeline.cpp's invEnvMapMatrix1
extern RwMatrix gInvEnvMapMatrix2;  // and invEnvMapMatrix2
extern RwSurfaceProperties gLightSurfProps;  // VehicleModelInfo.cpp's: a light's surface when it's on, 16, 0, 0
extern RwTexture *gDirtTexture;

// the atomic's id bits (CVisibilityPlugins::GetAtomicId) the bridge tests. Names invented
#define VEHICLE_ATOMIC_SKIP_TRANSLUCENT 0x1000
#define VEHICLE_ATOMIC_NO_ENVMAP 0x6000

// the material's effect flags, PC's in its surface properties' specular (CCustomCarEnvMapPipeline)
#define VEHICLE_FX_ENVMAP 1
#define VEHICLE_FX_ENVMAP2 2
#define VEHICLE_FX_SPECULAR 4

// The vehicle material pipeline's bridge callback (CVCarPipe, the fourth callback of the material template at
// 0x008A2EC0): EnvMapBridgeCallBack's colours and base texture, with the dirt level, without the environment and
// specular maps; VU1 gets the texture's TEX0 and TEX2, then the rest is RenderWare's default bridge, as the car
// pipeline's (CarFXRenderer.cpp's) has it. Name invented. The dirt texture and the dirt level are each read into a
// variable first, as EnvMapBridgeCallBack has them (the game's registers, a0 at 0x004FFF2C and t0 at 0x004FFF50)
RwBool CVehiclePipelinePS2::BridgeCallBack(RxPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;

    if ((CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_SKIP_TRANSLUCENT) && pData->matCol.alpha < 255)
        return TRUE;

    // the light, or the colour slot: one variable (a2, 0x004FFDC4 and 0x004FFE68), as DefaultMaterialBridgeCallBack
    // has it
    RwInt32 index;
    RwUInt32 colour = *(RwUInt32 *)&pData->matCol & 0xFFFFFF;
    RwTexture *pRemapTexture = CVehicleModelInfo::ms_pRemapTexture;
    if (pRemapTexture && pData->texture && pData->texture->name[0] == '#')
        pData->texture = pRemapTexture;
    if (pData->texture == CVehicleModelInfo::ms_pLightsTexture)
    {
        index = -1;
        if (colour == 0x00AFFF)
            index = CVehicleModelInfo::FRONT_LEFT_LIGHT;
        else if (colour == 0xC8FF00)
            index = CVehicleModelInfo::FRONT_RIGHT_LIGHT;
        else if (colour == 0x00FFB9)
            index = CVehicleModelInfo::REAR_LEFT_LIGHT;
        else if (colour == 0x003CFF)
            index = CVehicleModelInfo::REAR_RIGHT_LIGHT;
        *(RwUInt32 *)&pData->matCol |= 0xFFFFFF;
        if (index != -1 && CVehicleModelInfo::ms_lightsOn[index])
        {
            pData->texture = CVehicleModelInfo::ms_pLightsOnTexture;
            pData->surfProps = &gLightSurfProps;
        }
    }
    else
    {
        if (colour == 0x00FF3C)
            index = CVehicleModelInfo::ms_currentCol[0];
        else if (colour == 0xAF00FF)
            index = CVehicleModelInfo::ms_currentCol[1];
        else if (colour == 0xFFFF00)
            index = CVehicleModelInfo::ms_currentCol[2];
        else if (colour == 0xFF00FF)
            index = CVehicleModelInfo::ms_currentCol[3];
        else
            goto colourDone;
        pData->matCol.red = CVehicleModelInfo::ms_vehicleColourTable[index].red;
        pData->matCol.green = CVehicleModelInfo::ms_vehicleColourTable[index].green;
        pData->matCol.blue = CVehicleModelInfo::ms_vehicleColourTable[index].blue;
    }
colourDone:

    // the base texture in context 1, with the dirt level as its CLUT offset when it's the grunge texture
    RwUInt64 tex2 = 0;
    RwUInt64 tex0 = 0;
    RwTexture *pTexture = pData->texture;
    uint32 tex0High, tex0Low;
    if (pTexture)
    {
        skyTexCachePrefetchRaster(pTexture->raster);
        skyTexCacheAccessRaster(pTexture->raster, FALSE);
        GetRasterTex0(pTexture->raster, &tex0High, &tex0Low);
        tex0 = ((RwUInt64)tex0High << 32) | tex0Low;
        tex2 = tex0;
        RwTexture *pDirtTexture = gDirtTexture;
        if (pTexture == pDirtTexture)
        {
            RwUInt64 *pTex2 = &tex2;
            RwUInt64 cbp = CCarFXRenderer::ms_nDirtLevel & 0x1F;
            *pTex2 &= ~((RwUInt64)0x1F << 56);
            *pTex2 |= cbp << 56;
            RwUInt64 cld = 0;
            *pTex2 &= ~((RwUInt64)0x7 << 61);
            *pTex2 |= cld << 61;
        }
        else
        {
            RwUInt64 *pTex2 = &tex2;
            RwUInt64 cld = 0;
            *pTex2 &= ~((RwUInt64)0x7 << 61);
            *pTex2 |= cld << 61;
        }
        skyTextureRaster = (RwRaster *)-1;
    }
    SetVehiclePipelineTextureState(pTexture);

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 19;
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

    // the texture's TEX0 and TEX2, for VU1 to send to the GS
    {
        RwUInt128 *pDma;
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        VehicleEnvMapDmaPacket packet;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the registers to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = 0x6C0303CD;
        *pDma++ = packet.qword;

        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x6L, tex0);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x16L, tex2);
        *pDma++ = ltmp;
        _rwDMAPktPtr = pDma;
    }

    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    return BuildingBridgeEnd(pData);
}

// The vehicle environment-map material pipelines' bridge callback (CVCarEnvMapPipe and CVCarEnvMapUV2Pipe, the
// fourth callback of the material templates at 0x008A2CE0 and 0x008A2D70). It puts the car's colours and lights into
// the mesh's material colour and texture, as PC's CVehicleModelInfo::SetEditableMaterialsCB does to the materials,
// then uploads the base texture with the dirt level, the environment and specular maps, and VU1's light and
// environment-map matrices. The rest is RenderWare's default bridge, as the building pipelines' have it. Name
// invented. TEX2's CLUT offset (the dirt level) and CLUT load control are each cleared, stored, then or'ed in and
// stored again, and the 0 or'ed into CLD is shifted at run time (0x5070F8): a value in a variable, not a constant,
// as the dirt level is a 64-bit variable (t0, 0x005070C0). The environment map's translation and scale are one
// 16-byte object (0x1B0 and 0x1B8, with 0x1C0 left free below TEX2's slot, 0x507390).
RwBool CVehiclePipelinePS2::EnvMapBridgeCallBack(RxPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;
    RpMaterial *pMaterial = pData->mesh->material;
    CustomEnvMapPipeMaterialData *pEnvData = ENVMAPPIPEDATAPTR(pMaterial);

    if ((CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_SKIP_TRANSLUCENT) && pData->matCol.alpha < 255)
        return TRUE;

    // the light, or the colour slot: one variable, as DefaultMaterialBridgeCallBack has it
    RwInt32 index;
    RwUInt32 colour = *(RwUInt32 *)&pData->matCol & 0xFFFFFF;
    RwTexture *pRemapTexture = CVehicleModelInfo::ms_pRemapTexture;
    if (pRemapTexture && pData->texture && pData->texture->name[0] == '#')
        pData->texture = pRemapTexture;
    if (pData->texture == CVehicleModelInfo::ms_pLightsTexture)
    {
        index = -1;
        if (colour == 0x00AFFF)
            index = CVehicleModelInfo::FRONT_LEFT_LIGHT;
        else if (colour == 0xC8FF00)
            index = CVehicleModelInfo::FRONT_RIGHT_LIGHT;
        else if (colour == 0x00FFB9)
            index = CVehicleModelInfo::REAR_LEFT_LIGHT;
        else if (colour == 0x003CFF)
            index = CVehicleModelInfo::REAR_RIGHT_LIGHT;
        *(RwUInt32 *)&pData->matCol |= 0xFFFFFF;
        if (index != -1 && CVehicleModelInfo::ms_lightsOn[index])
        {
            pData->texture = CVehicleModelInfo::ms_pLightsOnTexture;
            pData->surfProps = &gLightSurfProps;
        }
    }
    else
    {
        if (colour == 0x00FF3C)
            index = CVehicleModelInfo::ms_currentCol[0];
        else if (colour == 0xAF00FF)
            index = CVehicleModelInfo::ms_currentCol[1];
        else if (colour == 0xFFFF00)
            index = CVehicleModelInfo::ms_currentCol[2];
        else if (colour == 0xFF00FF)
            index = CVehicleModelInfo::ms_currentCol[3];
        else
            goto colourDone;
        pData->matCol.red = CVehicleModelInfo::ms_vehicleColourTable[index].red;
        pData->matCol.green = CVehicleModelInfo::ms_vehicleColourTable[index].green;
        pData->matCol.blue = CVehicleModelInfo::ms_vehicleColourTable[index].blue;
    }
colourDone:

    // the GS state the post-mesh callback puts back
    gEnvMapSavedTest1 = skyTest_1;
    gEnvMapSavedAlpha1 = skyAlpha_1;
    gEnvMapSavedFogCol = skyFogcol;

    RwUInt32 fxFlags = *(RwUInt32 *)&pMaterial->surfaceProps.specular & 7;
    RwBool bNoEnvMap = (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_NO_ENVMAP) != 0;
    RwUInt64 tex2 = 0;
    bool bEnvMap = (fxFlags & VEHICLE_FX_ENVMAP) != 0;
    bool bEnvMap2 = (fxFlags & VEHICLE_FX_ENVMAP2) != 0;
    bool bSpecular = (fxFlags & VEHICLE_FX_SPECULAR) != 0;
    RwUInt64 tex0 = 0;
    RwUInt64 envTex0 = 0;
    RwUInt64 specTex0 = 0;
    uint32 tex0High, tex0Low;

    // the base texture in context 1, with the dirt level as its CLUT offset when it's the grunge texture
    RwTexture *pTexture = pData->texture;
    if (pTexture)
    {
        skyTexCachePrefetchRaster(pTexture->raster);
        skyTexCacheAccessRaster(pTexture->raster, FALSE);
        GetRasterTex0(pTexture->raster, &tex0High, &tex0Low);
        tex0 = ((RwUInt64)tex0High << 32) | tex0Low;
        tex2 = tex0;
        RwTexture *pDirtTexture = gDirtTexture;
        if (pTexture == pDirtTexture)
        {
            RwUInt64 *pTex2 = &tex2;
            RwUInt64 cbp = CCarFXRenderer::ms_nDirtLevel & 0x1F;
            *pTex2 &= ~((RwUInt64)0x1F << 56);
            *pTex2 |= cbp << 56;
            RwUInt64 cld = 0;
            *pTex2 &= ~((RwUInt64)0x7 << 61);
            *pTex2 |= cld << 61;
        }
        else
        {
            RwUInt64 *pTex2 = &tex2;
            RwUInt64 cld = 0;
            *pTex2 &= ~((RwUInt64)0x7 << 61);
            *pTex2 |= cld << 61;
        }
    }

    // the environment map and the specular map in context 2
    RwTexture *pEnvTexture = NULL;
    if ((bEnvMap || bEnvMap2) && !bNoEnvMap)
    {
        pEnvTexture = CCustomCarEnvMapPipeline::GetFxEnvTexture(pMaterial);
        if (pEnvTexture)
        {
            skyTexCachePrefetchRaster(pEnvTexture->raster);
            skyTexCacheAccessRaster(pEnvTexture->raster, TRUE);
            GetRasterTex0(pEnvTexture->raster, &tex0High, &tex0Low);
            envTex0 = ((RwUInt64)tex0High << 32) | tex0Low;
        }
        else
        {
            fxFlags &= ~(VEHICLE_FX_ENVMAP | VEHICLE_FX_ENVMAP2);
            bEnvMap = false;
            bEnvMap2 = false;
        }
    }
    RwTexture *pSpecTexture = NULL;
    if (bSpecular && !bNoEnvMap)
    {
        pSpecTexture = CCustomCarEnvMapPipeline::GetFxSpecTexture(pMaterial);
        if (pSpecTexture)
        {
            skyTexCachePrefetchRaster(pSpecTexture->raster);
            skyTexCacheAccessRaster(pSpecTexture->raster, TRUE);
            GetRasterTex0(pSpecTexture->raster, &tex0High, &tex0Low);
            specTex0 = ((RwUInt64)tex0High << 32) | tex0Low;
        }
        else
        {
            fxFlags &= ~VEHICLE_FX_SPECULAR;
            bSpecular = false;
        }
    }
    SetVehiclePipelineTextureState(pTexture);
    if (pTexture || pEnvTexture || pSpecTexture)
        skyTextureRaster = (RwRaster *)-1;

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 40;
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

    // the environment map's and the specular light's constants
    {
        RwUInt128 *pDma;
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        // the environment map's translation, then its scale: one qword for VU1
        RwV2d envTransform[2];
        RwMatrix envMatrix;
        RwMatrix lightMatrix;
        RwV4d lightDirection;
        VehicleEnvMapDmaPacket packet;
        RwReal shininess = pEnvData->GetfShininess();
        RwReal lightingMult = CCustomCarEnvMapPipeline::m_EnvMapLightingMult;
        RwReal specularity = 0.0f;

        if (bNoEnvMap)
        {
            shininess = 0.0f;
            fxFlags = 0;
        }
        else
        {
            if (bEnvMap)
            {
                GetEnvMapMatrix(pData, gEnvMapFrame1, &gInvEnvMapMatrix1, &envMatrix);
                const RwReal spacingX = 50.0f * pEnvData->GetfEnvTransSclX();
                const RwReal spacingY = 50.0f * pEnvData->GetfEnvTransSclY();
                envTransform[0].x = -((envMatrix.pos.x - spacingX * (RwInt32)(envMatrix.pos.x / spacingX)) / spacingX);
                envTransform[0].y = -((envMatrix.pos.y - spacingY * (RwInt32)(envMatrix.pos.y / spacingY)) / spacingY);
            }
            else if (bEnvMap2)
            {
                CustomEnvMapPipeAtomicData *pAtomicData = CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(pAtomic);
                if (!pAtomicData)
                    fxFlags &= ~VEHICLE_FX_ENVMAP2;
                else
                {
                    GetEnvMapMatrix(pData, gEnvMapFrame2, &gInvEnvMapMatrix2, &envMatrix);
                    GetEnvMapTranslation(pData, &envMatrix, pEnvData, pAtomicData, &envTransform[0]);
                }
            }
            envTransform[1].x = pEnvData->GetfEnvScaleX();
            envTransform[1].y = pEnvData->GetfEnvScaleY();
            if (bSpecular)
            {
                GetCameraSpaceEnvMapLighting(pData, &lightMatrix, &lightDirection);
                specularity = CCustomCarEnvMapPipeline::GetFxSpecSpecularity(pMaterial);
            }
        }

        RwUInt32 primType = pData->primType;
        RwUInt32 fog = pData->transType & 1;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the constants to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = 0x6C1303BD;
        *pDma++ = packet.qword;

        // A+D: FOGCOL, then the specular map's TEX0_2
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x3DL, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x7L, specTex0);
        *pDma++ = ltmp;
        // A+D: FOGCOL, then the environment map's TEX0_2
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x3DL, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x7L, envTex0);
        *pDma++ = ltmp;
        // A+D: FOGCOL back, then the base texture's TEX0_1 and its TEX2_1
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x3DL, skyFogcol);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x6L, tex0);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x16L, tex2);
        *pDma++ = ltmp;

        // the vertices' GIF tag, as the building environment-map bridges have it
        tmp = ((RwUInt64)((RwUInt32)((RwUInt64)(fog << 5) | 0x258 | (RwUInt64)primType) << 15) | 0x30004000) << 32;
        tmp1 = 0x412;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        // the specular light's camera-space matrix, its specularity and the effect flags in the rows' w, and its
        // direction
        packet.real[0] = lightMatrix.right.x;
        packet.real[1] = lightMatrix.right.y;
        packet.real[2] = lightMatrix.right.z;
        packet.real[3] = specularity;
        *pDma++ = packet.qword;
        packet.real[0] = lightMatrix.up.x;
        packet.real[1] = lightMatrix.up.y;
        packet.real[2] = lightMatrix.up.z;
        packet.word[3] = fxFlags;
        *pDma++ = packet.qword;
        ltmp = *(RwUInt128 *)&lightMatrix.at;
        *pDma++ = ltmp;
        tmp1 = *(RwUInt64 *)&lightDirection.z;
        tmp = *(RwUInt64 *)&lightDirection.x;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        // the environment map's matrix with the lighting multiplier and the shininess in its rows' w, then its
        // translation and scale
        ltmp = *(RwUInt128 *)&envMatrix.right;
        *pDma++ = ltmp;
        tmp = *(RwUInt64 *)&envMatrix.up;
        tmp1 = ((RwUInt64)*(RwUInt32 *)&lightingMult << 32) | *(RwUInt32 *)&envMatrix.up.z;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;
        tmp = *(RwUInt64 *)&envMatrix.at;
        tmp1 = ((RwUInt64)*(RwUInt32 *)&shininess << 32) | *(RwUInt32 *)&envMatrix.at.z;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;
        tmp1 = *(RwUInt64 *)&envTransform[1];
        tmp = *(RwUInt64 *)&envTransform[0];
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0;
        packet.word[3] = 0x50000004;
        *pDma++ = packet.qword;
        // A+D: context 2's ALPHA_2 (Cs * 127 / 128 + Cd), CLAMP_2 and TEST_2
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x43L, ((RwUInt64)0x7F << 32) | 0x68);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x9L, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x48L, 0x50002L);
        *pDma++ = ltmp;
        _rwDMAPktPtr = pDma;
    }

    // the GIF tag
    {
        RwUInt64 tmp;
        RwUInt128 ltmp;
        RwInt32 prim;
        tmp = ((RwUInt64)0x6C0103FA << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        skyVertexAlpha = pData->matCol.alpha != 255;
        if (skyVertexAlpha | skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;
        prim = skyPrim_State | pData->primType;
        tmp = ((RwUInt64 *)&gifTag128)[0] & ~((RwUInt64)0x7FF << 47);
        tmp |= ((RwUInt64)prim & 0x7FF) << 47;
        MAKE128(ltmp, ((RwUInt64 *)&gifTag128)[1], tmp);
        gifTag128 = ltmp;
        ADD_TO_PKT(ltmp);
    }

    // the material colour
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FB << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    RwReal colScale;
    if (skyPrim_State & 0x10)
        colScale = 128.1f / (255.0f * 255.0f);
    else
        colScale = 1.0f / 255.0f;
    _rpMeshPS2AllMatColourUpload(&pData->matCol, colScale);

    // the surface properties
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FC << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    _rpMeshPS2AllSurfacePropertiesUpload(pData->surfProps, pData->spExtra);

    // the clipping information
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        RwUInt32 transType = pData->transType & 7;
        tmp = ((RwUInt64)0x6C0303FD << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        if ((skyTSClipperMode && !(transType & 4)) || (skyTLClipperMode && (transType & 4)))
        {
            transType |= 8;
            ADD_TO_PKT(skyCClipVect1);
            ADD_TO_PKT(skyCClipVect2);
        }
        else
        {
            ADD_TO_PKT(skyClipVect1);
            ADD_TO_PKT(skyClipVect2);
        }
        skyUserSwitch1 = 0;
        if (skyCullMode == 3)
            skyUserSwitch1 = 0x20;
        tmp = ((RwUInt64)skyUserSwitch2 << 32) | skyUserSwitch1;
        tmp1 = transType;
        MAKE128(ltmp, tmp, tmp1);
        ADD_TO_PKT(ltmp);
    }

    // the texture state
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp = 0;
        if (pData->texture)
        {
            tmp1 = (RwUInt64)0x50000004 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x14;
            tmp = skyTex1_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x8;
            tmp = skyClamp_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
        else
        {
            ADD_TO_PKT(ltmp);
            ADD_TO_PKT(ltmp);
            tmp1 = (RwUInt64)0x50000002 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8001;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    // the VU1 code
    pData->vu1CodeIndex = 0;
    {
        void *code = pData->matPvtData->vu1CodeArray[pData->vu1CodeIndex];
        if (skyUploadedCode != code)
        {
            RwUInt128 ltmp;
            RwUInt64 tmp = ((RwUInt64)(RwUInt32)code << 32) | 0x50000000;
            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
            skyUploadedCode = code;
        }
    }

    // end the VIF uploads
    {
        PS2AllResEntryHeader *pHeader = (PS2AllResEntryHeader *)(*pData->cacheEntryRef + 1);
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)(RwUInt32)pHeader->data << 32) | 0x50000000;
        RwUInt64 tmp1 = (((RwUInt64)pData->matPvtData->vifOffset | 0x02000000) << 32) | 0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        // the instance data is referenced by one more DMA chain: counted with interrupts off
        DI();
        pHeader->refCnt++;
        EI();
        pHeader->clrCnt++;
        if (pHeader->clrCnt == 1)
            _rwDMAAddPURef(pHeader);
    }
    return TRUE;
}

// The Sky camera plugin is registered at 0x0035B068. Its six clipping planes start at 0x60.
struct PS2CameraExtension
{
    RwUInt8 reserved0[0x60];
    RwFrustumPlane frustumPlanes[6];
};

extern RwInt32 skyCameraExt;

enum
{
    rpATOMICPRIVATEWORLDBOUNDDIRTY = 1,
    PS2_ATOMIC_CLIP = 1,
    PS2_ATOMIC_NO_CLIP = 2,
};

// The skinned vehicle setup refreshes its world sphere before selecting its VU clip mode (0x00510110).
// The function name is inferred.
void SetSkinnedAtomicClipMode(RpAtomic *atomic, RwInt32 *clipMode)
{
    *clipMode = PS2_ATOMIC_NO_CLIP;

    const RwMatrix *matrices = RpHAnimHierarchyGetMatrixArray(RpSkinAtomicGetHAnimHierarchy(atomic));
    atomic->worldBoundingSphere.center = matrices[0].pos;
    atomic->worldBoundingSphere.radius = atomic->boundingSphere.radius;

    const RwMatrix *ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
    RwV3d localCenter;
    RwV3dTransformVector(&localCenter, &atomic->boundingSphere.center, ltm);
    RwV3dAdd(&atomic->worldBoundingSphere.center, &atomic->worldBoundingSphere.center, &localCenter);
    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) & ~rpATOMICPRIVATEWORLDBOUNDDIRTY);

    const RwSphere *sphere = &atomic->worldBoundingSphere;
    const PS2CameraExtension *extension = reinterpret_cast<const PS2CameraExtension *>(
        static_cast<const RwUInt8 *>(RWSRCGLOBAL(curCamera)) + skyCameraExt);
    const RwFrustumPlane *plane = extension->frustumPlanes;
    const RwV3d &center = sphere->center;
    RwInt32 planesLeft = sizeof(extension->frustumPlanes) / sizeof(*plane);
    while (planesLeft--)
    {
        RwReal distance = RwV3dDotProduct(&center, &plane->plane.normal);
        distance -= plane->plane.distance;
        if (distance > -sphere->radius)
        {
            *clipMode = PS2_ATOMIC_CLIP;
            break;
        }
        ++plane;
    }
}

// The environment-map post-mesh callbacks (VehicleEnvMapPostMesh, BuildingDNEnvMapPostMesh) put back the GS state
// their bridges saved: TEST_1, ALPHA_1 and FOGCOL, set in Sky's shadows and sent to the GS in one A+D packet.
// Name invented.
void RestoreEnvMapGSState()
{
    skyTest_1 = gEnvMapSavedTest1;
    skyAlpha_1 = gEnvMapSavedAlpha1;
    skyFogcol = gEnvMapSavedFogCol;

    const RwInt32 numRegs = 3;
    if (_rwDMAOpenVIFPkt(0x80000000u, numRegs + 1))
    {
        RwUInt128 *pDma = _rwDMAPktPtr;
        RwUInt128 ltmp;
        MAKE128(ltmp, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(numRegs, 1, 0, 0, SCE_GIF_PACKED, 1));
        *pDma++ = ltmp;
        MAKE128(ltmp, SCE_GS_ALPHA_1, skyAlpha_1);
        *pDma++ = ltmp;
        MAKE128(ltmp, SCE_GS_TEST_1, skyTest_1);
        *pDma++ = ltmp;
        MAKE128(ltmp, SCE_GS_FOGCOL, skyFogcol);
        *pDma++ = ltmp;
        _rwDMAPktPtr = pDma;
    }
}

// The retail callback for named mesh instancing returns FALSE at 0x005090C0.
extern "C" RwBool DebugPipelineMeshInstance(rwPS2AllPipeData *, const char *)
{
    return FALSE;
}

extern "C" void _rpMeshPS2AllTex1FilterSetup(RwTextureFilterMode mode); // Updates the Sky TEX1 filter bits.

static const RwUInt32 SKY_RASTER_PIXEL_FORMAT_MASK = 0x0F00;
static const long GS_PRIM_TEXTURE_ENABLE = 0x10;
static const long GS_TEST_ALPHA_ENABLE = 0x01;
static const long GS_CLAMP_U = 0x01;
static const long GS_CLAMP_V = 0x04;

static inline RwRaster *GetVehicleTextureRaster(RwTexture *texture)
{
    RwRaster *raster = NULL;
    if (texture)
        raster = RwTextureGetRaster(texture);
    return raster;
}

static inline void SetVehicleTextureSampling(RwTexture *texture)
{
    if (texture)
    {
        _rpMeshPS2AllTex1FilterSetup(RwTextureGetFilterMode(texture));
        skyClamp_1 = 0;
        if (RwTextureGetAddressingU(texture) == rwTEXTUREADDRESSCLAMP)
            skyClamp_1 |= GS_CLAMP_U;
        if (RwTextureGetAddressingV(texture) == rwTEXTUREADDRESSCLAMP)
            skyClamp_1 |= GS_CLAMP_V;
    }
}

// The material bridge updates texture sampling and alpha test at 0x00500010. Name invented.
void SetVehiclePipelineTextureState(RwTexture *texture)
{
    if (texture)
    {
        RwRaster *raster = GetVehicleTextureRaster(texture);
        skyAlphaTex = FALSE;
        if (raster)
        {
            const RwUInt32 format = raster->cFormat & (SKY_RASTER_PIXEL_FORMAT_MASK >> 8);
            skyAlphaTex |= (format == (rwRASTERFORMAT1555 >> 8)) | (format == (rwRASTERFORMAT8888 >> 8));
        }
        if (raster)
            skyPrim_State |= GS_PRIM_TEXTURE_ENABLE;
        else
            skyPrim_State &= ~GS_PRIM_TEXTURE_ENABLE;
        SetVehicleTextureSampling(texture);
        if (skyAlphaTex)
            skyTest_1 |= GS_TEST_ALPHA_ENABLE;
        else
            skyTest_1 &= ~GS_TEST_ALPHA_ENABLE;
    }
}
