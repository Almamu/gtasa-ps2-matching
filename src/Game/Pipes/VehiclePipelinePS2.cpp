// The PS2's other vehicle pipeline (4ffce0-500700): see CarFXRenderer.h. Its names are invented; only its atomic and
// material setup are written yet, the car pipeline's (CarFXRenderer.cpp's 510250, 510300) for its own pipelines
#include "CarFXRenderer.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include <rpadc.h>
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
extern "C" void func_0089D100(RxPipeline **pMaterial, RxPipeline **pSpecularMaterial);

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
    func_0089D100(&D_0066C74C, &D_0066C750);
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
