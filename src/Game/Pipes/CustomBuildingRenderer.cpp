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
// The Sky pipeline gives the atomic callback this prefix at 0x004BF7C0.
struct rwPS2AllPipeData
{
    RwUInt32 reserved0[2];
    RpAtomic *atomic;
    RpMeshHeader *meshState;
    RwMeshCache *meshCache;
    RwUInt32 pipelineFlags;
    RwUInt32 geometrySignature;
    RwReal morphScale;
    RwInt32 numMorphTargets;
    RwUInt32 reserved24;
    RwUInt8 vifFlags;
    RwUInt8 primitiveGroupSize;
    RwUInt8 modulateMaterialColour;
};

// This instance data follows RwResEntry. The signature and morph indices are read at 0x004BF940 and 0x004BF9F8.
struct BuildingMeshInstance
{
    RwUInt32 reserved0[4];
    RwUInt32 geometrySignature;
    RwUInt32 reserved14[4];
    RwInt32 startMorphTarget;
    RwInt32 endMorphTarget;
};

extern RwInt32 D_0066C30C;
extern RwInt32 D_0066C3EC;
extern RwInt32 meshCacheGeometryOffset;
extern RwUInt8 D_00667AC0;
extern "C" RwMeshCache **func_0038FD98(RwMeshCache **cache, RwInt32 numMeshes);
extern "C" const RwSphere *func_00377A48(RpAtomic *atomic);

static inline RwMeshCache **GetBuildingMeshCache(RwMeshCache **cache, RpGeometry *geometry)
{
    RwBool8 valid = FALSE;
    if (*cache && geometry->mesh->numMeshes == (*cache)->lengthOfMeshesArray)
        valid = TRUE;
    if (valid)
        return cache;
    return func_0038FD98(cache, geometry->mesh->numMeshes);
}

static inline void SetBuildingAtomicClipMode(RpAtomic *atomic, RwInt32 *clipMode)
{
    *clipMode = 2;
    const RwSphere *sphere = func_00377A48(atomic);
    // The Sky camera extension stores six clipping planes from offset 0x60 (0x004BFA98).
    const RwFrustumPlane *plane = reinterpret_cast<const RwFrustumPlane *>(
        static_cast<const RwUInt8 *>(RWSRCGLOBAL(curCamera)) + D_0066C30C + 0x60);
    RwInt32 planesLeft = 6;
    while (planesLeft--)
    {
        RwReal distance = RwV3dDotProduct(&sphere->center, &plane->plane.normal);
        distance -= plane->plane.distance;
        if (distance > -sphere->radius)
        {
            *clipMode = 1;
            break;
        }
        ++plane;
    }
}

// Building Sky atomic setup callback at 0x004BF7C0. Name inferred.
RwBool BuildingAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    RpAtomic *atomic = pData->atomic;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    pData->meshState = geometry->mesh;
    if (RpGeometryGetNumMorphTargets(geometry) != 1)
        pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)atomic + D_0066C3EC), geometry);
    else
        pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)geometry + meshCacheGeometryOffset), geometry);

    pData->numMorphTargets = RpGeometryGetNumMorphTargets(RpAtomicGetGeometry(atomic));
    if (pData->numMorphTargets > 1)
        pData->morphScale = atomic->interpolator.recipTime * atomic->interpolator.position;

    const RpGeometry *const currentGeometry = RpAtomicGetGeometry(atomic);
    const RwUInt32 geometryFlags = RpGeometryGetFlags(currentGeometry);
    if (!(geometryFlags & rpGEOMETRYNATIVE))
    {
        const RwUInt8 vertexFlags = geometryFlags & (rpGEOMETRYFLAGSMASK &
            ~(rpGEOMETRYLIGHT | rpGEOMETRYMODULATEMATERIALCOLOR));
        pData->geometrySignature = pData->meshState->serialNum | (vertexFlags << 16) |
            (static_cast<RwUInt8>(RpGeometryGetNumMorphTargets(currentGeometry)) << 24);
        pData->pipelineFlags &= ~1;
        const RwResEntry *entry = pData->meshCache->meshes[0];
        if (entry)
        {
            const BuildingMeshInstance *instance = reinterpret_cast<const BuildingMeshInstance *>(entry + 1);
            RpInterpolator *interpolator = &atomic->interpolator;
            const RwUInt32 oldSignature = instance->geometrySignature;
            const RwUInt32 signature = pData->geometrySignature;
            if (signature != oldSignature)
            {
                if (static_cast<RwUInt8>(signature >> 16) != static_cast<RwUInt8>(oldSignature >> 16) ||
                    static_cast<RwUInt8>(signature >> 24) != static_cast<RwUInt8>(oldSignature >> 24))
                    pData->pipelineFlags |= 8;
                else
                    pData->pipelineFlags |= 4;
            }

            if (currentGeometry->lockedSinceLastInst != 0)
            {
                if ((currentGeometry->lockedSinceLastInst & rpGEOMETRYLOCKPOLYGONS) != 0)
                    pData->pipelineFlags |= 8;
                else
                {
                    pData->pipelineFlags |= 2;
                    pData->pipelineFlags |= currentGeometry->lockedSinceLastInst << 3;
                }
            }

            if ((interpolator->flags & 1) &&
                (instance->endMorphTarget != interpolator->endMorphTarget ||
                 instance->startMorphTarget != interpolator->startMorphTarget))
                pData->pipelineFlags |= 4;
        }
    }

    RpAtomicGetGeometry(atomic)->lockedSinceLastInst = 0;
    atomic->interpolator.flags &= ~1;
    const RwMatrix *view = RwCameraGetViewMatrix((RwCamera *)RWSRCGLOBAL(curCamera));
    RwMatrix *ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
    RwMatrixMultiply(*matrix, ltm, view);

    RwInt32 clipMode;
    RwInt32 *pMode = &clipMode;
    SetBuildingAtomicClipMode(atomic, pMode);
    const RwUInt32 flags = pData->meshState->flags;
    const RwInt32 mode = clipMode;
    if ((flags & 1) == 1)
    {
        pData->primitiveGroupSize = 4;
        pData->vifFlags = D_00667AC0;
    }
    else if ((flags & 0xFF) == 0 || (flags & 2) == 2)
    {
        pData->primitiveGroupSize = 3;
        pData->vifFlags = D_00667AC0 | 4;
    }
    else if ((flags & 0x10) == 0x10)
    {
        pData->primitiveGroupSize = 4;
        pData->vifFlags = D_00667AC0;
    }
    else if ((flags & 8) == 8)
    {
        pData->primitiveGroupSize = 2;
        pData->vifFlags = D_00667AC0 | 0x10;
    }
    else
    {
        pData->primitiveGroupSize = 1;
        pData->vifFlags = D_00667AC0 | 0x14;
    }
    if (mode != 2)
        pData->vifFlags |= 2;

    pData->modulateMaterialColour = (RpGeometryGetFlags(RpAtomicGetGeometry(atomic)) &
        rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
    return TRUE;
}
#pragma pop

// The PS2's building pipeline's atomic and material setup are this unit's (0x4BFC20, 0x4BFCD0), as the car
// pipeline's are CarFXRenderer.cpp's

// the materials' PDS pipeline (0x66C628). Name invented
RxPipeline *CCustomBuildingPipeline::MatPipeline;

// a tristripped geometry gets its ADC flags first
RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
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
extern RxPipeline *D_0066C91C;

// The environment-map material pipeline is used when the geometry supplies normals.
RpMaterial *BuildingEnvMapMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && D_0066C91C)
    {
        pMaterial->pipeline = D_0066C91C;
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
