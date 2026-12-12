#include "CarFXRenderer.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "PS2VertexADC.h"
// Ahead of the others: the original's CVehicleModelInfo::GetDirtMaterial copy (5d5a90) comes ahead of the precompiled
// CCustomCarEnvMapPipeline::SetEnvMapLightingMult and GetEnvMapLightingMult (5d5aa0/5d5ab0), so the unit's own text
// ahead of it was shorter than those copies' offset in the precompiled header
#include "../ModelInfo/VehicleModelInfo.h"
#include "MBR/CustomCarEnvMapPipeline.h"
#include "../Clothes/ClothesBuilder.h"
#include "../Renderer/clouds.h"
#include "../RwStuff/PipelinePlugin.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include <rpadc.h>
#include "../RwStuff/PS2MaterialPipeline.h"
#include <string.h>
// FAKEMATCH (#4966): fxManager.h is read here only for its IL: the unit's functions then come after the precompiled
// CCustomCarEnvMapPipeline::SetEnvMapLightingMult and GetEnvMapLightingMult (5d5aa0, 5d5ab0), as the original's do
#include "../Effects/fxManager.h"

// The numbers left bare in this file (#4452) are Android's literals too: the dirt textures' white (255) and alpha
// byte (+ 3), and RemapDirt's 16 materials (PC's loop; Android has 64)

RwTexture *CCarFXRenderer::ms_aDirtTextures[NUM_DIRT_TEXTURES];

RwBool CCarFXRenderer::Initialise()
{
    if (!CCustomCarEnvMapPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

void CCarFXRenderer::Shutdown()
{
    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        if (ms_aDirtTextures[i])
        {
            RwTextureDestroy(ms_aDirtTextures[i]);
            ms_aDirtTextures[i] = NULL;
        }
    }

    CCustomCarEnvMapPipeline::DestroyPipe();
}

// RegisterPlugins is in the PS2's other vehicle renderer's unit (VehicleRendererPS2.cpp): PluginAttach (246660) calls
// it at 3c8cf0. This unit's first function (50e600) is Initialise, which CGame::InitialiseEssentialsAfterRW (init
// overlay, 88e3d8) calls; its CreatePipe is this unit's own pipeline setup (50e880)

void DoRWRenderHorizon()
{
    CClouds::RenderHorizon();
}

// The PS2's sets each material's pipe and the textures' filtering up before the atomic's pipe (0x50E940-0x50EA30),
// and its atomic callback has the setup inlined (0x50E9A0)
static RpMaterial *customCarPipelineSetupMaterialCB(RpMaterial *pMaterial, void *data)
{
    return CCarFXRenderer::CustomCarPipeMaterialSetup(pMaterial, data);
}

#pragma auto_inline on
RpAtomic *CCarFXRenderer::CustomCarPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), customCarPipelineSetupMaterialCB, NULL);
    SetFilterModeOnAtomicsTextures(pAtomic, rwFILTERLINEAR);
    return CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(pAtomic);
}

static RpAtomic *customCarPipelineSetupAtomicCB(RpAtomic *pAtomic, void *data)
{
    return CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
}
#pragma auto_inline reset

RpClump *CCarFXRenderer::CustomCarPipeClumpSetup(RpClump *pClump)
{
    RpClumpForAllAtomics(pClump, customCarPipelineSetupAtomicCB, NULL);

    return pClump;
}

// real name unknown: the PS2's material setup, after the clump's (0x50EA30)
RpMaterial *CCarFXRenderer::CustomCarPipeMaterialSetup(RpMaterial *pMaterial, void *data)
{
    return CCustomCarEnvMapPipeline::CustomPipeMaterialSetup(pMaterial, data);
}

RpAtomic *CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(RpAtomic *pAtomic, void *pData)
{
    return CustomCarPipeAtomicSetup(pAtomic);  // its return on the PS2 (50e9d0)
}

// The PS2's tests the atomic's PDS pipeline for the car pipeline's id (50ea40)
RwBool CCarFXRenderer::IsCCPCPipelineAttached(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline = pAtomic->pipeline;
    if (pPipeline == NULL)
        return FALSE;

    if (pPipeline->pluginId == rwID_PDSPLUGIN)
    {
        switch (pPipeline->pluginData)
        {
        case 0x53F20088:
            return TRUE;
        }
    }

    return FALSE;
}

float CCarFXRenderer::GetFxEnvMapLightMult()
{
    return CCustomCarEnvMapPipeline::GetEnvMapLightingMult();
}

RwBool CCarFXRenderer::InitialiseDirtTexture()
{
    int32 vehicleTxdId = CTxdStore::FindTxdSlot("vehicle");
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(vehicleTxdId);

    RwTexture *pDirtTex;
    pDirtTex = RwTextureRead("vehiclegrunge256", NULL);
    RwTextureSetFilterMode(pDirtTex, rwFILTERLINEAR);

    RwRaster *pOldDirtRaster = RwTextureGetRaster(pDirtTex);

    const int32 drDepth = 4;
    const int32 drWidth = RwRasterGetWidth(pOldDirtRaster);
    const int32 drHeight = RwRasterGetHeight(pOldDirtRaster);

    for (int32 i = 0; i < NUM_DIRT_TEXTURES; i++)
    {
        ms_aDirtTextures[i] = CClothesBuilder::CopyTexture(pDirtTex);
        RwTextureSetName(ms_aDirtTextures[i], "vehiclegrunge256");

        RwRaster *pDirtRaster = RwTextureGetRaster(ms_aDirtTextures[i]);
        RwUInt8 *pPixelData = RwRasterLock(pDirtRaster, 0, rwRASTERLOCKREADWRITE);

        UInt32 pixelIndex = 0;
        float scale, invScale;

        // texture i fades the grunge from white (i = 0, clean) towards the full texture: each colour is i/16 of
        // the grunge's and (NUM_DIRT_TEXTURES - i)/16 of white (the alpha is left as it is)
        for (int j = 0; j < drHeight; j++)
        {
            for (int k = 0; k < drWidth; k++)
            {
                pixelIndex = (j * drWidth + k) * drDepth;

                pPixelData[pixelIndex] =
                    pPixelData[pixelIndex] * i / NUM_DIRT_TEXTURES + (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 1] = pPixelData[pixelIndex + 1] * i / NUM_DIRT_TEXTURES +
                                             (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                pPixelData[pixelIndex + 2] = pPixelData[pixelIndex + 2] * i / NUM_DIRT_TEXTURES +
                                             (NUM_DIRT_TEXTURES - i) * 255 / NUM_DIRT_TEXTURES;
                // Not in Android's source, but the original's: it computes a pointer for the alpha byte in the loop's
                // preheader and throws it away, which only a store of the byte's own value gives (cl deletes it after
                // strength reduction), and libGTASA's rows leave room for one more statement at line 261
                pPixelData[pixelIndex + 3] = pPixelData[pixelIndex + 3];
            }
        }

        RwRasterUnlock(pDirtRaster);
    }

    CTxdStore::PopCurrentTxd();

    return TRUE;
}

// PC's MaterialRemapDirtCB and AtomicRemapDirtCB aren't the PS2's: its main has no "vehiclegrunge256" for the material
// callback to compare with, and the atomic callback's code is CCustomCarPlateMgr's SetCustomCarPlateCB's (0x4a4520)
void CCarFXRenderer::RemapDirt(CVehicleModelInfo *pModelInfo, UInt32 dirtLevel)
{
    // every slot of the model's dirt materials (m_aDirtMaterials): 16 here, where Android has 64
    for (int32 i = 0; i < 16; i++)
    {
        RpMaterial *pMaterial = pModelInfo->GetDirtMaterial(i);

        if (pMaterial)
            RpMaterialSetTexture(pMaterial, ms_aDirtTextures[dirtLevel]);
    }
}

// The rest of the PS2's car pipeline code (0x50EAA0-0x510330) is CCustomCarEnvMapPipeline's, in this unit: its PDS
// pipelines and their callbacks, then its atomic and material setup (0x510250, 0x510300)

struct CarFxVertex
{
    RwUInt16 position[3];
    RwUInt16 adc;
};

// Name invented.
RwBool SetCarFxVertexADC(const RxPS2AllPipeData *pData, const RwInt8 *pADC, const RpMeshHeader *pHeader,
                        CarFxVertex *pVertex)
{
    return ApplyPS2VertexADC(pData, pADC, pHeader, pVertex);
}

extern "C" RwBool func_00393E18(RxPS2AllPipeData *pData);

// Names invented. These are the first and last callbacks in the car material template at 0x00627510.
RwBool CarFxMeshInstanceTest(RxPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool CarFxPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

// the materials' PDS pipeline (0x66C7F4), which CreatePipe builds ahead of ObjPipeline. Name invented
RxPipeline *CCustomCarEnvMapPipeline::MatPipeline;


extern PS2MaterialCluster D_00865330;
extern PS2MaterialCluster D_00865340;
extern PS2MaterialCluster D_00865350;
extern PS2MaterialCluster D_00865360;
extern const RwUInt32 D_00627510[];
extern const RwUInt32 vu_005DD5B0[];
extern const RwUInt32 *D_006275C0[16];

static const RwUInt32 VIF_UNPACK_V4_32 = 0xC;
static const RwUInt32 CAR_ENVMAP_MATERIAL_PIPELINE_ID = 0x53F20089;
static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;

// RenderWare Sky transform flags index the VU program table (stores at 0x50E630-0x50E6C4).
enum SkyTriangleTransform
{
    SKY_TRANSFORM_STRIP = 0,
    SKY_TRANSFORM_FOG = 1,
    SKY_TRANSFORM_CLIP = 2,
    SKY_TRANSFORM_LIST = 4,
    SKY_TRANSFORM_ORTHOGRAPHIC = 8
};

static inline void SetCarEnvMapFogVariants(RwUInt32 transform)
{
    D_006275C0[transform] = vu_005DD5B0;
    D_006275C0[transform | SKY_TRANSFORM_FOG] = vu_005DD5B0;
}

// The material pipeline definition at 0x00627510 selects the car environment-map VU program.
// Name invented.
RxPipeline *CreateCarEnvMapMaterialPipeline()
{
    SetCarEnvMapFogVariants(SKY_TRANSFORM_LIST);
    D_006275C0[SKY_TRANSFORM_STRIP | SKY_TRANSFORM_FOG] = vu_005DD5B0;
    SetCarEnvMapFogVariants(SKY_TRANSFORM_LIST | SKY_TRANSFORM_CLIP);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_STRIP | SKY_TRANSFORM_CLIP);

    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_LIST);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_STRIP);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_LIST | SKY_TRANSFORM_CLIP);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_STRIP | SKY_TRANSFORM_CLIP);

    // The default perspective strip has neither clipping nor fog enabled.
    D_006275C0[SKY_TRANSFORM_STRIP] = vu_005DD5B0;

    memcpy(&D_00865330, &D_00601590, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00865330, VifUnpackCommand(VIF_UNPACK_V4_16), 1);

    memcpy(&D_00865340, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00865340, VifUnpackCommand(VIF_UNPACK_V2_16), 1);

    memcpy(&D_00865350, &D_006015B0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00865350, VifUnpackCommand(VIF_UNPACK_V4_8), 1);

    memcpy(&D_00865360, &D_006015C0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(D_00865360, VifUnpackCommand(VIF_UNPACK_V4_32), 1);

    PS2PipelineRegistration registration;
    registration.pDefinition = D_00627510;
    registration.materialPipelineId = 0;
    registration.pipelineId = CAR_ENVMAP_MATERIAL_PIPELINE_ID;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(CAR_ENVMAP_MATERIAL_PIPELINE_ID);
}

extern "C" RwBool func_0050FE30(rwPS2AllPipeData *pData, RwMatrix **viewMatrix);

static const RwUInt32 CAR_ENVMAP_PDS_PIPELINE_ID = 0x53F20088;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

// The atomic PDS definition at 0x006275A0 is initialized when the material pipeline is available.
static inline RxPipeline *CreateCarEnvMapAtomicPipeline(RxPipeline *materialPipeline)
{
    if (!materialPipeline)
        return NULL;

    static PS2AtomicPipelineDefinition definition = {
        rwID_PDSPLUGIN, CAR_ENVMAP_PDS_PIPELINE_ID, func_0050FE30, NULL, materialPipeline
    };
    PS2PipelineRegistration registration;
    registration.pDefinition = &definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = CAR_ENVMAP_PDS_PIPELINE_ID;
    registration.definitionType = PS2_ATOMIC_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(CAR_ENVMAP_PDS_PIPELINE_ID);
}

RwBool CCustomCarEnvMapPipeline::CreatePipe()
{
    MatPipeline = CreateCarEnvMapMaterialPipeline();
    if (!MatPipeline)
        return FALSE;

    ObjPipeline = CreateCarEnvMapAtomicPipeline(MatPipeline);
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

// a tristripped geometry gets its ADC flags first
RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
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

RpMaterial *CCustomCarEnvMapPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    if (pMaterial && MatPipeline)
    {
        pMaterial->pipeline = MatPipeline;
        return pMaterial;
    }

    return NULL;
}
