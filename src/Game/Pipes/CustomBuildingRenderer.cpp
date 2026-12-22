#include "CustomBuildingRenderer.h"
#include "MBR/CustomBuildingPipeline.h"
#include "../RwStuff/PS2AtomicPipeline.h"
#include "../Core/Clock.h"
#include "../Core/TimeCycle.h"
#include "../RwStuff/PipelinePlugin.h"
#include <rpadc.h>
#include <rpmatfx.h>

#pragma push
#pragma auto_inline on
// The retail callback embeds both the mesh-cache and clip-mode helpers.
#pragma inline_depth(3)
#include "MBR/PS2BuildingAtomicSetup.h"

// The basic Sky building pipeline registers this callback at 0x008A3008. Name inferred.
RwBool BuildingAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}

// The PS2's building pipeline's atomic and material setup are this unit's (0x4BFC20, 0x4BFCD0), as the car
// pipeline's are CarFXRenderer.cpp's

// the materials' PDS pipeline (0x66C628). Name invented
RxPipeline *CCustomBuildingPipeline::MatPipeline;

#pragma pop

// a tristripped geometry gets its ADC flags first
RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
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

RpMaterial *CCustomBuildingPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial)
{
    if (pMaterial && MatPipeline)
    {
        pMaterial->pipeline = MatPipeline;
        return pMaterial;
    }

    return NULL;
}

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

// Real names unknown (invented): the PS2's material callbacks AtomicSetup uses. The first material with an effect
// gives its effects (4bfd50); each material's pipeline is set up by its effects for the day and night pipeline or
// not (4bfdb0), its env map's by whether the geometry has normals
RpMaterial *CustomBuildingGetMaterialEffectsCB(RpMaterial *pMaterial, void *pData)
{
    if (RpMatFXMaterialGetEffects(pMaterial))
    {
        *(RpMatFXMaterialFlags *)pData = RpMatFXMaterialGetEffects(pMaterial);
        return NULL;
    }
    return pMaterial;
}
// whether the geometry being set up has normals (0x66C630). Name invented
bool gbCustomBuildingGeometryHasNormals;

RpMaterial *BuildingDNUVAMaterialSetPipeline(RpMaterial *pMaterial);
RpMaterial *BuildingUVAMaterialSetPipeline(RpMaterial *pMaterial);
void SetBuildingDNEnvMapTexture(RpMaterial *pMaterial, RwTexture *pTexture);
RwTexture *GetBuildingDNEnvMapTexture(RpMaterial *pMaterial);
RpMaterial *BuildingDNEnvMapMaterialSetPipeline(RpMaterial *pMaterial);
void SetBuildingEnvMapTexture(RpMaterial *pMaterial, RwTexture *pTexture);
RwTexture *GetBuildingEnvMapTexture(RpMaterial *pMaterial);
extern RxPipeline *gBuildingEnvMapMatPipeline;

// The environment-map material pipeline is used when the geometry supplies normals.
RpMaterial *BuildingEnvMapMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && gBuildingEnvMapMatPipeline)
    {
        pMaterial->pipeline = gBuildingEnvMapMatPipeline;
        return pMaterial;
    }

    return NULL;
}

RpMaterial *CustomBuildingMaterialSetupCB(RpMaterial *pMaterial, void *pData)
{
    uint8 useDayNightPipeline = (uint8)(uintptr_t)pData;

    bool hasUVTransform = RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTUVTRANSFORM;
    if (hasUVTransform)
    {
        if (useDayNightPipeline)
            BuildingDNUVAMaterialSetPipeline(pMaterial);
        else
            BuildingUVAMaterialSetPipeline(pMaterial);
    }
    else
    {
        bool hasEnvMap = RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTENVMAP;
        if (hasEnvMap)
        {
            if (useDayNightPipeline)
            {
                SetBuildingDNEnvMapTexture(pMaterial, NULL);
                if (GetBuildingDNEnvMapTexture(pMaterial) && gbCustomBuildingGeometryHasNormals)
                    BuildingDNEnvMapMaterialSetPipeline(pMaterial);
                else
                    CCustomBuildingDNPipeline::CustomPipeMaterialSetup(pMaterial);
            }
            else
            {
                SetBuildingEnvMapTexture(pMaterial, NULL);
                if (GetBuildingEnvMapTexture(pMaterial) && gbCustomBuildingGeometryHasNormals)
                    BuildingEnvMapMaterialSetPipeline(pMaterial);
                else
                    CCustomBuildingPipeline::CustomPipeMaterialSetup(pMaterial);
            }
        }
        else if (useDayNightPipeline)
            CCustomBuildingDNPipeline::CustomPipeMaterialSetup(pMaterial);
        else
            CCustomBuildingPipeline::CustomPipeMaterialSetup(pMaterial);
    }

    return pMaterial;
}

// The PS2's sets the materials' pipelines up before the atomic's (4bfef0), the day and night pipeline's for a geometry
// with extra vertex colours
RpAtomic *CCustomBuildingRenderer::AtomicSetup(RpAtomic *pAtomic)
{
    if (CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpAtomicGetGeometry(pAtomic)))
    {
        RpMatFXMaterialFlags effects = rpMATFXEFFECTNULL;
        RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
        RwUInt32 flags = RpGeometryGetFlags(pGeom);
        RpGeometryForAllMaterials(pGeom, CustomBuildingGetMaterialEffectsCB, &effects);
        gbCustomBuildingGeometryHasNormals = false;
        if (flags & rpGEOMETRYNORMALS)
            gbCustomBuildingGeometryHasNormals = true;
        RpGeometryForAllMaterials(pGeom, CustomBuildingMaterialSetupCB, (void *)TRUE);
        CCustomBuildingDNPipeline::CustomPipeAtomicSetup(pAtomic);
    }
    else
    {
        RpMatFXMaterialFlags effects = rpMATFXEFFECTNULL;
        RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
        RwUInt32 flags = RpGeometryGetFlags(pGeom);
        RpGeometryForAllMaterials(pGeom, CustomBuildingGetMaterialEffectsCB, &effects);
        gbCustomBuildingGeometryHasNormals = false;
        if (flags & rpGEOMETRYNORMALS)
            gbCustomBuildingGeometryHasNormals = true;
        RpGeometryForAllMaterials(pGeom, CustomBuildingMaterialSetupCB, (void *)FALSE);
        CCustomBuildingPipeline::CustomPipeAtomicSetup(pAtomic);
    }
    return pAtomic;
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

RwRGBA *CCustomBuildingRenderer::CreateExtraVertColourPtr(RpGeometry *pGeometry)
{
    return CCustomBuildingDNPipeline::CreateExtraVertColourPtr(pGeometry);
}

void UpdateBuildingAmbientColours();

void CCustomBuildingRenderer::Update()
{
    UpdateDayNightBalanceParam();
    UpdateBuildingAmbientColours();
}

void CCustomBuildingRenderer::UpdateDayNightBalanceParam()
{
    float fBDN = 0.0f;
    const uint32 hoursInMinutes = CClock::GetGameClockHours() * CLOCK_MINUTES_PER_HOUR;
    const uint32 minutesInCurrentHour = CClock::GetGameClockMinutes();
    const int minutesElapsed = minutesInCurrentHour + hoursInMinutes;
    const float minutes = CClock::ms_nGameClockSeconds / static_cast<float>(CLOCK_SECONDS_PER_MINUTE) + minutesElapsed;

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

extern "C" RwRGBA gBuildingAmbientColour;
extern "C" RwRGBA gBuildingDNAmbientColour;

// The PS2 sets both building pipelines' ambient RGB at 0x004C0250. Name invented.
void UpdateBuildingAmbientColours()
{
    float ambientRed = CTimeCycle::GetAmbientRed();
    float ambientGreen = CTimeCycle::GetAmbientGreen();
    float ambientBlue = CTimeCycle::GetAmbientBlue();

    // TODO(#337): recover the original expression for the unity multiplier.
    float scale = 1.0f;
    ambientRed *= scale;
    ambientGreen *= scale;
    ambientBlue *= scale;

    uint16 red = static_cast<uint16>(255.0f * ambientRed);
    uint16 green = static_cast<uint16>(255.0f * ambientGreen);
    uint16 blue = static_cast<uint16>(255.0f * ambientBlue);

    if (red > 255)
        red = 255;
    if (green > 255)
        green = 255;
    if (blue > 255)
        blue = 255;

    gBuildingAmbientColour.red = red;
    gBuildingDNAmbientColour.red = red;
    gBuildingAmbientColour.green = green;
    gBuildingDNAmbientColour.green = green;
    gBuildingAmbientColour.blue = blue;
    gBuildingDNAmbientColour.blue = blue;
}
