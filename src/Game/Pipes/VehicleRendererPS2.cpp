// The PS2's other vehicle renderer (3c8cf0-3c9000): see CarFXRenderer.h. Its functions' names are invented
#include "CarFXRenderer.h"
#include "MBR/CustomCarEnvMapPipeline.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/TxdStore.h"
#include <rpmatfx.h>
#include <string.h>

RwBool CreateVehicleEnvMapPipeline();  // 0x0089D430, name invented

// the vehicles' dirt texture, which CFileLoader's overlay loads and the car pipeline (VehiclePipelinePS2.cpp) draws
// with (0x66C4D8, name inferred), and the dirt level CVehicle::Render stores for it (0x66C4DC): this file's .sbss
RwTexture *gDirtTexture;
UInt8 CCarFXRenderer::ms_nDirtLevel;

RwBool CVehicleRendererPS2::Initialise()
{
    if (!CreateVehicleEnvMapPipeline())
        return FALSE;

    if (!CVehiclePipelinePS2::CreatePipe())
        return FALSE;

    return TRUE;
}

// The PS2's CCarFXRenderer::RegisterPlugins is this unit's (3c8cf0, which PluginAttach calls at 246660 between
// CCustomBuildingRenderer::PluginAttach and BreakablePluginAttach): it registers the env map plugins (508120)
RwBool CCarFXRenderer::RegisterPlugins()
{
    if (!CCustomCarEnvMapPipeline::RegisterPlugin())
        return FALSE;

    return TRUE;
}

// 3c8d10, which CGame's frame calls (246c90)
void CCarFXRenderer::PreRenderUpdate()
{
    CCustomCarEnvMapPipeline::PreRenderUpdate();
}

// tests the atomic's PDS pipeline for the renderer's two pipeline ids (3c8d20)
RwBool CVehicleRendererPS2::IsPipelineAttached(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline = pAtomic->pipeline;
    if (pPipeline == NULL)
        return FALSE;

    if (pPipeline->pluginId == rwID_PDSPLUGIN)
    {
        switch (pPipeline->pluginData)
        {
        case 0x53F20084:
        case 0x53F20086:
            return TRUE;
        }
    }

    return FALSE;
}

// The PS2 loads the carfx1 texture from the particle dictionary (0x003C8D90). Names invented.
static RwTexture *gVehicleFxTexture;

RwBool InitialiseVehicleRendererPS2Texture()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    RwTexture *pTexture = RwTextureRead("carfx1", NULL);

    CTxdStore::PopCurrentTxd();
    gVehicleFxTexture = pTexture;
    return TRUE;
}

// Wrapper names inferred from the calls at 0x003C8FF0 and 0x003C9000.
void SetVehicleEnvironmentTexture(RpMaterial *pMaterial, RwTexture *pTexture);
void SetVehicleSpecularTexture(RpMaterial *pMaterial, RwTexture *pTexture);
RpMaterial *SetVehicleEnvMapMaterialPipeline(RpMaterial *pMaterial);

// Real name unknown (invented): the PS2 vehicle renderer's material callback (0x003C8DE0).
RpMaterial *VehicleRendererPS2MaterialSetupCB(RpMaterial *pMaterial, void *data)
{
    if (RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTENVMAP)
    {
        SetVehicleEnvironmentTexture(pMaterial, NULL);
        SetVehicleSpecularTexture(pMaterial, NULL);
        if (!SetVehicleEnvMapMaterialPipeline(pMaterial))
            CVehiclePipelinePS2::CustomPipeMaterialSetup(pMaterial);

        if (pMaterial->texture &&
            (!strncmp("remap", pMaterial->texture->name, 5) || pMaterial->texture->name[0] == '#'))
            pMaterial->texture->name[0] = '#';
    }
    else
    {
        // The PS2 checks the four paint marker colours before setting up the material (0x003C8E78).
        if ((pMaterial->color.red == 60 && pMaterial->color.green == 255 && pMaterial->color.blue == 0) ||
            (pMaterial->color.red == 255 && pMaterial->color.green == 0 && pMaterial->color.blue == 175) ||
            (pMaterial->color.red == 0 && pMaterial->color.green == 255 && pMaterial->color.blue == 255) ||
            (pMaterial->color.red == 255 && pMaterial->color.green == 0 && pMaterial->color.blue == 255))
            SetDefaultMaterialPipeline(pMaterial);

        if (pMaterial->texture &&
            (!strncmp("remap", pMaterial->texture->name, 5) || pMaterial->texture->name[0] == '#'))
        {
            pMaterial->texture->name[0] = '#';
            SetDefaultMaterialPipeline(pMaterial);
        }

        CVehiclePipelinePS2::CustomPipeMaterialSetup(pMaterial);
    }

    return pMaterial;
}

// the textures filtered linearly, the pipeline's atomic setup, then each material's (3c8fa0)
RpAtomic *CVehicleRendererPS2::AtomicSetup(RpAtomic *pAtomic, void *data)
{
    SetFilterModeOnAtomicsTextures(pAtomic, rwFILTERLINEAR);
    CVehiclePipelinePS2::CustomPipeAtomicSetup(pAtomic);
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), VehicleRendererPS2MaterialSetupCB, NULL);
    return pAtomic;
}

void SetVehicleEnvironmentTexture(RpMaterial *pMaterial, RwTexture *pTexture)
{
    CCustomCarEnvMapPipeline::SetFxEnvTexture(pMaterial, pTexture);
}

void SetVehicleSpecularTexture(RpMaterial *pMaterial, RwTexture *pTexture)
{
    CCustomCarEnvMapPipeline::SetFxSpecTexture(pMaterial, pTexture);
}
