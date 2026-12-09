#include "CustomBuildingRenderer.h"
#include "MBR/CustomBuildingPipeline.h"
#include "../Core/Clock.h"
#include "../RwStuff/PipelinePlugin.h"

CCustomBuildingRenderer::CCustomBuildingRenderer()
{
}

CCustomBuildingRenderer::~CCustomBuildingRenderer()
{
}

RwBool CCustomBuildingRenderer::Initialise()
{
    if (!CCustomBuildingPipeline::CreatePipe())
        return FALSE;

    if (!CCustomBuildingDNPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

void CCustomBuildingRenderer::Shutdown()
{
    CCustomBuildingPipeline::DestroyPipe();
    CCustomBuildingDNPipeline::DestroyPipe();
}

RwBool CCustomBuildingRenderer::PluginAttach()
{
    if (!CCustomBuildingDNPipeline::ExtraVertColourPluginAttach())
        return FALSE;

    return TRUE;
}

RpAtomic *CCustomBuildingRenderer::AtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);


    // PC has no test of the geometry's prelit flags here, only the extra vertex colours
    if (CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) && pGeom->preLitLum)
        return CCustomBuildingDNPipeline::CustomPipeAtomicSetup(pAtomic);

    return CCustomBuildingPipeline::CustomPipeAtomicSetup(pAtomic);
}

// The PS2's tests the atomic's PDS pipeline for one of the building pipelines' ids (4bfff0)
RwBool CCustomBuildingRenderer::IsCBPCPipelineAttached(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline = pAtomic->pipeline;
    if (pPipeline == NULL)
        return FALSE;

    if (pPipeline->pluginId == rwID_PDSPLUGIN)
    {
        switch (pPipeline->pluginData)
        {
        case 0x53F20080:
        case 0x53F20082:
        case 0x53F2008C:
        case 0x53F2008E:
        case 0x53F20090:
            return TRUE;
        }
    }

    return FALSE;
}

// The PS2's: the material pipelines' ids, one more than their atomic pipelines' (4c0080)
RwBool CCustomBuildingRenderer::IsCBPCMaterialPipelineAttached(RpMaterial *pMaterial)
{
    RxPipeline *pPipeline = pMaterial->pipeline;
    if (pPipeline == NULL)
        return FALSE;

    if (pPipeline->pluginId == rwID_PDSPLUGIN)
    {
        switch (pPipeline->pluginData)
        {
        case 0x53F20081:
        case 0x53F20083:
        case 0x53F2008D:
        case 0x53F2008F:
        case 0x53F20091:
            return TRUE;
        }
    }

    return FALSE;
}

void CCustomBuildingRenderer::UpdateDayNightBalanceParam()
{
    float fBDN = 0.0f;
    const float minutes = CClock::GetMinutesSinceMidnight();

    // 1 is night and 0 day: night until 6:00, fading to day by 7:00, day until 20:00, fading to night by 21:00
    if (minutes < BUILDING_DN_DAWN_START)
        fBDN = 1.0f;
    else if (minutes < BUILDING_DN_DAWN_END)
        fBDN = (BUILDING_DN_DAWN_END - minutes) / BUILDING_DN_FADE_MINUTES;
    else if (minutes < BUILDING_DN_DUSK_START)
        fBDN = 0.0f;
    else if (minutes < BUILDING_DN_DUSK_END)
        fBDN = 1.0f - (BUILDING_DN_DUSK_END - minutes) / BUILDING_DN_FADE_MINUTES;
    else
        fBDN = 1.0f;

    SetDayNightBalanceParam(fBDN);
}

void CCustomBuildingRenderer::Update()
{
    UpdateDayNightBalanceParam();
    UpdateDNWorkingIndex(0);
}
