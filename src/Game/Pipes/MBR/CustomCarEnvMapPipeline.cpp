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
// the vehicle environment-map pipeline's bridge (CVehiclePipelinePS2::EnvMapBridgeCallBack) and callbacks: the PS2
// material pipelines' parts and the building pipelines' bridge parts, with their inline DI and EI
#include "../CarFXRenderer.h"
#include "../../RwStuff/PS2PDSPipeline.h"
#include "../../RwStuff/PS2MaterialPipeline.h"
#include "../../RwStuff/PS2DefaultMaterialPipeline.h"
#include "../../RwStuff/PS2GSState.h"
#include <eekernel.h>
#include <eestruct.h>
#include "PS2BuildingBridge.h"

// The numbers left bare in this file (PC #4452) are Android's literals too, or PC's own Direct3D values: the specular
// light's colours and range, the lighting and shininess scales (1.85f, 24.0f, 100.0f, clamped to 255), the texture
// matrices' 4 x 4 identity, the vertex declaration's 5 elements and the texture factor's full alpha

// name ours, not the original's (unconfirmed): a material's slot in the specular map plugin (the env map plugin's
// ENVMAPPIPEDATAPTRPTR is CustomCarEnvMapPipeline.h's)
#define SPECMAPPIPEDATAPTRPTR(_material) \
    ((CustomSpecMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_specularMapPluginOffset))
// the specular map plugin's data itself, as ENVMAPPIPEDATAPTR is the env map plugin's
#define SPECMAPPIPEDATAPTR(_material) (*SPECMAPPIPEDATAPTRPTR(_material))

extern const RwUInt32 vu_005DA950[];

// the vehicle environment-map material pipeline's VU program table (32 slots, the first 16 the default program to begin
// with): CreateVehicleEnvMapMaterialPipelines sets the programs it draws with. This file's: the original's .data has it
// after script11.cpp's literals and before this file's (CVCarEnvMapPipe, 0x00627470)
const RwUInt32 *gVehicleEnvMapVUPrograms[32] = {
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950,
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950
};

float CCustomCarEnvMapPipeline::m_EnvMapLightingMult = 1.0f;
int32 CCustomCarEnvMapPipeline::ms_envMapPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_envMapAtmPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_specularMapPluginOffset = -1;
CustomEnvMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeMatDataPool;
CustomSpecMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gSpecMapPipeMatDataPool;
CustomEnvMapPipeAtomicDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeAtmDataPool;
// the environment-map pipelines CreateVehicleEnvMapPipeline (init overlay) makes (the material setup below sets the
// material ones), and the two frames whose inverted LTMs PreRenderUpdate keeps: one turned by 33, -33 and 66 degrees,
// one identity (0x66C760, 0x66C770; names invented)
RxPipeline *gVehicleEnvMapMatPipeline;
RxPipeline *gVehicleEnvMapUV2MatPipeline;
RxPipeline *gVehicleEnvMapObjPipeline;
RwFrame *gEnvMapFrame1;
RwFrame *gEnvMapFrame2;
PS2MaterialCluster gVehicleEnvMapPositionCluster;
PS2MaterialCluster gVehicleEnvMapTexCoordCluster;
PS2MaterialCluster gVehicleEnvMapTexCoord2Cluster;
PS2MaterialCluster gVehicleEnvMapColourCluster;
PS2MaterialCluster gVehicleEnvMapNormalCluster;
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

extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(rwPS2AllPipeData *pData);
void RestoreEnvMapGSState();
extern "C" RwBool DebugPipelineMeshInstance(rwPS2AllPipeData *pData, const char *pName);

RwBool VehicleEnvMapMeshInstanceTest(rwPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool VehicleEnvMapPostMesh(rwPS2AllPipeData *)
{
    RestoreEnvMapGSState();
    return TRUE;
}

RwBool VehicleEnvMapMeshInstance(rwPS2AllPipeData *pData, void *)
{
    DebugPipelineMeshInstance(pData, "CVCarEnvMapPipe");
    return FALSE;
}

RwBool VehicleEnvMapUV2MeshInstance(rwPS2AllPipeData *pData, void *)
{
    DebugPipelineMeshInstance(pData, "CVCarEnvMapUV2Pipe");
    return FALSE;
}

// a DMA quadword written a word or a float at a time
union VehicleEnvMapDmaPacket
{
    RwUInt128 qword;
    RwUInt64 dword[2];
    RwUInt32 word[4];
    RwReal real[4];
};

extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern "C" void _rwDMAAddPURef(PS2AllResEntryHeader *header);
extern "C" void skyTexCachePrefetchRaster(RwRaster *raster);
extern "C" RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool wait);
extern "C" void _rpMeshPS2AllMatColourUpload(const RwRGBA *colour, RwReal scale);
extern "C" void _rpMeshPS2AllSurfacePropertiesUpload(const RwSurfaceProperties *surfProps, RwReal extra);
#include <sky2.h>
void SetVehiclePipelineTextureState(RwTexture *texture);
extern RwFrame *GetEnvMapMatrix(const RxPS2AllPipeData *pipeData, RwFrame *envMapFrame,
                                const RwMatrix *inverseEnvMapMatrix, RwMatrix *matrix);
extern RwBool GetEnvMapTranslation(const RxPS2AllPipeData *pipeData, const RwMatrix *matrix,
                                   CustomEnvMapPipeMaterialData *material, CustomEnvMapPipeAtomicData *atomicData,
                                   RwV2d *result);
extern RwBool GetCameraSpaceEnvMapLighting(const RxPS2AllPipeData *pipeData, RwMatrix *matrix, RwV4d *direction);
extern RwUInt128 *_rwDMAPktPtr;
extern RwRaster *skyTextureRaster;
extern RwBool skyVertexAlpha;
extern RwInt32 skyCullMode;
extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwUInt32 skyUserSwitch1;
extern RwUInt32 skyUserSwitch2;
extern void *skyUploadedCode;
extern long skyFogcol;
extern long skyTex1_1;
extern long skyAlpha_1;
// the sky driver's TEST_1, ALPHA_1 and FOGCOL the env map pipeline replaces, saved for PS2PipelineState.cpp's restore:
// defined here, after this file's statics, where the original's .sbss has them (66c7b0)
long gEnvMapSavedTest1;
long gEnvMapSavedAlpha1;
long gEnvMapSavedFogCol;
extern RwUInt128 gifTag128;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;
extern RwSurfaceProperties gLightSurfProps;  // VehicleModelInfo.cpp's: a light's surface when it's on, 16, 0, 0
extern RwTexture *gDirtTexture;

// the atomic's id bits (CVisibilityPlugins::GetAtomicId) the bridge tests. Names invented
#define VEHICLE_ATOMIC_SKIP_TRANSLUCENT 0x1000
#define VEHICLE_ATOMIC_NO_ENVMAP 0x6000

// the material's effect flags, PC's in its surface properties' specular (CCustomCarEnvMapPipeline)
#define VEHICLE_FX_ENVMAP 1
#define VEHICLE_FX_ENVMAP2 2
#define VEHICLE_FX_SPECULAR 4

// The vehicle environment-map material pipelines' bridge callback (CVCarEnvMapPipe and CVCarEnvMapUV2Pipe, the
// fourth callback of the material templates at 0x008A2CE0 and 0x008A2D70). It puts the car's colours and lights into
// the mesh's material colour and texture, as PC's CVehicleModelInfo::SetEditableMaterialsCB does to the materials,
// then uploads the base texture with the dirt level, the environment and specular maps, and VU1's light and
// environment-map matrices. The rest is RenderWare's default bridge, as the building pipelines' have it. Name
// invented. TEX2's CLUT offset (the dirt level) and CLUT load control are each cleared, stored, then or'ed in and
// stored again, and the 0 or'ed into CLD is shifted at run time (0x5070F8): a value in a variable, not a constant,
// as the dirt level is a 64-bit variable (t0, 0x005070C0). The environment map's translation and scale are one
// 16-byte object (0x1B0 and 0x1B8, with 0x1C0 left free below TEX2's slot, 0x507390).
RwBool CVehiclePipelinePS2::EnvMapBridgeCallBack(RxPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;
    RpMaterial *pMaterial = pData->mesh->material;
    CustomEnvMapPipeMaterialData *pEnvData = ENVMAPPIPEDATAPTR(pMaterial);

    if ((CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_SKIP_TRANSLUCENT) && pData->matCol.alpha < 255)
        return TRUE;

    // the light, or the colour slot: one variable, as DefaultMaterialBridgeCallBack has it
    RwInt32 index;
    RwUInt32 colour = *(RwUInt32 *)&pData->matCol & 0xFFFFFF;
    RwTexture *pRemapTexture = CVehicleModelInfo::ms_pRemapTexture;
    if (pRemapTexture && pData->texture && pData->texture->name[0] == '#')
        pData->texture = pRemapTexture;
    if (pData->texture == CVehicleModelInfo::ms_pLightsTexture)
    {
        index = -1;
        if (colour == 0x00AFFF)
            index = CVehicleModelInfo::FRONT_LEFT_LIGHT;
        else if (colour == 0xC8FF00)
            index = CVehicleModelInfo::FRONT_RIGHT_LIGHT;
        else if (colour == 0x00FFB9)
            index = CVehicleModelInfo::REAR_LEFT_LIGHT;
        else if (colour == 0x003CFF)
            index = CVehicleModelInfo::REAR_RIGHT_LIGHT;
        *(RwUInt32 *)&pData->matCol |= 0xFFFFFF;
        if (index != -1 && CVehicleModelInfo::ms_lightsOn[index])
        {
            pData->texture = CVehicleModelInfo::ms_pLightsOnTexture;
            pData->surfProps = &gLightSurfProps;
        }
    }
    else
    {
        if (colour == 0x00FF3C)
            index = CVehicleModelInfo::ms_currentCol[0];
        else if (colour == 0xAF00FF)
            index = CVehicleModelInfo::ms_currentCol[1];
        else if (colour == 0xFFFF00)
            index = CVehicleModelInfo::ms_currentCol[2];
        else if (colour == 0xFF00FF)
            index = CVehicleModelInfo::ms_currentCol[3];
        else
            goto colourDone;
        pData->matCol.red = CVehicleModelInfo::ms_vehicleColourTable[index].red;
        pData->matCol.green = CVehicleModelInfo::ms_vehicleColourTable[index].green;
        pData->matCol.blue = CVehicleModelInfo::ms_vehicleColourTable[index].blue;
    }
colourDone:

    // the GS state the post-mesh callback puts back
    gEnvMapSavedTest1 = skyTest_1;
    gEnvMapSavedAlpha1 = skyAlpha_1;
    gEnvMapSavedFogCol = skyFogcol;

    RwUInt32 fxFlags = *(RwUInt32 *)&pMaterial->surfaceProps.specular & 7;
    RwBool bNoEnvMap = (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_NO_ENVMAP) != 0;
    RwUInt64 tex2 = 0;
    bool bEnvMap = (fxFlags & VEHICLE_FX_ENVMAP) != 0;
    bool bEnvMap2 = (fxFlags & VEHICLE_FX_ENVMAP2) != 0;
    bool bSpecular = (fxFlags & VEHICLE_FX_SPECULAR) != 0;
    RwUInt64 tex0 = 0;
    RwUInt64 envTex0 = 0;
    RwUInt64 specTex0 = 0;
    uint32 tex0High, tex0Low;

    // the base texture in context 1, with the dirt level as its CLUT offset when it's the grunge texture
    RwTexture *pTexture = pData->texture;
    if (pTexture)
    {
        skyTexCachePrefetchRaster(pTexture->raster);
        skyTexCacheAccessRaster(pTexture->raster, FALSE);
        skyTexGetTex0(pTexture->raster, &tex0High, &tex0Low);
        tex0 = ((RwUInt64)tex0High << 32) | tex0Low;
        tex2 = tex0;
        RwTexture *pDirtTexture = gDirtTexture;
        if (pTexture == pDirtTexture)
        {
            RwUInt64 *pTex2 = &tex2;
            RwUInt64 cbp = CCarFXRenderer::ms_nDirtLevel & 0x1F;
            *pTex2 &= ~((RwUInt64)0x1F << 56);
            *pTex2 |= cbp << 56;
            RwUInt64 cld = 0;
            *pTex2 &= ~((RwUInt64)0x7 << 61);
            *pTex2 |= cld << 61;
        }
        else
        {
            RwUInt64 *pTex2 = &tex2;
            RwUInt64 cld = 0;
            *pTex2 &= ~((RwUInt64)0x7 << 61);
            *pTex2 |= cld << 61;
        }
    }

    // the environment map and the specular map in context 2
    RwTexture *pEnvTexture = NULL;
    if ((bEnvMap || bEnvMap2) && !bNoEnvMap)
    {
        pEnvTexture = CCustomCarEnvMapPipeline::GetFxEnvTexture(pMaterial);
        if (pEnvTexture)
        {
            skyTexCachePrefetchRaster(pEnvTexture->raster);
            skyTexCacheAccessRaster(pEnvTexture->raster, TRUE);
            skyTexGetTex0(pEnvTexture->raster, &tex0High, &tex0Low);
            envTex0 = ((RwUInt64)tex0High << 32) | tex0Low;
        }
        else
        {
            fxFlags &= ~(VEHICLE_FX_ENVMAP | VEHICLE_FX_ENVMAP2);
            bEnvMap = false;
            bEnvMap2 = false;
        }
    }
    RwTexture *pSpecTexture = NULL;
    if (bSpecular && !bNoEnvMap)
    {
        pSpecTexture = CCustomCarEnvMapPipeline::GetFxSpecTexture(pMaterial);
        if (pSpecTexture)
        {
            skyTexCachePrefetchRaster(pSpecTexture->raster);
            skyTexCacheAccessRaster(pSpecTexture->raster, TRUE);
            skyTexGetTex0(pSpecTexture->raster, &tex0High, &tex0Low);
            specTex0 = ((RwUInt64)tex0High << 32) | tex0Low;
        }
        else
        {
            fxFlags &= ~VEHICLE_FX_SPECULAR;
            bSpecular = false;
        }
    }
    SetVehiclePipelineTextureState(pTexture);
    if (pTexture || pEnvTexture || pSpecTexture)
        skyTextureRaster = (RwRaster *)-1;

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 40;
        RwUInt32 numExtraQW = 1;
        _rwDMAOpenVIFPkt(0, numInitialQW + 2 + numExtraQW);
        if (numInitialQW)
        {
            RwUInt128 ltmp;
            RwUInt64 tmp = (1 << 28) | (RwUInt64)numInitialQW;
            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    // the environment map's and the specular light's constants
    {
        RwUInt128 *pDma;
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        // the environment map's translation, then its scale: one qword for VU1
        RwV2d envTransform[2];
        RwMatrix envMatrix;
        RwMatrix lightMatrix;
        RwV4d lightDirection;
        VehicleEnvMapDmaPacket packet;
        RwReal shininess = pEnvData->GetfShininess();
        RwReal lightingMult = CCustomCarEnvMapPipeline::m_EnvMapLightingMult;
        RwReal specularity = 0.0f;

        if (bNoEnvMap)
        {
            shininess = 0.0f;
            fxFlags = 0;
        }
        else
        {
            if (bEnvMap)
            {
                GetEnvMapMatrix(pData, gEnvMapFrame1, &invEnvMapMatrix1, &envMatrix);
                const RwReal spacingX = 50.0f * pEnvData->GetfEnvTransSclX();
                const RwReal spacingY = 50.0f * pEnvData->GetfEnvTransSclY();
                envTransform[0].x = -((envMatrix.pos.x - spacingX * (RwInt32)(envMatrix.pos.x / spacingX)) / spacingX);
                envTransform[0].y = -((envMatrix.pos.y - spacingY * (RwInt32)(envMatrix.pos.y / spacingY)) / spacingY);
            }
            else if (bEnvMap2)
            {
                CustomEnvMapPipeAtomicData *pAtomicData = CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(pAtomic);
                if (!pAtomicData)
                    fxFlags &= ~VEHICLE_FX_ENVMAP2;
                else
                {
                    GetEnvMapMatrix(pData, gEnvMapFrame2, &invEnvMapMatrix2, &envMatrix);
                    GetEnvMapTranslation(pData, &envMatrix, pEnvData, pAtomicData, &envTransform[0]);
                }
            }
            envTransform[1].x = pEnvData->GetfEnvScaleX();
            envTransform[1].y = pEnvData->GetfEnvScaleY();
            if (bSpecular)
            {
                GetCameraSpaceEnvMapLighting(pData, &lightMatrix, &lightDirection);
                specularity = CCustomCarEnvMapPipeline::GetFxSpecSpecularity(pMaterial);
            }
        }

        RwUInt32 primType = pData->primType;
        RwUInt32 fog = pData->transType & 1;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the constants to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = 0x6C1303BD;
        *pDma++ = packet.qword;

        // A+D: FOGCOL, then the specular map's TEX0_2
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x3DL, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x7L, specTex0);
        *pDma++ = ltmp;
        // A+D: FOGCOL, then the environment map's TEX0_2
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x3DL, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x7L, envTex0);
        *pDma++ = ltmp;
        // A+D: FOGCOL back, then the base texture's TEX0_1 and its TEX2_1
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x3DL, skyFogcol);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x6L, tex0);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x16L, tex2);
        *pDma++ = ltmp;

        // the vertices' GIF tag, as the building environment-map bridges have it
        tmp = ((RwUInt64)((RwUInt32)((RwUInt64)(fog << 5) | 0x258 | (RwUInt64)primType) << 15) | 0x30004000) << 32;
        tmp1 = 0x412;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        // the specular light's camera-space matrix, its specularity and the effect flags in the rows' w, and its
        // direction
        packet.real[0] = lightMatrix.right.x;
        packet.real[1] = lightMatrix.right.y;
        packet.real[2] = lightMatrix.right.z;
        packet.real[3] = specularity;
        *pDma++ = packet.qword;
        packet.real[0] = lightMatrix.up.x;
        packet.real[1] = lightMatrix.up.y;
        packet.real[2] = lightMatrix.up.z;
        packet.word[3] = fxFlags;
        *pDma++ = packet.qword;
        ltmp = *(RwUInt128 *)&lightMatrix.at;
        *pDma++ = ltmp;
        tmp1 = *(RwUInt64 *)&lightDirection.z;
        tmp = *(RwUInt64 *)&lightDirection.x;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        // the environment map's matrix with the lighting multiplier and the shininess in its rows' w, then its
        // translation and scale
        ltmp = *(RwUInt128 *)&envMatrix.right;
        *pDma++ = ltmp;
        tmp = *(RwUInt64 *)&envMatrix.up;
        tmp1 = ((RwUInt64)*(RwUInt32 *)&lightingMult << 32) | *(RwUInt32 *)&envMatrix.up.z;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;
        tmp = *(RwUInt64 *)&envMatrix.at;
        tmp1 = ((RwUInt64)*(RwUInt32 *)&shininess << 32) | *(RwUInt32 *)&envMatrix.at.z;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;
        tmp1 = *(RwUInt64 *)&envTransform[1];
        tmp = *(RwUInt64 *)&envTransform[0];
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0;
        packet.word[3] = 0x50000004;
        *pDma++ = packet.qword;
        // A+D: context 2's ALPHA_2 (Cs * 127 / 128 + Cd), CLAMP_2 and TEST_2
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x43L, ((RwUInt64)0x7F << 32) | 0x68);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x9L, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x48L, 0x50002L);
        *pDma++ = ltmp;
        _rwDMAPktPtr = pDma;
    }

    // the GIF tag
    {
        RwUInt64 tmp;
        RwUInt128 ltmp;
        RwInt32 prim;
        tmp = ((RwUInt64)0x6C0103FA << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        skyVertexAlpha = pData->matCol.alpha != 255;
        if (skyVertexAlpha | skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;
        prim = skyPrim_State | pData->primType;
        tmp = ((RwUInt64 *)&gifTag128)[0] & ~((RwUInt64)0x7FF << 47);
        tmp |= ((RwUInt64)prim & 0x7FF) << 47;
        MAKE128(ltmp, ((RwUInt64 *)&gifTag128)[1], tmp);
        gifTag128 = ltmp;
        ADD_TO_PKT(ltmp);
    }

    // the material colour
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FB << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    RwReal colScale;
    if (skyPrim_State & 0x10)
        colScale = 128.1f / (255.0f * 255.0f);
    else
        colScale = 1.0f / 255.0f;
    _rpMeshPS2AllMatColourUpload(&pData->matCol, colScale);

    // the surface properties
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FC << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    _rpMeshPS2AllSurfacePropertiesUpload(pData->surfProps, pData->spExtra);

    // the clipping information
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        RwUInt32 transType = pData->transType & 7;
        tmp = ((RwUInt64)0x6C0303FD << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        if ((skyTSClipperMode && !(transType & 4)) || (skyTLClipperMode && (transType & 4)))
        {
            transType |= 8;
            ADD_TO_PKT(skyCClipVect1);
            ADD_TO_PKT(skyCClipVect2);
        }
        else
        {
            ADD_TO_PKT(skyClipVect1);
            ADD_TO_PKT(skyClipVect2);
        }
        skyUserSwitch1 = 0;
        if (skyCullMode == 3)
            skyUserSwitch1 = 0x20;
        tmp = ((RwUInt64)skyUserSwitch2 << 32) | skyUserSwitch1;
        tmp1 = transType;
        MAKE128(ltmp, tmp, tmp1);
        ADD_TO_PKT(ltmp);
    }

    // the texture state
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp = 0;
        if (pData->texture)
        {
            tmp1 = (RwUInt64)0x50000004 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x14;
            tmp = skyTex1_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x8;
            tmp = skyClamp_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
        else
        {
            ADD_TO_PKT(ltmp);
            ADD_TO_PKT(ltmp);
            tmp1 = (RwUInt64)0x50000002 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8001;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    // the VU1 code
    pData->vu1CodeIndex = 0;
    {
        void *code = pData->matPvtData->vu1CodeArray[pData->vu1CodeIndex];
        if (skyUploadedCode != code)
        {
            RwUInt128 ltmp;
            RwUInt64 tmp = ((RwUInt64)(RwUInt32)code << 32) | 0x50000000;
            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
            skyUploadedCode = code;
        }
    }

    // end the VIF uploads
    {
        PS2AllResEntryHeader *pHeader = (PS2AllResEntryHeader *)(*pData->cacheEntryRef + 1);
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)(RwUInt32)pHeader->data << 32) | 0x50000000;
        RwUInt64 tmp1 = (((RwUInt64)pData->matPvtData->vifOffset | 0x02000000) << 32) | 0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        // the instance data is referenced by one more DMA chain: counted with interrupts off
        DI();
        pHeader->refCnt++;
        EI();
        pHeader->clrCnt++;
        if (pHeader->clrCnt == 1)
            _rwDMAAddPURef(pHeader);
    }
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
