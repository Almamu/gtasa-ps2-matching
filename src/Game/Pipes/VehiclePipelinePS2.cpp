// The PS2's other vehicle pipeline (4ffce0-500700): see CarFXRenderer.h. Its names are invented; only its atomic and
// material setup are written yet, the car pipeline's (CarFXRenderer.cpp's 510250, 510300) for its own pipelines
#include "CarFXRenderer.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include "../RwStuff/PS2DefaultMaterialPipeline.h"
#include "../RwStuff/PS2GSState.h"
#include <rpadc.h>
#include <rpskin.h>
#include <rphanim.h>
#include <string.h>
#include <eekernel.h>
#include <eestruct.h>
#include "../ModelInfo/VehicleModelInfo.h"
#include "../RwStuff/VisibilityPlugins.h"
// the building pipelines' bridge parts, and their inline DI and EI (BuildingEnvMapPipelinePS2.cpp)
#include "MBR/PS2BuildingBridge.h"

RxPipeline *CVehiclePipelinePS2::MatPipeline;
RxPipeline *CVehiclePipelinePS2::ObjPipeline;

PS2MaterialCluster gVehiclePositionCluster;
PS2MaterialCluster gVehicleTexCoordCluster;
PS2MaterialCluster gVehicleColourCluster;
PS2MaterialCluster gVehicleNormalCluster;
extern const RwUInt32 vu_005DA980[];
extern const RwUInt32 vu_005DA950[];
// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: CreateVehicleMaterialPipeline sets the programs it draws with
const RwUInt32 *gVehicleVUPrograms[32] = {
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950,
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950
};

// the environment-map material pipeline's VU program table (32 slots, the first 16 the default program to begin
// with), in main's .data: CreateVehicleEnvMapMaterialPipelines sets the programs it draws with
const RwUInt32 *gVehicleEnvMapVUPrograms[32] = {
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950,
    vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950, vu_005DA950
};

// each table and its number of slots, as the pipeline definitions take them (main's small data)
RwUInt32 gVehicleEnvMapVU1CodeArray[2] = { (RwUInt32)gVehicleEnvMapVUPrograms, 32 };
RwUInt32 gVehicleVU1CodeArray[2] = { (RwUInt32)gVehicleVUPrograms, 32 };

// the pipelines' creation (CreatePipe, CreateVehicleEnvMapPipeline and what they call) is INIT.PM's:
// VehiclePipelinePS2_overlay.cpp

extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(rwPS2AllPipeData *pData);
void RestoreEnvMapGSState();
extern "C" RwBool DebugPipelineMeshInstance(rwPS2AllPipeData *pData, const char *pName);

// Names invented. Callbacks for the vehicle material templates at 0x008A2EC0, 0x008A2CE0 and 0x008A2D70.
RwBool VehicleMeshInstanceTest(rwPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool VehiclePostMesh(rwPS2AllPipeData *)
{
    return TRUE;
}

RwBool VehicleMeshInstance(rwPS2AllPipeData *pData, void *)
{
    DebugPipelineMeshInstance(pData, "CVCarPipe");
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
extern RwRaster *GetRasterTex0(RwRaster *raster, uint32 *high, uint32 *low);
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
extern long gEnvMapSavedTest1;
extern long gEnvMapSavedAlpha1;
extern long gEnvMapSavedFogCol;
extern RwUInt128 gifTag128;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;
extern RwFrame *gEnvMapFrame1;
extern RwFrame *gEnvMapFrame2;
extern RwMatrix gInvEnvMapMatrix1;  // CustomCarEnvMapPipeline.cpp's invEnvMapMatrix1
extern RwMatrix gInvEnvMapMatrix2;  // and invEnvMapMatrix2
extern RwSurfaceProperties gLightSurfProps;  // VehicleModelInfo.cpp's: a light's surface when it's on, 16, 0, 0
extern RwTexture *gDirtTexture;

// the atomic's id bits (CVisibilityPlugins::GetAtomicId) the bridge tests. Names invented
#define VEHICLE_ATOMIC_SKIP_TRANSLUCENT 0x1000
#define VEHICLE_ATOMIC_NO_ENVMAP 0x6000

// the material's effect flags, PC's in its surface properties' specular (CCustomCarEnvMapPipeline)
#define VEHICLE_FX_ENVMAP 1
#define VEHICLE_FX_ENVMAP2 2
#define VEHICLE_FX_SPECULAR 4

// The vehicle material pipeline's bridge callback (CVCarPipe, the fourth callback of the material template at
// 0x008A2EC0): EnvMapBridgeCallBack's colours and base texture, with the dirt level, without the environment and
// specular maps; VU1 gets the texture's TEX0 and TEX2, then the rest is RenderWare's default bridge, as the car
// pipeline's (CarFXRenderer.cpp's) has it. Name invented. The dirt texture and the dirt level are each read into a
// variable first, as EnvMapBridgeCallBack has them (the game's registers, a0 at 0x004FFF2C and t0 at 0x004FFF50)
RwBool CVehiclePipelinePS2::BridgeCallBack(RxPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;

    if ((CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_SKIP_TRANSLUCENT) && pData->matCol.alpha < 255)
        return TRUE;

    // the light, or the colour slot: one variable (a2, 0x004FFDC4 and 0x004FFE68), as DefaultMaterialBridgeCallBack
    // has it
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

    // the base texture in context 1, with the dirt level as its CLUT offset when it's the grunge texture
    RwUInt64 tex2 = 0;
    RwUInt64 tex0 = 0;
    RwTexture *pTexture = pData->texture;
    uint32 tex0High, tex0Low;
    if (pTexture)
    {
        skyTexCachePrefetchRaster(pTexture->raster);
        skyTexCacheAccessRaster(pTexture->raster, FALSE);
        GetRasterTex0(pTexture->raster, &tex0High, &tex0Low);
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
        skyTextureRaster = (RwRaster *)-1;
    }
    SetVehiclePipelineTextureState(pTexture);

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 19;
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

    // the texture's TEX0 and TEX2, for VU1 to send to the GS
    {
        RwUInt128 *pDma;
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        VehicleEnvMapDmaPacket packet;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the registers to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = 0x6C0303CD;
        *pDma++ = packet.qword;

        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x6L, tex0);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x16L, tex2);
        *pDma++ = ltmp;
        _rwDMAPktPtr = pDma;
    }

    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    return BuildingBridgeEnd(pData);
}

// a tristripped geometry gets its ADC flags first (500620)
RpAtomic *CVehiclePipelinePS2::CustomPipeAtomicSetup(RpAtomic *pAtomic)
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

// 5006d0
RpMaterial *CVehiclePipelinePS2::CustomPipeMaterialSetup(RpMaterial *pMaterial)
{
    if (pMaterial && MatPipeline)
    {
        pMaterial->pipeline = MatPipeline;
        return pMaterial;
    }

    return NULL;
}
