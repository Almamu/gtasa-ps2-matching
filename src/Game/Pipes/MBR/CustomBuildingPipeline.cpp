// FAKEMATCH (PC #4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of
// its own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (PC #4885)
#include "../../../Game/Audio/AEUserRadioTrackManager.h"
#include "CustomBuildingPipeline.h"
#include "../PS2VertexADC.h"
#include "PS2BuildingBridge.h"
#include <rpadc.h>
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../../RenderWare/plugin/matfx/effectPipes.h"
#include "../../RwStuff/PS2MaterialPipeline.h"

// (the PC's d3d9.h and RenderWare's D3D9 driver header are gone: Direct3D only)

// The numbers left bare in this file (PC #4452) are Android's literals too: the vertex declaration's 5 elements (four
// and D3DDECL_END), the environment map's 4 x 4 matrix and its diagonal, the specular level's byte (255) and the
// texture factor's full alpha (0xFF000000).

// the materials' PDS pipeline (0x66C628) and the atomics' (names invented)
RxPipeline *CCustomBuildingPipeline::MatPipeline;
RxPipeline *CCustomBuildingPipeline::ObjPipeline;
// the ambient colour the building bridge gives VU1 (0x668118), which CustomBuildingRenderer.cpp's
// UpdateBuildingAmbientColours sets
extern "C" RwRGBA gBuildingAmbientColour = { 255, 255, 255, 255 };

extern const RwUInt32 vu_005D8120[];

// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: BuildingPipelines_overlay.cpp's material pipeline function sets the programs it draws with
const RwUInt32 *gBuildingVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

// the material pipeline's clusters (BuildingPipelines_overlay.cpp sets them up)
PS2MaterialCluster gBuildingPositionCluster;
PS2MaterialCluster gBuildingTexCoordCluster;
PS2MaterialCluster gBuildingColourCluster;

// 0x5D7360 and 0x5D7370, filed under CustomBuildingDNPipeline.cpp's chunk: cl emits a function that calls one defined
// further down after it, so CreatePipe, CustomPipeMaterialSetup and CustomPipeAtomicSetup come out last and these two
// first, right before DestroyPipe
CCustomBuildingPipeline::CCustomBuildingPipeline()
{
}

CCustomBuildingPipeline::~CCustomBuildingPipeline()
{
}

RwBool CCustomBuildingPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

void CCustomBuildingPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

// (CustomPipeMaterialSetup and CustomPipeAtomicSetup are the PS2's own, in CustomBuildingRenderer.cpp's unit
// (0x4BFC20, 0x4BFCD0): PC's set the materials' env map passes up and the atomic's Direct3D pipeline)

// (the PC's Direct3D pipeline is gone: its instance, reinstance and render callbacks and CreateCustomObjPipe)

// the material's MatFX environment map texture (its second pass's). cl gives the out-of-line copy (0x5D7B40) its argument
// in eax
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    rpMatFXMaterialData *pMaterialData = *MATFXMATERIALGETDATA(pMaterial);

    RwTexture *envTexture = pMaterialData->data[rpSECONDPASS].data.envMap.texture;
    return envTexture;
}

void CCustomBuildingPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    // PC's is shaped like Android's CCustomCarEnvMapPipeline::SetFxEnvTexture (the texture read back from pData) and sets
    // the addressing before the filter mode
    if (fxTexture)
        pData->pEnvTexture = fxTexture;
    else
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomBuildingPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomBuildingPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(RxPS2AllPipeData *pData);

// Names invented. Callbacks for the building material pipeline.
RwBool SetBuildingVertexADC(const RxPS2AllPipeData *pData, const RwInt8 *pADC,
                            const RpMeshHeader *pHeader, BuildingVertex *pVertex)
{
    return ApplyPS2VertexADC(pData, pADC, pHeader, pVertex);
}

// The building material pipeline's instance callback (the third callback of the template at 0x008A2F70): the mesh's
// positions in fixed point, its texture coordinates in 4.12 and its prelit colours, kept under 230, with the ADC
// flags. Name invented
RwBool BuildingInstanceCallBack(RxPS2AllPipeData *pData, void **clusterData, RwUInt32)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;
    BuildingInstanceMorphTargets *pMorphTargets = (BuildingInstanceMorphTargets *)(*pData->cacheEntryRef + 1);
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    RwUInt32 flags = RpGeometryGetFlags(pGeometry);
    const RpMesh *pMesh = pData->mesh;
    BuildingVertex *pPositions = (BuildingVertex *)clusterData[0];
    RwInt16 *pTexCoords = (RwInt16 *)clusterData[1];
    RwUInt32 *pColours = (RwUInt32 *)clusterData[2];

    pMorphTargets->startMorphTarget = pAtomic->interpolator.startMorphTarget;
    pMorphTargets->endMorphTarget = pAtomic->interpolator.endMorphTarget;
    pMorphTargets->numMorphTargets = pGeometry->numMorphTargets;

    RwInt16 *pVertex = (RwInt16 *)pPositions;
    RpMorphTarget *pMorphTarget = &pGeometry->morphTarget[pAtomic->interpolator.startMorphTarget];
    const RwV3d *pVertices = pMorphTarget->verts;
    const RwImVertexIndex *pIndex = pMesh->indices;
    RwInt32 numIndices = pMesh->numIndices;
    for (RwInt32 i = 0; i < numIndices; i++)
    {
        const RwV3d *pPos = &pVertices[*pIndex];
        *pVertex++ = BuildingFixedPosition(pPos->x);
        *pVertex++ = BuildingFixedPosition(pPos->y);
        *pVertex++ = BuildingFixedPosition(pPos->z);
        // TODO(#1452) the index steps ahead of the padding's store: the game increments it before the vertex pointer's
        // last step (0x004BEB30), which a for-loop increment after the body doesn't give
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

    const RwRGBA *pPrelit = pGeometry->preLitLum;
    const RwImVertexIndex *pColourIndex = pMesh->indices;
    RwInt32 numColours = pMesh->numIndices;
    if (flags & rpGEOMETRYPRELIT)
    {
        for (RwInt32 i = 0; i < numColours; i++, pColourIndex++)
        {
            const RwRGBA *pColour = &pPrelit[*pColourIndex];
            RwInt32 green = pColour->green > 230 ? 230 : pColour->green;
            RwInt32 red = pColour->red > 230 ? 230 : pColour->red;
            RwInt32 blue = pColour->blue > 230 ? 230 : pColour->blue;
            *pColours++ = (RwUInt8)red | ((RwUInt8)green << 8) | ((RwUInt8)blue << 16) | (pColour->alpha << 24);
        }
    }
    else
    {
        for (RwInt32 i = 0; i < numColours; i++)
            *pColours++ = 0xFFFFFFFF;
    }

    const RwInt8 *pADC = (const RwInt8 *)ADCGeometryGetFlags(pGeometry);
    if (pADC)
        SetBuildingVertexADC(pData, pADC, pGeometry->mesh, pPositions);
    return TRUE;
}

// The building material pipeline's bridge callback (the fourth callback of the template at 0x008A2F70): VU1 gets the
// ambient colour. Name invented
RwBool BuildingBridgeCallBack(RxPS2AllPipeData *pData)
{
    BuildingBridgeTexture(pData);

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 17;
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

    // the ambient colour
    {
        RwUInt128 *pDma;
        BuildingDmaPacket packet;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the constants to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = 0x6C0103CF;
        *pDma++ = packet.qword;

        packet.real[0] = gBuildingAmbientColour.red / 255.1f;
        packet.real[1] = gBuildingAmbientColour.green / 255.1f;
        packet.real[2] = gBuildingAmbientColour.blue / 255.1f;
        packet.word[3] = 0;
        *pDma++ = packet.qword;
        _rwDMAPktPtr = pDma;
    }

    BuildingBridgeMaterial(pData);
    BuildingBridgeCameraSwitch();
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    return BuildingBridgeEnd(pData);
}

RwBool BuildingMeshInstanceTest(RxPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool BuildingPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

