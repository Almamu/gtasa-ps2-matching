// The PS2's other vehicle renderer (3c8cf0-3c9000): see CarFXRenderer.h. Its functions' names are invented
#include "CarFXRenderer.h"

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
