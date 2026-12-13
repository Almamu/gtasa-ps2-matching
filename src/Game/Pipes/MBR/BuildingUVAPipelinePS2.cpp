#include <rpworld.h>

struct RxPS2AllPipeData;

extern "C" RwBool func_00393E18(RxPS2AllPipeData *pData);
extern "C" void func_005090C0(RxPS2AllPipeData *pData, const RwChar *pPipelineName);

extern RxPipeline *D_0066CB40;
extern RxPipeline *D_0066CB48;

// The callback and material setup names in this file are invented.
// The day/night UV pipeline registers these callbacks at 0x8A3350, 0x8A3358 and 0x8A3360.
RwBool BuildingDNUVAInstanceTest(RxPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool BuildingDNUVAInstance(RxPS2AllPipeData *pData)
{
    func_005090C0(pData, "CVBuildingDNUVAPipe");
    return FALSE;
}

RwBool BuildingDNUVAPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

// CustomBuildingMaterialSetupCB uses this for UV-animated materials without extra vertex colours
// (0x4BFDF8). The pipeline identifies itself as CVBuildingUVAPipe (0x58AEC0).
RpMaterial *BuildingUVAMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && D_0066CB48)
    {
        pMaterial->pipeline = D_0066CB48;
        return pMaterial;
    }

    return NULL;
}

// The UV pipeline registers the corresponding callbacks at 0x8A32A0, 0x8A32A8 and 0x8A32B0.
RwBool BuildingUVAInstanceTest(RxPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool BuildingUVAInstance(RxPS2AllPipeData *pData)
{
    func_005090C0(pData, "CVBuildingUVAPipe");
    return FALSE;
}

RwBool BuildingUVAPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

// This material setup is used for UV animation with extra vertex colours (0x4BFDE4).
RpMaterial *BuildingDNUVAMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && D_0066CB40)
    {
        pMaterial->pipeline = D_0066CB40;
        return pMaterial;
    }

    return NULL;
}

#pragma push
#pragma auto_inline on
// These callbacks embed the shared mesh-cache and clip-mode helpers.
#pragma inline_depth(3)
#include "PS2BuildingAtomicSetup.h"

// Registered by the INIT pipeline definition at 0x008A3378. Name inferred.
RwBool BuildingDayNightUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}

// Registered by the INIT pipeline definition at 0x008A32C8. Name inferred.
RwBool BuildingUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}
#pragma pop
