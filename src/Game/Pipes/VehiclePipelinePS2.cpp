// The PS2's other vehicle pipeline (4ffce0-500700): see CarFXRenderer.h. Its names are invented; only its atomic and
// material setup are written yet, the car pipeline's (CarFXRenderer.cpp's 510250, 510300) for its own pipelines
#include "CarFXRenderer.h"
#include <rpadc.h>

RxPipeline *CVehiclePipelinePS2::ObjPipeline;
RxPipeline *CVehiclePipelinePS2::MatPipeline;

struct rwPS2AllPipeData;
typedef RwBool (*PS2AtomicSetupCallback)(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

struct PS2AtomicPipelineDefinition
{
    RwUInt32 pluginId;
    RwUInt32 pipelineId;
    PS2AtomicSetupCallback setup;
    PS2AtomicSetupCallback finalize;
    RxPipeline *pMaterialPipeline;
};

struct PS2PipelineRegistration
{
    const PS2AtomicPipelineDefinition *pDefinition;
    RwUInt32 materialPipelineId;
    RwUInt32 pipelineId;
    RwUInt32 definitionType;
    RxPipeline *pPipeline;
};

static const RwUInt32 VEHICLE_PDS_PIPELINE_ID = 0x53F20084;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

RxPipeline *CreateVehicleMaterialPipeline();  // 0x0089D640, name invented
extern "C" RwBool RxPS2AllDefaultAtomicSetup(rwPS2AllPipeData *pData,
    RwMatrix **ppViewMatrix);  // 0x00392368, name invented
extern "C" PS2PipelineRegistration *RegisterPS2Pipeline(PS2PipelineRegistration *pRegistration);  // 0x003C1838, name invented
extern "C" RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);  // 0x003C1888, name invented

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
