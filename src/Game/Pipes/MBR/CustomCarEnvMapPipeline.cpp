#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../PS2VertexADC.h"
#include "../../Maths/Vector.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../../RenderWare/plugin/matfx/effectPipes.h"
#include <math.h>
#include <string.h>
// the original's file works out Camera.h's constants at startup (8507e0, PC #383)
#include "../../Core/Camera.h"
#include "../../Effects/fx.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/clouds.h"
#include "../../RwStuff/lights.h"


#include "../../RwStuff/VisibilityPlugins.h"

// The numbers left bare in this file (PC #4452) are Android's literals too, or PC's own Direct3D values: the specular
// light's colours and range, the lighting and shininess scales (1.85f, 24.0f, 100.0f, clamped to 255), the texture
// matrices' 4 x 4 identity, the vertex declaration's 5 elements and the texture factor's full alpha

// name ours, not the original's (unconfirmed): a material's slot in the specular map plugin (the env map plugin's
// ENVMAPPIPEDATAPTRPTR is CustomCarEnvMapPipeline.h's)
#define SPECMAPPIPEDATAPTRPTR(_material) \
    ((CustomSpecMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_specularMapPluginOffset))
// the specular map plugin's data itself, as ENVMAPPIPEDATAPTR is the env map plugin's
#define SPECMAPPIPEDATAPTR(_material) (*SPECMAPPIPEDATAPTRPTR(_material))

int32 CCustomCarEnvMapPipeline::ms_envMapPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_envMapAtmPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_specularMapPluginOffset = -1;
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult = 1.0f;
CustomSpecMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gSpecMapPipeMatDataPool;
CustomEnvMapPipeAtomicDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeAtmDataPool;
CustomEnvMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeMatDataPool;
RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;
CustomEnvMapPipeMaterialData CCustomCarEnvMapPipeline::fakeEnvMapPipeMatData;
// (the PC's specularLight, a D3DLIGHT9, is gone: Direct3D only)

// The car environment-map callback reuses the camera-space light data (0x00506C08).
struct EnvMapCameraData
{
    RwMatrix inverseMatrix;
    RwV3d lightDirection;
};

static EnvMapCameraData envMapCamera;  // 0x008646E0, inferred name
static RwMatrix invEnvMapMatrix1;  // 0x864730: the two frames' LTMs, inverted
static RwMatrix invEnvMapMatrix2;  // 0x864770
// the frames CreateVehicleEnvMapPipeline (init overlay) makes: one turned by 33, -33 and 66 degrees, one identity
// (0x66C760, 0x66C770; names invented)
extern RwFrame *gEnvMapFrame1;
extern RwFrame *gEnvMapFrame2;

void CCustomCarEnvMapPipeline::PreRenderUpdate()
{
    RwMatrixInvert(&envMapCamera.inverseMatrix, RwFrameGetLTM(RwCameraGetFrame((RwCamera *)RWSRCGLOBAL(curCamera))));

    RwV3d *direction = &envMapCamera.lightDirection;
    const RwV3d at = RwFrameGetMatrix(RpLightGetFrame(pDirect))->at;
    RwV3dTransformVector(direction, &at, &envMapCamera.inverseMatrix);
    RwV3dNormalize(direction, direction);

    RwMatrixInvert(&invEnvMapMatrix1, RwFrameGetLTM(gEnvMapFrame1));
    RwMatrixInvert(&invEnvMapMatrix2, RwFrameGetLTM(gEnvMapFrame2));
}

static RwFrame *cachedEnvMapFrame;
static const void *cachedModel;
static RwUInt16 cachedRenderFrame;
static RwMatrix cachedEnvMapMatrix;

// The cache key uses the clump when present and the atomic otherwise (0x00506580).
// GetEnvMapMatrix is an inferred name.
RwFrame *GetEnvMapMatrix(const RxPS2AllPipeData *pipeData, RwFrame *envMapFrame,
                        const RwMatrix *inverseEnvMapMatrix, RwMatrix *matrix)
{
    void *model = pipeData->sourceObject;
    const RpAtomic *atomic = static_cast<const RpAtomic *>(model);
    const RwUInt16 renderFrame = RWSRCGLOBAL(renderFrame);
    RpClump *clump = RpAtomicGetClump(atomic);
    if (clump)
        model = clump;

    if (model != cachedModel || envMapFrame != cachedEnvMapFrame || renderFrame != cachedRenderFrame)
    {
        RwMatrix *modelMatrix;
        if (clump)
            modelMatrix = RwFrameGetLTM(RpClumpGetFrame(clump));
        else
            modelMatrix = RwFrameGetLTM(RpAtomicGetFrame(atomic));
        RwMatrixMultiply(&cachedEnvMapMatrix, modelMatrix, inverseEnvMapMatrix);
        if (clump)
            cachedModel = clump;
        else
            cachedModel = model;
        cachedRenderFrame = renderFrame;
        cachedEnvMapFrame = envMapFrame;
    }
    RwMatrixCopy(matrix, &cachedEnvMapMatrix);
    return envMapFrame;
}

static float cachedMapOffsetU;
static float cachedMapOffsetV;
static float cachedMapPositionX;
static float cachedMapPositionY;
static const void *cachedMapAtomic;
static RwUInt16 cachedMapRenderFrame;
static CustomEnvMapPipeMaterialData *cachedMapMaterial;

// The environment map alternates the direction of each repeat (0x005067D0).
static inline float GetMirroredCoordinate(float coordinate, float spacing, bool mirrored)
{
    if (mirrored)
        return CMaths::Abs((spacing * static_cast<int>(coordinate / spacing) - coordinate) / spacing);
    else
        return 1.0f - CMaths::Abs((spacing * static_cast<int>(coordinate / spacing) - coordinate) / spacing);
}

// GetEnvMapTranslation is an inferred name.
RwBool GetEnvMapTranslation(const RxPS2AllPipeData *pipeData, const RwMatrix *matrix,
                           CustomEnvMapPipeMaterialData *material, CustomEnvMapPipeAtomicData *atomicData,
                           RwV2d *result)
{
    float offsetU = atomicData->fOffsetU;
    void *atomic = pipeData->sourceObject;
    const float spacingX = 50.0f * material->GetfEnvTransSclX();
    const float spacingY = 50.0f * material->GetfEnvTransSclY();
    const RwUInt32 renderFrame = RWSRCGLOBAL(renderFrame);
    float offsetV;
    if (cachedMapRenderFrame == renderFrame && cachedMapAtomic == atomic && cachedMapMaterial == material)
    {
        atomicData->fOffsetU = offsetU = cachedMapOffsetU;
        offsetV = cachedMapOffsetV;
        atomicData->fPrevMapPosX = cachedMapPositionX;
        atomicData->fPrevMapPosY = cachedMapPositionY;
        material->nCurrentRenderFrame = renderFrame;
    }
    else
    {
        material->nCurrentRenderFrame = renderFrame;
        cachedMapRenderFrame = renderFrame;
        cachedMapAtomic = atomic;
        cachedMapMaterial = material;

        const float x = matrix->pos.x;
        const float y = matrix->pos.y;
        const int tileX = static_cast<int>(x / spacingX);
        const int tileY = static_cast<int>(y / spacingY);
        const float xPhase = GetMirroredCoordinate(x, spacingX, (tileX & 1) != 0);
        const float yPhase = GetMirroredCoordinate(y, spacingY, (tileY & 1) != 0);
        const float phase = xPhase + yPhase;
        const float previousX = atomicData->fPrevMapPosX;
        const float previousY = atomicData->fPrevMapPosY;
        const int previousTileX = static_cast<int>(previousX / spacingX);
        const int previousTileY = static_cast<int>(previousY / spacingY);
        const float previousXPhase = GetMirroredCoordinate(previousX, spacingX, (previousTileX & 1) != 0);
        const float previousYPhase = GetMirroredCoordinate(previousY, spacingY, (previousTileY & 1) != 0);
        const float previousPhase = previousXPhase + previousYPhase;

        CVector move(x - previousX, y - previousY, 0.0f);
        bool movingBackwards = false;
        if (!(move.MagnitudeSqr() <= 0.0f))
        {
            CVector up = matrix->up;
            move.Normalise();
            up.Normalise();
            if (DotProduct(move, up) < 0.0f)
                movingBackwards = true;
        }

        if (movingBackwards)
        {
            offsetU -= CMaths::Abs(previousPhase - phase);
            if (offsetU < 0.0f)
                offsetU += 1.0f;
        }
        else
        {
            offsetU += CMaths::Abs(previousPhase - phase);
            if (!(offsetU < 1.0f))
                offsetU -= 1.0f;
        }
        atomicData->fOffsetU = offsetU;
        cachedMapOffsetU = offsetU;
        atomicData->fPrevMapPosX = x;
        cachedMapPositionX = x;
        atomicData->fPrevMapPosY = y;
        cachedMapPositionY = y;

        const CVector at = matrix->at;
        offsetV = at.x + at.y;
        offsetV = CMaths::Min(offsetV, 0.1f);
        offsetV = CMaths::Max(offsetV, 0.0f);
        if (at.z < 0.0f)
            offsetV = 1.0f - offsetV;
        cachedMapOffsetV = offsetV;
    }
    result->x = offsetU;
    result->y = offsetV;
    return TRUE;
}

static RpAtomic *cachedLightAtomic;
static RwUInt16 cachedLightRenderFrame;
static RwMatrix cachedCameraSpaceMatrix;
static RwV3d cachedLightDirection;

// The PS2 caches the camera-space transform and light direction for each atomic and render frame.
// GetCameraSpaceEnvMapLighting is an inferred name.
RwBool GetCameraSpaceEnvMapLighting(const RxPS2AllPipeData *pipeData, RwMatrix *matrix, RwV4d *direction)
{
    RpAtomic *atomic = static_cast<RpAtomic *>(pipeData->sourceObject);
    const RwUInt32 renderFrame = RWSRCGLOBAL(renderFrame);
    if (atomic != cachedLightAtomic || renderFrame != cachedLightRenderFrame)
    {
        cachedLightRenderFrame = renderFrame;
        cachedLightAtomic = atomic;
        const RwV3d *lightDirection = &envMapCamera.lightDirection;
        cachedLightDirection = *lightDirection;
        RwMatrixMultiply(&cachedCameraSpaceMatrix, RwFrameGetLTM(RpAtomicGetFrame(atomic)), &envMapCamera.inverseMatrix);
    }

    direction->x = cachedLightDirection.x;
    direction->y = cachedLightDirection.y;
    direction->z = cachedLightDirection.z;
    direction->w = 0.0f;
    RwMatrixCopy(matrix, &cachedCameraSpaceMatrix);
    return TRUE;
}

CCustomCarEnvMapPipeline::CCustomCarEnvMapPipeline()
{
}

CCustomCarEnvMapPipeline::~CCustomCarEnvMapPipeline()
{
}

// (CustomPipeMaterialSetup and CustomPipeAtomicSetup are the PS2's own, in CarFXRenderer.cpp's unit with the rest of
// its pipeline code (0x510250, 0x510300): PC's set the material's car FX passes up and the atomic's Direct3D pipeline)

// (the PC's Direct3D pipeline is gone: its instance and render callbacks, CreateCustomD3D9ObjPipe, CreatePipe (the
// PS2's builds its own pipeline), CClouds::RenderHorizon's specular light and IsEnvirinmentMappingSupprted's caps test)

void CCustomCarEnvMapPipeline::DestroyPipe()
{
    delete m_gEnvMapPipeMatDataPool;
    m_gEnvMapPipeMatDataPool = NULL;

    delete m_gEnvMapPipeAtmDataPool;
    m_gEnvMapPipeAtmDataPool = NULL;

    delete m_gSpecMapPipeMatDataPool;
    m_gSpecMapPipeMatDataPool = NULL;

    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

// the material's MatFX environment map texture (its second pass's): inline on the PS2
static inline RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    rpMatFXMaterialData *pMaterialData = *MATFXMATERIALGETDATA(pMaterial);

    RwTexture *envTexture = pMaterialData->data[rpSECONDPASS].data.envMap.texture;
    return envTexture;
}

// PC sets the addressing before the filter mode, where Android sets the filter mode first
void CCustomCarEnvMapPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    // The arm order is the original's: libGTASA's rows have the test on 809, the GetFXMatEnvTexture arm straight after
    // it (810-820) and `pData->pEnvTexture = fxTexture;` on 825. (spl3, 2026-11-19) r15c gives the same code and DWARF
    // for either arm order, with or without the `== true`, so only that line order tells (Android's `if (fxTexture)`
    // first came from its own text, before wave 23 copied ours).
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH PC #1691).
    // The PS2 inlines GetFXMatEnvTexture (507cb8) and tests pData again before the Delete, the test's false arm going
    // on to the texture's setup (507d48)
    if (!fxTexture)
    {
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

        if ((pData->pEnvTexture == NULL || pData->GetfShininess() == 0.0f) && pData)
        {
            m_gEnvMapPipeMatDataPool->Delete(pData);
            CustomEnvMapPipeMaterialData **ppData = ENVMAPPIPEDATAPTRPTR(pMaterial);
            *ppData = &fakeEnvMapPipeMatData;
            pData = *ppData;
        }
    }
    else
    {
        pData->pEnvTexture = fxTexture;
    }

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomCarEnvMapPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomCarEnvMapPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomCarEnvMapPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

// Materials with the default settings share fakeEnvMapPipeMatData: one about to change gets its own copy from the pool
// first (and keeps the shared one if the pool is full)
CustomEnvMapPipeMaterialData *
CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData **ppData)
{
    CustomEnvMapPipeMaterialData *pData = *ppData;

    if (pData == &fakeEnvMapPipeMatData)
    {
        // stored and tested through ppData: the callers that inline this test New's result in eax, then copy it
        *ppData = m_gEnvMapPipeMatDataPool->New();
        // PC returns early here, where Android's copies only if (pData)
        pData = *ppData;
        if (!pData)
            return NULL;
        memcpy(pData, &fakeEnvMapPipeMatData, sizeof(CustomEnvMapPipeMaterialData));  // memcpy on the PS2 (5080e8)
    }

    return pData;
}

float CCustomCarEnvMapPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

static inline void RetainSpecularTexture(CustomSpecMapPipeMaterialData *pData, RwTexture *pTexture)
{
    if (pTexture)
    {
        pData->pSpecularTexture = pTexture;
        RwTextureAddRef(pData->pSpecularTexture);
    }
}

void CCustomCarEnvMapPipeline::SetFxSpecTexture(RpMaterial *pMaterial, RwTexture *customTexture)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return;

    if (customTexture)
    {
        if (pData->pSpecularTexture)
        {
            RwTextureDestroy(pData->pSpecularTexture);
            pData->pSpecularTexture = NULL;
        }

        RetainSpecularTexture(pData, customTexture);
    }

    RwTexture *pSpecTexture = pData->pSpecularTexture;
    if (pSpecTexture)
    {
        RwTextureSetAddressing(pSpecTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pSpecTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxSpecTexture(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pSpecularTexture;
}

void CCustomCarEnvMapPipeline::SetFxSpecSpecularity(RpMaterial *pMaterial, float specularity)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (pData)
        pData->fSpecularity = specularity;
}

float CCustomCarEnvMapPipeline::GetFxSpecSpecularity(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->fSpecularity;
}

extern RxPipeline *gVehicleEnvMapMatPipeline;
extern RxPipeline *gVehicleEnvMapUV2MatPipeline;

static inline RwTexture *GetEnvironmentTexture(CustomEnvMapPipeMaterialData *envData)
{
    if (!envData)
        return NULL;
    return envData->pEnvTexture;
}

static inline RwTexture *GetSpecularTexture(CustomSpecMapPipeMaterialData *specData)
{
    if (!specData)
        return NULL;
    return specData->pSpecularTexture;
}

// The effect flags select the vehicle material pipeline at 0x00508020. The function name is inferred.
RpMaterial *SetVehicleEnvMapMaterialPipeline(RpMaterial *material)
{
    CustomEnvMapPipeMaterialData *envData = ENVMAPPIPEDATAPTR(material);
    RwUInt32 passes = 0;
    const float shininess = envData ? envData->GetfShininess() : 0.0f;
    if (shininess != 0.0f && GetEnvironmentTexture(envData))
    {
        const RwBool usesEnvMap2 = GetEnvironmentTexture(envData)->name[0] == 'x';
        if (usesEnvMap2)
            passes |= CARFX_ENVMAP2_PASS_BIT;
        else
            passes |= CARFX_ENVMAP1_PASS_BIT;
    }

    CustomSpecMapPipeMaterialData *specData = SPECMAPPIPEDATAPTR(material);
    const float specularity = specData ? specData->fSpecularity : 0.0f;
    if (specularity != 0.0f && GetSpecularTexture(specData))
        passes |= CARFX_SPECMAP_PASS_BIT;

    RwUInt32 flags = CARFX_GET_PASS_CFG(material);
    flags &= ~CARFX_PASS_BITS;
    flags |= passes;
    CARFX_SET_PASS_CFG(material, flags);
    if (!passes)
        return NULL;

    if (material && gVehicleEnvMapMatPipeline && gVehicleEnvMapUV2MatPipeline)
    {
        if (passes & CARFX_ENVMAP2_PASS_BIT)
        {
            material->pipeline = gVehicleEnvMapUV2MatPipeline;
            return material;
        }
        else
        {
            material->pipeline = gVehicleEnvMapMatPipeline;
            return material;
        }
    }
    return NULL;
}

// inline on the PS2: RegisterPlugin (508120) stores the fake data's defaults itself, and there's no copy of its own
inline void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData *pData)
{
    pData->SetfEnvScaleX(1.0f);
    pData->SetfEnvScaleY(1.0f);
    pData->SetfEnvTransSclX(1.0f);
    pData->SetfEnvTransSclY(1.0f);
    pData->SetfShininess(1.0f);
    pData->pEnvTexture = NULL;
    pData->nCurrentRenderFrame = 0;
}

RwBool CCustomCarEnvMapPipeline::RegisterPlugin()
{
    ms_envMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomEnvMapPipeMaterialData *), rwID_CUSTOMENVMAPMATPLUGIN,
                                 pluginEnvMatConstructorCB, pluginEnvMatDestructorCB, pluginEnvMatCopyConstructorCB);
    if (ms_envMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMENVMAPMATPLUGIN, pluginEnvMatStreamReadCB, pluginEnvMatStreamWriteCB,
                                       pluginEnvMatStreamGetSizeCB) < 0)
    {
        ms_envMapPluginOffset = -1;
        return FALSE;
    }

    SetCustomEnvMapPipeMaterialDataDefaults(&fakeEnvMapPipeMatData);

    ms_envMapAtmPluginOffset =
        RpAtomicRegisterPlugin(sizeof(CustomEnvMapPipeAtomicData *), rwID_CUSTOMENVMAPATMPLUGIN,
                               pluginEnvAtmConstructorCB, pluginEnvAtmDestructorCB, pluginEnvAtmCopyConstructorCB);
    if (ms_envMapAtmPluginOffset < 0)
        return FALSE;

    ms_specularMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomSpecMapPipeMaterialData *), rwID_CUSTOMSPECMAPMATPLUGIN,
                                 pluginSpecMatConstructorCB, pluginSpecMatDestructorCB, pluginSpecMatCopyConstructorCB);
    if (ms_specularMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMSPECMAPMATPLUGIN, pluginSpecMatStreamReadCB, pluginSpecMatStreamWriteCB,
                                       pluginSpecMatStreamGetSizeCB) < 0)
    {
        ms_specularMapPluginOffset = -1;
        return FALSE;
    }

    return TRUE;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    *ppData = &fakeEnvMapPipeMatData;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;

    // a return of its own for the fake data on the PS2 (5082f0)
    if (pData == &fakeEnvMapPipeMatData)
        return object;

    if (pData)
    {
        m_gEnvMapPipeMatDataPool->Delete(pData);
        *ppData = NULL;
    }

    return object;
}

// Android's pointer locals, with an early return on a NULL source and New()'s result in a local of its own (colour,
// 2026-11-13). The local keeps pDstData's priority down (22-24 against 42 with New() assigned to pDstData), so pDstData
// is coloured after the parameters and its edi preference keeps them out of edi (the original pushes edi only round
// the memcpy); the early return's dstObject reference raises dstObject to offsetInObject's 30, and with the pointer
// locals dstObject's order wins the tie, so it takes ebx and offsetInObject ebp.
void *CCustomCarEnvMapPipeline::pluginEnvMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppSrcData = (CustomEnvMapPipeMaterialData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeMaterialData **ppDstData = (CustomEnvMapPipeMaterialData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeMaterialData *pSrcData = *ppSrcData;
    CustomEnvMapPipeMaterialData *pDstData = *ppDstData;

    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        // the new slot read back from the plugin's, and no stand-in when the pool is full (the PS2's, 508394)
        *ppDstData = m_gEnvMapPipeMatDataPool->New();
        pDstData = *ppDstData;
        if (!pDstData)
            return dstObject;
    }

    // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
    memcpy(pDstData, pSrcData, sizeInObject);
    return dstObject;
}

inline void CopyCustomEnvMapPipeMaterialDataDiskToMem(CustomEnvMapPipeMaterialDiskData *pDiskData,
                                                      CustomEnvMapPipeMaterialData *pMemData)
{
    pMemData->SetfEnvScaleX(pDiskData->fEnvScaleX);
    pMemData->SetfEnvScaleY(pDiskData->fEnvScaleY);
    pMemData->SetfEnvTransSclX(pDiskData->fEnvTransSclX);
    pMemData->SetfEnvTransSclY(pDiskData->fEnvTransSclY);
    pMemData->SetfShininess(pDiskData->fShininess);
    pMemData->pEnvTexture = pDiskData->pEnvTexture;
    pMemData->nCurrentRenderFrame = 0;
}

inline void CopyCustomEnvMapPipeMaterialDataMemToDisk(CustomEnvMapPipeMaterialData *pMemData,
                                                      CustomEnvMapPipeMaterialDiskData *pDiskData)
{
    pDiskData->fEnvScaleX = pMemData->GetfEnvScaleX();
    pDiskData->fEnvScaleY = pMemData->GetfEnvScaleY();
    pDiskData->fEnvTransSclX = pMemData->GetfEnvTransSclX();
    pDiskData->fEnvTransSclY = pMemData->GetfEnvTransSclY();
    pDiskData->fShininess = pMemData->GetfShininess();
    pDiskData->pEnvTexture = pMemData->pEnvTexture;
}


// Android's text, without its tempDiskData.pEnvTexture = NULL before the read
RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamReadCB(RwStream *stream, RwInt32 binaryLength, void *object,
                                                             RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialDiskData tempDiskData;

    RwStreamRead(stream, &tempDiskData, binaryLength);

    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);

    CustomEnvMapPipeMaterialData tempData;
    CopyCustomEnvMapPipeMaterialDataDiskToMem(&tempDiskData, &tempData);

    if (IsCustomEnvMapPipeMaterialDataDefault(&tempData))
    {
        *ppData = &fakeEnvMapPipeMatData;
    }
    else
    {
        // the new slot read back from the plugin's and the data copied with memcpy (the PS2's, 5084f8)
        *ppData = m_gEnvMapPipeMatDataPool->New();
        if (*ppData == NULL)
        {
            *ppData = &fakeEnvMapPipeMatData;
            return stream;
        }
        memcpy(*ppData, &tempData, sizeof(CustomEnvMapPipeMaterialData));
    }

    return stream;
}

// (solo19, 2026-11-14) Two copies of the write, the second reached only when pData is NULL: cl knows pData is 0 there,
// pushes the 0 itself, and cross-jumps the two copies from the call on, which is the original's `push eax; jmp; push 0`
// round one call and one `add esp, 14h`. The original's line table says the same: RwStreamWrite (1229:3) and the
// `return stream;` (1232:3) are two tabs deep, inside the `if`, with tempData's block round the copy and the write; the
// copy after the `if` has no rows, as clang drops a path that passes NULL to the inlined copy. Every select form tried
// before (see the history of this comment) was one call with a `?:` argument, which cl folds.
RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamWriteCB(RwStream *stream, RwInt32 binaryLength,
                                                              const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;
    CustomEnvMapPipeMaterialDiskData diskData;

    // no test of pData on the PS2 (508550)
    CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
    RwStreamWrite(stream, &diskData, binaryLength);
    return stream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginEnvMatStreamGetSizeCB(const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    if (!object)
        return 0;

    return sizeof(CustomEnvMapPipeMaterialDiskData);
}

inline void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData *pData)
{
    pData->fOffsetU = 0.0f;
    pData->fPrevMapPosY = 0.0f;
    pData->fPrevMapPosX = 0.0f;
}

CustomEnvMapPipeAtomicData *CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(RpAtomic *pAtomic)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)pAtomic + ms_envMapAtmPluginOffset);

    CustomEnvMapPipeAtomicData *pData = *ppData;
    if (pData == NULL)
    {
        *ppData = m_gEnvMapPipeAtmDataPool->New();
        pData = *ppData;
        if (pData == NULL)
            return NULL;
        SetCustomEnvMapPipeAtomicDataDefaults(pData);
    }

    return pData;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    *ppData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeAtomicData *pData = *ppData;

    if (pData)
    {
        m_gEnvMapPipeAtmDataPool->Delete(pData);
        *ppData = NULL;
    }

    return object;
}

// As pluginEnvMatCopyConstructorCB (colour, 2026-11-13): with New()'s result in a local of its own, pDstData (24) is
// coloured after offsetInObject (26), whose pick then scores edi 1 for pDstData's memcpy copy and takes ebx; dstObject
// gets ebp, and edi is left to the memcpy. The same body inside `if (pSrcData) { ... }` matches too.
void *CCustomCarEnvMapPipeline::pluginEnvAtmCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppSrcData = (CustomEnvMapPipeAtomicData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeAtomicData **ppDstData = (CustomEnvMapPipeAtomicData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeAtomicData *pSrcData = *ppSrcData;
    CustomEnvMapPipeAtomicData *pDstData = *ppDstData;

    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        // the new slot read back from the plugin's (the PS2's, 508764)
        *ppDstData = m_gEnvMapPipeAtmDataPool->New();
        pDstData = *ppDstData;
        if (!pDstData)
            return dstObject;
    }

    // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
    memcpy(pDstData, pSrcData, sizeInObject);
    return dstObject;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatConstructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    *ppExtData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatDestructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    CustomSpecMapPipeMaterialData *pExtData = *ppExtData;

    if (pExtData)
    {
        if (pExtData->pSpecularTexture)
        {
            RwTextureDestroy(pExtData->pSpecularTexture);
            pExtData->pSpecularTexture = NULL;
        }

        m_gSpecMapPipeMatDataPool->Delete(pExtData);
        *ppExtData = NULL;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                               int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData *pSrcData = SPECMAPPIPEDATAPTR(srcObject);
    CustomSpecMapPipeMaterialData **ppDstData = SPECMAPPIPEDATAPTRPTR(dstObject);
    CustomSpecMapPipeMaterialData *pDstData = *ppDstData;

    // returning early, as the other copy constructors do (the PS2's, 508840)
    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        *ppDstData = m_gSpecMapPipeMatDataPool->New();
        pDstData = *ppDstData;  // read back (508894)
        if (!pDstData)
            return dstObject;
    }

    pDstData->fSpecularity = pSrcData->fSpecularity;
    pDstData->pSpecularTexture = pSrcData->pSpecularTexture;
    if (pDstData->pSpecularTexture)
        RwTextureAddRef(pDstData->pSpecularTexture);

    return dstObject;
}

// a return after the texture's block and one after the specularity's: that keeps pStream in ebx and the slot in esi,
// as the original does
RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                              RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(pData);
    CustomSpecMapPipeMaterialData *pExtData;

    CustomSpecMapPipeMaterialDiskData diskData;
    RwStreamRead(pStream, &diskData, len);

    if (diskData.fSpecularity != 0.0f)
    {
        RwTexture *specTex = RwTextureRead(diskData.cName, NULL);
        if (specTex)
        {
            *ppExtData = m_gSpecMapPipeMatDataPool->New();
            pExtData = *ppExtData;  // read back (508958)
            if (!pExtData)
                return pStream;
            pExtData->pSpecularTexture = specTex;
            pExtData->fSpecularity = diskData.fSpecularity;
        }
    }

    return pStream;
}

RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamWriteCB(RwStream *pStream, RwInt32 len, const void *pData,
                                                               RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData *pExtData = SPECMAPPIPEDATAPTR(pData);
    // cleared with a memset of the name (the PS2's, 5089e0)
    CustomSpecMapPipeMaterialDiskData diskData;
    diskData.fSpecularity = 0.0f;
    memset(diskData.cName, 0, sizeof(diskData.cName));

    if (pExtData)
    {
        diskData.fSpecularity = pExtData->fSpecularity;
        if (pExtData->pSpecularTexture)
            strncpy(diskData.cName, pExtData->pSpecularTexture->name, sizeof(diskData.cName));
    }

    RwStreamWrite(pStream, &diskData, len);

    return pStream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginSpecMatStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    // unused, as in the original: libGTASA's DWARF has it on a line of its own, and the offset's load (the test's) has
    // that line's row, so it comes before the test. The -1 goes last, as cl's select adds the value written second
    CustomSpecMapPipeMaterialData *pExtData = SPECMAPPIPEDATAPTR(pData);

    if (ms_specularMapPluginOffset != -1)
        return sizeof(CustomSpecMapPipeMaterialDiskData);
    else
        return -1;
}
