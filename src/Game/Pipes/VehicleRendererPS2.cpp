// The PS2's other vehicle renderer (3c8cf0-3c9000): see CarFXRenderer.h. Its functions' names are invented
#include "CarFXRenderer.h"
#include "MBR/CustomCarEnvMapPipeline.h"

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
