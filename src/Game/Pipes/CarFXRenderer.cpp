#include "CarFXRenderer.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "PS2VertexADC.h"
#include "MBR/PS2BuildingBridge.h"
#include "MBR/PS2BuildingAtomicSetup.h"
#include <rpskin.h>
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
#include "../RwStuff/PS2DefaultMaterialPipeline.h"
#include <string.h>
// FAKEMATCH (PC #4966): fxManager.h is read here only for its IL: the unit's functions then come after the precompiled
// CCustomCarEnvMapPipeline::SetEnvMapLightingMult and GetEnvMapLightingMult (5d5aa0, 5d5ab0), as the original's do
#include "../Effects/fxManager.h"

// The numbers left bare in this file (PC #4452) are Android's literals too: the dirt textures' white (255) and alpha
// byte (+ 3), and RemapDirt's 16 materials (PC's loop; Android has 64)

RwTexture *CCarFXRenderer::ms_aDirtTextures[NUM_DIRT_TEXTURES];

// RegisterPlugins is in the PS2's other vehicle renderer's unit (VehicleRendererPS2.cpp): PluginAttach (246660) calls
// it at 3c8cf0. This unit's first function (50e600) is Initialise, which CGame::InitialiseEssentialsAfterRW (init
// overlay, 88e3d8) calls; its CreatePipe is this unit's own pipeline setup (50e880)

// The rest of the PS2's car pipeline code (0x50EAA0-0x510330) is CCustomCarEnvMapPipeline's, in this unit: its PDS
// pipelines and their callbacks, then its atomic and material setup (0x510250, 0x510300)

struct CarFxVertex
{
    RwUInt16 position[3];
    RwUInt16 adc;
};

extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(RxPS2AllPipeData *pData);


PS2MaterialCluster gCarEnvMapPositionCluster;
PS2MaterialCluster gCarEnvMapTexCoordCluster;
PS2MaterialCluster gCarEnvMapNormalCluster;
PS2MaterialCluster gCarEnvMapWeightCluster;
extern const RwUInt32 vu_005DD5B0[];
extern const RwUInt32 vu_005DD580[];

// The car environment-map material pipeline's VU programs, one a sky transform (0x006275C0, the program table its VU
// code block at 0x006685D0 gives with 32 slots): CreateCarEnvMapMaterialPipeline sets the ones it draws with. Name
// invented
extern const RwUInt32 *gCarEnvMapVUPrograms[32];

// the program table's VU code block, which the material pipeline definition gives (0x6685D0, in .sdata). The
// struct's name is invented
struct PS2VU1CodeArray
{
    const RwUInt32 **programs;
    RwUInt32 numPrograms;
};
PS2VU1CodeArray gCarEnvMapVU1CodeArray = { gCarEnvMapVUPrograms, 32 };

extern "C" RwBool RpMeshPS2AllResEntryAllocCallBack();
RwBool CarFxInstanceCallBack(RxPS2AllPipeData *pData, void **clusterData, RwUInt32);

RwBool CarFxMeshInstanceTest(RxPS2AllPipeData *pData);
RwBool CarFxBridgeCallBack(RxPS2AllPipeData *pData);
RwBool CarFxPostMesh(RxPS2AllPipeData *);
// the car environment-map material pipeline (0x00627510), which CreateCarEnvMapMaterialPipeline registers. Name
// invented
static PS2DefaultMaterialPipelineDefinition carEnvMapMaterialDefinition = {
    rwID_PDSPLUGIN, 0x53F20089,
    {{&gCarEnvMapPositionCluster, 6}, {&gCarEnvMapTexCoordCluster, 7}, {&gCarEnvMapNormalCluster, 8},
     {&gCarEnvMapWeightCluster, 9}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}},  // (the last two slots unused: zero)
    {4, 4, 0x30, 0x10, 0xC0},
    (const RwUInt32 *)&gCarEnvMapVU1CodeArray,
    {(void (*)())CarFxMeshInstanceTest, (void (*)())RpMeshPS2AllResEntryAllocCallBack, (void (*)())CarFxInstanceCallBack,
     (void (*)())CarFxBridgeCallBack, (void (*)())CarFxPostMesh}
};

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
    gCarEnvMapVUPrograms[transform] = vu_005DD5B0;
    gCarEnvMapVUPrograms[transform | SKY_TRANSFORM_FOG] = vu_005DD5B0;
}

// a DMA quadword written a word at a time
union CarFxDmaPacket
{
    RwUInt128 qword;
    RwUInt32 word[4];
};

void SetSkinnedAtomicClipMode(RpAtomic *atomic, RwInt32 *clipMode);
RwBool SetupSkinnedAtomicLighting(rwPS2AllPipeData *pData);
extern "C" const RwMatrix *_rpSkinPrepareAtomicMatrix(RpAtomic *atomic, RpSkin *skin);

// RenderWare's skin plugin globals (_rpSkinGlobals, 0x006011C0) and the bone data its RpSkin starts with: the car
// callback reads the geometry's skin and its bone count straight from the plugin data (0x0050FE60), where the
// default skinned callback calls RpSkinGeometryGetSkin and RpSkinGetNumBones
struct CarFxSkinGlobals
{
    RwInt32 engineOffset;
    RwInt32 atomicOffset;
    RwInt32 geometryOffset;
};

struct CarFxSkinBoneData
{
    RwUInt32 numBones;
};

extern CarFxSkinGlobals _rpSkinGlobals;

#define CARFXSKINGEOMETRYGETDATA(geometry) ((RpSkin **)(((RwUInt8 *)(geometry)) + _rpSkinGlobals.geometryOffset))

extern "C" void _rpSkinWeightsInstancing(RpMesh *pMesh, const RpSkin *pSkin, void *pWeightCluster);

// a position in the car pipeline's fixed point (1/1024), rounded to the nearest. Name invented
static inline RwInt16 CarFxFixedPosition(RwReal value)
{
    RwInt16 fixed = (RwInt16)(1024.0f * value + 0.5f);
    if (fixed < 0)
        fixed--;
    return fixed;
}

// VU1 memory the car environment-map program takes the bone matrices at
static const RwUInt32 CAR_ENVMAP_BONE_MATRICES_VU_ADDR = 0x2D0;

static const RwUInt32 CAR_ENVMAP_PDS_PIPELINE_ID = 0x53F20088;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

RwBool CarEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix);
// The atomic PDS definition at 0x006275A0 is initialized when the material pipeline is available.
static inline RxPipeline *CreateCarEnvMapAtomicPipeline(RxPipeline *materialPipeline)
{
    if (!materialPipeline)
        return NULL;

    static PS2AtomicPipelineDefinition definition = {
        rwID_PDSPLUGIN, CAR_ENVMAP_PDS_PIPELINE_ID, CarEnvMapAtomicPipelineSetup, NULL, materialPipeline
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

// after CreateCarEnvMapAtomicPipeline's static definition's guard, where the original's .sbss has them
// the materials' PDS pipeline (0x66C7F4), which CreatePipe builds ahead of ObjPipeline (0x66C7F8), the atomics'. Names
// invented
RxPipeline *CCustomCarEnvMapPipeline::MatPipeline;
RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;

RwBool CCarFXRenderer::Initialise()
{
    if (!CCustomCarEnvMapPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

// defined after Initialise: the original's .data has the table after CreateCarEnvMapAtomicPipeline's static definition
// (0x006275A0), as Metrowerks writes a file's data in definition order
const RwUInt32 *gCarEnvMapVUPrograms[32] = {
    vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580,
    vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580, vu_005DD580
};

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

void DoRWRenderHorizon()
{
    CClouds::RenderHorizon();
}

// The material pipeline definition at 0x00627510 selects the car environment-map VU program.
// Name invented.
RxPipeline *CreateCarEnvMapMaterialPipeline()
{
    SetCarEnvMapFogVariants(SKY_TRANSFORM_LIST);
    gCarEnvMapVUPrograms[SKY_TRANSFORM_STRIP | SKY_TRANSFORM_FOG] = vu_005DD5B0;
    SetCarEnvMapFogVariants(SKY_TRANSFORM_LIST | SKY_TRANSFORM_CLIP);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_STRIP | SKY_TRANSFORM_CLIP);

    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_LIST);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_STRIP);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_LIST | SKY_TRANSFORM_CLIP);
    SetCarEnvMapFogVariants(SKY_TRANSFORM_ORTHOGRAPHIC | SKY_TRANSFORM_STRIP | SKY_TRANSFORM_CLIP);

    // The default perspective strip has neither clipping nor fog enabled.
    gCarEnvMapVUPrograms[SKY_TRANSFORM_STRIP] = vu_005DD5B0;

    memcpy(&gCarEnvMapPositionCluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gCarEnvMapPositionCluster, VifUnpackCommand(VIF_UNPACK_V4_16), 1);

    memcpy(&gCarEnvMapTexCoordCluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gCarEnvMapTexCoordCluster, VifUnpackCommand(VIF_UNPACK_V2_16), 1);

    memcpy(&gCarEnvMapNormalCluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gCarEnvMapNormalCluster, VifUnpackCommand(VIF_UNPACK_V4_8), 1);

    memcpy(&gCarEnvMapWeightCluster, &RxClPS2user4, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(gCarEnvMapWeightCluster, VifUnpackCommand(VIF_UNPACK_V4_32), 1);

    PS2PipelineRegistration registration;
    registration.pDefinition = &carEnvMapMaterialDefinition;
    registration.materialPipelineId = 0;
    registration.pipelineId = CAR_ENVMAP_MATERIAL_PIPELINE_ID;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(CAR_ENVMAP_MATERIAL_PIPELINE_ID);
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

// The PS2's sets each material's pipe and the textures' filtering up before the atomic's pipe (0x50E940-0x50EA30),
// and its atomic callback has the setup inlined (0x50E9A0)
static RpMaterial *customCarPipelineSetupMaterialCB(RpMaterial *pMaterial, void *data)
{
    return CCarFXRenderer::CustomCarPipeMaterialSetup(pMaterial, data);
}

#pragma push
#pragma auto_inline on
RpAtomic *CCarFXRenderer::CustomCarPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), customCarPipelineSetupMaterialCB, NULL);
    SetFilterModeOnAtomicsTextures(pAtomic, rwFILTERLINEAR);
    return CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(pAtomic);
}
#pragma pop

#pragma push
#pragma auto_inline on
static RpAtomic *customCarPipelineSetupAtomicCB(RpAtomic *pAtomic, void *data)
{
    return CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
}
#pragma pop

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

// Name invented.
RwBool SetCarFxVertexADC(const RxPS2AllPipeData *pData, const RwInt8 *pADC, const RpMeshHeader *pHeader,
                        CarFxVertex *pVertex)
{
    return ApplyPS2VertexADC(pData, pADC, pHeader, pVertex);
}

// The car material pipeline's instance callback (the third callback of the template at 0x00627510): the mesh's
// positions in fixed point, its texture coordinates in 4.12, its normals in bytes, the skin's weights and the ADC
// flags. Name invented
RwBool CarFxInstanceCallBack(RxPS2AllPipeData *pData, void **clusterData, RwUInt32)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;
    BuildingInstanceMorphTargets *pMorphTargets = (BuildingInstanceMorphTargets *)(*pData->cacheEntryRef + 1);
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    RwUInt32 flags = RpGeometryGetFlags(pGeometry);
    const RpMesh *pMesh = pData->mesh;

    pMorphTargets->startMorphTarget = pAtomic->interpolator.startMorphTarget;
    pMorphTargets->endMorphTarget = pAtomic->interpolator.endMorphTarget;
    pMorphTargets->numMorphTargets = pGeometry->numMorphTargets;

    CarFxVertex *pPositions = (CarFxVertex *)clusterData[0];
    RpMorphTarget *pMorphTarget = &pGeometry->morphTarget[pAtomic->interpolator.startMorphTarget];
    RwInt16 *pTexCoords = (RwInt16 *)clusterData[1];
    RwInt8 *pNormals = (RwInt8 *)clusterData[2];
    void *pWeights = clusterData[3];

    // the morph targets a second time (0x0050EB9C), as the game writes them
    pMorphTargets->startMorphTarget = pAtomic->interpolator.startMorphTarget;
    pMorphTargets->endMorphTarget = pAtomic->interpolator.endMorphTarget;
    pMorphTargets->numMorphTargets = pGeometry->numMorphTargets;

    RwInt16 *pVertex = (RwInt16 *)pPositions;
    RpMorphTarget *pVertexMorphTarget = &pGeometry->morphTarget[pAtomic->interpolator.startMorphTarget];
    const RwV3d *pVertices = pVertexMorphTarget->verts;
    const RwImVertexIndex *pIndex = pMesh->indices;
    RwInt32 numIndices = pMesh->numIndices;
    for (RwInt32 i = 0; i < numIndices; i++)
    {
        const RwV3d *pPos = &pVertices[*pIndex];
        *pVertex++ = CarFxFixedPosition(pPos->x);
        *pVertex++ = CarFxFixedPosition(pPos->y);
        *pVertex++ = CarFxFixedPosition(pPos->z);
        // TODO(#1452) as in BuildingInstanceCallBack: the index steps ahead of the padding's store (0x0050ECC0)
        pIndex++;
        *pVertex++ = 0;
    }

    if (flags & rpGEOMETRYTEXTURED)
    {
        const RwTexCoords *pUVs = pGeometry->texCoords[0];
        const RwImVertexIndex *pUVIndex = pMesh->indices;
        RwInt32 numUVs = pMesh->numIndices;
        for (RwInt32 i = 0; i < numUVs; i++)
        {
            const RwTexCoords *pUV = &pUVs[*pUVIndex++];
            *pTexCoords++ = (RwInt16)(4096.0f * pUV->u);
            *pTexCoords++ = (RwInt16)(4096.0f * pUV->v);
        }
    }

    if (flags & rpGEOMETRYNORMALS)
    {
        const RwV3d *pNormalArray = pMorphTarget->normals;
        const RwImVertexIndex *pNormalIndex = pMesh->indices;
        RwInt32 numNormals = pMesh->numIndices;
        for (RwInt32 i = 0; i < numNormals; i++)
        {
            const RwV3d *pNormal = &pNormalArray[*pNormalIndex++];
            *pNormals++ = (RwInt8)(127.0f * pNormal->x);
            *pNormals++ = (RwInt8)(127.0f * pNormal->y);
            *pNormals++ = (RwInt8)(127.0f * pNormal->z);
            *pNormals++ = 0;
        }
    }
    else
    {
        RwUInt32 *pNormalWords = (RwUInt32 *)pNormals;
        RwInt32 numNormals = pMesh->numIndices;
        for (RwInt32 i = 0; i < numNormals; i++)
            *pNormalWords++ = 0;
    }

    _rpSkinWeightsInstancing(pData->mesh, *CARFXSKINGEOMETRYGETDATA(pGeometry), pWeights);

    const RwInt8 *pADC = (const RwInt8 *)ADCGeometryGetFlags(pGeometry);
    if (pADC)
        SetCarFxVertexADC(pData, pADC, pGeometry->mesh, pPositions);
    return TRUE;
}

// The car material pipeline's bridge callback (the fourth callback of the template at 0x00627510): RenderWare's
// default bridge, as the building pipelines' have it, with room for VU1's constants left in the VIF uploads it
// starts. Name invented
RwBool CarFxBridgeCallBack(RxPS2AllPipeData *pData)
{
    BuildingBridgeTexture(pData);

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 15;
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

    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    return BuildingBridgeEnd(pData);
}

// Names invented. These are the first and last callbacks in the car material template at 0x00627510.
RwBool CarFxMeshInstanceTest(RxPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool CarFxPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

// Sends the skinned atomic's bone matrices to VU1 memory at vuAddr: a DMA CNT tag with STCYCL 4/4 and an UNPACK
// V4-32 of the matrices, then the matrices themselves (0x0050FE30's last call). Name invented. The packet's open is
// a byte, masked in v0 and left there for the return (0x0050FBD4); the caller ignores it. The DMA pointer is read
// before the tag's words are written (the words' order in the game's schedule, 0x0050FBDC, follows from that)
RwBool8 UploadCarFxBoneMatrices(const RwMatrix *pMatrices, RwInt32 numMatrices, RwUInt32 vuAddr)
{
    RwInt32 numQW = numMatrices * 4;
    RwBool8 bOpened = _rwDMAOpenVIFPkt(0, numQW + 2);
    if (bOpened)
    {
        RwUInt128 *pDma = _rwDMAPktPtr;
        CarFxDmaPacket packet;
        packet.word[0] = numQW | 0x10000000L;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = (((numQW & 0xFF) << 16) | 0x6C000000L) | (long)vuAddr;
        *pDma++ = packet.qword;
        for (RwInt32 i = 0; i < numMatrices; i++)
        {
            RwUInt128 q1 = ((const RwUInt128 *)pMatrices)[1];
            RwUInt128 q2 = ((const RwUInt128 *)pMatrices)[2];
            RwUInt128 q3 = ((const RwUInt128 *)pMatrices)[3];
            RwUInt128 q0 = ((const RwUInt128 *)pMatrices)[0];
            pMatrices++;
            *pDma++ = q0;
            *pDma++ = q1;
            *pDma++ = q2;
            *pDma++ = q3;
        }
        _rwDMAPktPtr = pDma;
    }
    return bOpened;
}

// The car environment-map atomic pipeline's setup callback (the PDS definition at 0x006275A0). Name invented. The
// building callback's (SetupBuildingAtomic) with the skinned clip test and lighting, then the bones' matrices sent to
// VU1, as the default skinned pipeline's (DefaultSkinAtomicPipelineSetup) does
RwBool CarEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    RpAtomic *atomic = pData->atomic;
    RpSkin *skin = *CARFXSKINGEOMETRYGETDATA(RpAtomicGetGeometry(atomic));
    RwUInt32 numBones = ((CarFxSkinBoneData *)skin)->numBones;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    pData->meshState = geometry->mesh;
    if (RpGeometryGetNumMorphTargets(geometry) != 1)
        pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)atomic + meshCacheAtomicOffset), geometry);
    else
        pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)geometry + meshCacheGeometryOffset), geometry);

    if (pData->meshState->numMeshes <= 0)
        return FALSE;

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
    SetSkinnedAtomicClipMode(atomic, &clipMode);
    const RwUInt32 flags = pData->meshState->flags;
    const RwInt32 mode = clipMode;
    if ((flags & 1) == 1)
    {
        pData->primitiveGroupSize = 4;
        pData->vifFlags = skyTransType;
    }
    else if ((flags & 0xFF) == 0 || (flags & 2) == 2)
    {
        pData->primitiveGroupSize = 3;
        pData->vifFlags = skyTransType | 4;
    }
    else if ((flags & 0x10) == 0x10)
    {
        pData->primitiveGroupSize = 4;
        pData->vifFlags = skyTransType;
    }
    else if ((flags & 8) == 8)
    {
        pData->primitiveGroupSize = 2;
        pData->vifFlags = skyTransType | 0x10;
    }
    else
    {
        pData->primitiveGroupSize = 1;
        pData->vifFlags = skyTransType | 0x14;
    }
    if (mode != 2)
        pData->vifFlags |= 2;

    pData->modulateMaterialColour = (RpGeometryGetFlags(RpAtomicGetGeometry(atomic)) &
        rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
    SetupSkinnedAtomicLighting(pData);
    UploadCarFxBoneMatrices(_rpSkinPrepareAtomicMatrix(atomic, skin), numBones, CAR_ENVMAP_BONE_MATRICES_VU_ADDR);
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

RpMaterial *CCustomCarEnvMapPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    if (pMaterial && MatPipeline)
    {
        pMaterial->pipeline = MatPipeline;
        return pMaterial;
    }

    return NULL;
}
