// The PS2's other vehicle pipeline (4ffce0-500700): see CarFXRenderer.h. Its names are invented; only its atomic and
// material setup are written yet, the car pipeline's (CarFXRenderer.cpp's 510250, 510300) for its own pipelines
#include "CarFXRenderer.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include "../RwStuff/PS2GSState.h"
#include <rpadc.h>
#include <rpskin.h>
#include <rphanim.h>
#include <string.h>

RxPipeline *CVehiclePipelinePS2::ObjPipeline;
RxPipeline *CVehiclePipelinePS2::MatPipeline;

static const RwUInt32 VEHICLE_PDS_PIPELINE_ID = 0x53F20084;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

extern PS2MaterialCluster D_00864640;
extern PS2MaterialCluster D_00864650;
extern PS2MaterialCluster D_00864660;
extern PS2MaterialCluster D_00864670;
extern const RwUInt32 D_008A2EC0[];
extern const RwUInt32 vu_005DA980[];
extern const RwUInt32 *D_00627320[];

static const RwUInt32 VEHICLE_MATERIAL_PIPELINE_ID = 0x53F20085;
static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;

RxPipeline *CreateVehicleMaterialPipeline()
{
    D_00627320[0] = vu_005DA980;
    D_00627320[1] = vu_005DA980;
    D_00627320[2] = vu_005DA980;

    memcpy(&D_00864640, &D_00601590, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00864640, VifUnpackCommand(VIF_UNPACK_V4_16), 1);

    memcpy(&D_00864650, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00864650, VifUnpackCommand(VIF_UNPACK_V2_16), 1);

    memcpy(&D_00864660, &D_006015B0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00864660, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED), 16);

    memcpy(&D_00864670, &D_006015C0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00864670, VifUnpackCommand(VIF_UNPACK_V4_8), 1);

    PS2PipelineRegistration registration;
    registration.pDefinition = D_008A2EC0;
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

extern RxPipeline *D_0066C74C;
extern RxPipeline *D_0066C750;
extern RxPipeline *D_0066C754;
extern RwFrame *D_0066C760;
extern RwFrame *D_0066C770;
extern PS2MaterialCluster D_00864680;
extern PS2MaterialCluster D_00864690;
extern PS2MaterialCluster D_008646A0;
extern PS2MaterialCluster D_008646B0;
extern PS2MaterialCluster D_008646C0;
extern const RwUInt32 D_008A2CE0[];
extern const RwUInt32 D_008A2D70[];
extern const RwUInt32 vu_005CE630[];
extern const RwUInt32 *D_006273F0[];

static const RwUInt32 VEHICLE_ENV_MAP_MATERIAL_ID = 0x53F20087;
static const RwUInt32 VEHICLE_SPECULAR_MATERIAL_ID = 0x53F2008B;

RxPipeline *CreateVehicleEnvMapMaterialPipelines(RxPipeline **pMaterial, RxPipeline **pSpecularMaterial)
{
    // TODO(#672) Recover the original VU program table initializer.
    D_006273F0[4] = vu_005CE630;
    D_006273F0[5] = vu_005CE630;
    D_006273F0[0] = vu_005CE630;
    D_006273F0[1] = vu_005CE630;
    D_006273F0[6] = vu_005CE630;
    D_006273F0[7] = vu_005CE630;
    D_006273F0[2] = vu_005CE630;
    D_006273F0[3] = vu_005CE630;
    D_006273F0[12] = vu_005CE630;
    D_006273F0[13] = vu_005CE630;
    D_006273F0[8] = vu_005CE630;
    D_006273F0[9] = vu_005CE630;
    D_006273F0[14] = vu_005CE630;
    D_006273F0[15] = vu_005CE630;
    D_006273F0[10] = vu_005CE630;
    D_006273F0[11] = vu_005CE630;

    memcpy(&D_00864680, &D_00601590, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00864680, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&D_00864690, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00864690, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&D_008646A0, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_008646A0, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&D_008646B0, &D_006015B0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_008646B0, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED), 16);

    memcpy(&D_008646C0, &D_006015C0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_008646C0, VifUnpackCommand(VIF_UNPACK_V4_8));

    PS2PipelineRegistration materialRegistration;
    materialRegistration.pDefinition = D_008A2CE0;
    materialRegistration.materialPipelineId = 0;
    materialRegistration.pipelineId = VEHICLE_ENV_MAP_MATERIAL_ID;
    materialRegistration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    materialRegistration.pPipeline = NULL;
    RegisterPS2Pipeline(&materialRegistration);
    RxPipeline *material = GetPS2Pipeline(VEHICLE_ENV_MAP_MATERIAL_ID);

    PS2PipelineRegistration specularRegistration;
    *pMaterial = material;
    specularRegistration.pDefinition = D_008A2D70;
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
    CreateVehicleEnvMapMaterialPipelines(&D_0066C74C, &D_0066C750);
    if (!D_0066C74C || !D_0066C750)
        return FALSE;

    D_0066C754 = CreateEnvMapAtomicPipeline(D_0066C74C);
    if (D_0066C754 == NULL)
        return FALSE;

    if (D_0066C760 == NULL)
    {
        D_0066C760 = RwFrameCreate();
        RwV3d xAxis = {1.0f, 0.0f, 0.0f};
        RwV3d yAxis = {0.0f, 1.0f, 0.0f};
        RwV3d zAxis = {0.0f, 0.0f, 1.0f};
        RwMatrix *pMatrix = RwFrameGetMatrix(D_0066C760);
        RwMatrixRotate(pMatrix, &xAxis, 33.0f, rwCOMBINEREPLACE);
        RwMatrixRotate(pMatrix, &yAxis, -33.0f, rwCOMBINEPOSTCONCAT);
        RwMatrixRotate(pMatrix, &zAxis, 66.0f, rwCOMBINEPOSTCONCAT);
        RwFrameUpdateObjects(D_0066C760);
        RwFrameGetLTM(D_0066C760);
    }

    if (D_0066C770 == NULL)
    {
        D_0066C770 = RwFrameCreate();
        RwFrameSetIdentity(D_0066C770);
        RwFrameUpdateObjects(D_0066C770);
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
            if (func_0048D6A0(pGeometry) == NULL)
            {
                if (!func_0048D520(pGeometry))
                    return NULL;
                func_0048D6A0(pGeometry);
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

extern "C" RwBool func_00393E18(rwPS2AllPipeData *pData);
extern "C" void func_00508F00();
extern "C" RwBool func_005090C0(rwPS2AllPipeData *pData, const char *pName);

// Names invented. Callbacks for the vehicle material templates at 0x008A2EC0, 0x008A2CE0 and 0x008A2D70.
RwBool VehicleMeshInstanceTest(rwPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool VehiclePostMesh(rwPS2AllPipeData *)
{
    return TRUE;
}

RwBool VehicleMeshInstance(rwPS2AllPipeData *pData, void *)
{
    func_005090C0(pData, "CVCarPipe");
    return FALSE;
}

RwBool VehicleEnvMapMeshInstanceTest(rwPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool VehicleEnvMapPostMesh(rwPS2AllPipeData *)
{
    func_00508F00();
    return TRUE;
}

RwBool VehicleEnvMapMeshInstance(rwPS2AllPipeData *pData, void *)
{
    func_005090C0(pData, "CVCarEnvMapPipe");
    return FALSE;
}

RwBool VehicleEnvMapUV2MeshInstance(rwPS2AllPipeData *pData, void *)
{
    func_005090C0(pData, "CVCarEnvMapUV2Pipe");
    return FALSE;
}

// The Sky camera plugin is registered at 0x0035B068. Its six clipping planes start at 0x60.
struct PS2CameraExtension
{
    RwUInt8 reserved0[0x60];
    RwFrustumPlane frustumPlanes[6];
};

extern RwInt32 D_0066C30C;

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
        static_cast<const RwUInt8 *>(RWSRCGLOBAL(curCamera)) + D_0066C30C);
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

// The retail callback for named mesh instancing returns FALSE at 0x005090C0.
extern "C" RwBool func_005090C0(rwPS2AllPipeData *, const char *)
{
    return FALSE;
}

extern "C" void func_0038E5F0(RwTextureFilterMode mode); // Updates the Sky TEX1 filter bits.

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
        func_0038E5F0(RwTextureGetFilterMode(texture));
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
