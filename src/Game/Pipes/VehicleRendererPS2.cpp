// The PS2's other vehicle renderer (3c8cf0-3c9000): see CarFXRenderer.h. Its functions' names are invented
#include "CarFXRenderer.h"
#include "MBR/CustomCarEnvMapPipeline.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/TxdStore.h"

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

// Real name unknown (invented): the renderer's material callback (3c8de0), not written yet
RpMaterial *VehicleRendererPS2MaterialSetupCB(RpMaterial *pMaterial, void *data);

// the textures filtered linearly, the pipeline's atomic setup, then each material's (3c8fa0)
RpAtomic *CVehicleRendererPS2::AtomicSetup(RpAtomic *pAtomic, void *data)
{
    SetFilterModeOnAtomicsTextures(pAtomic, rwFILTERLINEAR);
    CVehiclePipelinePS2::CustomPipeAtomicSetup(pAtomic);
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), VehicleRendererPS2MaterialSetupCB, NULL);
    return pAtomic;
}
