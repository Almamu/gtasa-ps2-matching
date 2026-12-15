// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../../Game/Audio/AEUserRadioTrackManager.h"
#include "CustomBuildingPipeline.h"
#include "../PS2VertexADC.h"
#include "PS2BuildingBridge.h"
#include <rpadc.h>
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../../RenderWare/plugin/matfx/effectPipes.h"

// (the PC's d3d9.h and RenderWare's D3D9 driver header are gone: Direct3D only)

// The numbers left bare in this file (#4452) are Android's literals too: the vertex declaration's 5 elements (four and
// D3DDECL_END), the environment map's 4 x 4 matrix and its diagonal, the specular level's byte (255) and the texture
// factor's full alpha (0xFF000000).

RxPipeline *CCustomBuildingPipeline::ObjPipeline;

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

extern "C" RwBool func_00393E18(RxPS2AllPipeData *pData);

// Names invented. Callbacks for the building material pipeline.
RwBool SetBuildingVertexADC(const RxPS2AllPipeData *pData, const RwInt8 *pADC,
                            const RpMeshHeader *pHeader, BuildingVertex *pVertex)
{
    return ApplyPS2VertexADC(pData, pADC, pHeader, pVertex);
}

RwBool BuildingMeshInstanceTest(RxPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool BuildingPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}


extern "C" RwRGBA gBuildingAmbientColour;

// The building material pipeline's bridge callback (the fourth callback of the template at 0x008A2F70): VU1 gets the
// ambient colour. Name invented
RwBool BuildingBridgeCallBack(RxPS2AllPipeData *pData)
{
    BuildingBridgeTexture(pData);

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 17;
        RwUInt32 numExtraQW = 1;
        func_0034E968(0, numInitialQW + 2 + numExtraQW);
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

        pDma = D_0066C270;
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
        D_0066C270 = pDma;
    }

    return BuildingBridgeEnd(pData);
}

// the morph targets the instance data was made from, after the signature (BuildingMeshInstance in
// PS2BuildingAtomicSetup.h). Name invented
struct BuildingInstanceMorphTargets
{
    RwUInt32 reserved0[9];
    RwInt32 startMorphTarget;
    RwInt32 endMorphTarget;
    RwInt32 numMorphTargets;
};

// a position in the building pipeline's fixed point (1/128), rounded to the nearest. Name invented
static inline RwInt16 BuildingFixedPosition(RwReal value)
{
    RwInt16 fixed = (RwInt16)(128.0f * value + 0.5f);
    if (fixed < 0)
        fixed--;
    return fixed;
}

// The building material pipeline's instance callback (the third callback of the template at 0x008A2F70): the mesh's
// positions in fixed point, its texture coordinates in 4.12 and its prelit colours, kept under 230, with the ADC
// flags. Name invented. Not matched yet: the instructions are the game's, but the registers differ (the atomic is t3
// in the game, 0x004BE9EC, and the geometry s1) and the colour packing is scheduled differently (0x004BEE48)
RwBool BuildingInstanceCallBack(RxPS2AllPipeData *pData, void **clusterData, RwUInt32)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;
    RwResEntry **ppEntry = pData->cacheEntryRef;
    const RpMesh *pMesh = pData->mesh;
    BuildingVertex *pPositions = (BuildingVertex *)clusterData[0];
    RwInt16 *pTexCoords = (RwInt16 *)clusterData[1];
    RwUInt32 *pColours = (RwUInt32 *)clusterData[2];
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    RwUInt32 flags = RpGeometryGetFlags(pGeometry);

    BuildingInstanceMorphTargets *pMorphTargets = (BuildingInstanceMorphTargets *)(*ppEntry + 1);
    pMorphTargets->startMorphTarget = pAtomic->interpolator.startMorphTarget;
    pMorphTargets->endMorphTarget = pAtomic->interpolator.endMorphTarget;
    pMorphTargets->numMorphTargets = pGeometry->numMorphTargets;

    const RwV3d *pVertices = pGeometry->morphTarget[pAtomic->interpolator.startMorphTarget].verts;
    RwInt16 *pVertex = (RwInt16 *)pPositions;
    const RwImVertexIndex *pIndex = pMesh->indices;
    RwInt32 numIndices = pMesh->numIndices;
    for (RwInt32 i = 0; i < numIndices; i++, pIndex++)
    {
        const RwV3d *pPos = &pVertices[*pIndex];
        *pVertex++ = BuildingFixedPosition(pPos->x);
        *pVertex++ = BuildingFixedPosition(pPos->y);
        *pVertex++ = BuildingFixedPosition(pPos->z);
        *pVertex++ = 0;
    }

    if (flags & rpGEOMETRYTEXTURED)
    {
        const RwTexCoords *pUVs = pGeometry->texCoords[0];
        pIndex = pMesh->indices;
        numIndices = pMesh->numIndices;
        for (RwInt32 i = 0; i < numIndices; i++)
        {
            const RwTexCoords *pUV = &pUVs[*pIndex++];
            *pTexCoords++ = (RwInt16)(4096.0f * pUV->u);
            *pTexCoords++ = (RwInt16)(4096.0f * pUV->v);
        }
    }

    pIndex = pMesh->indices;
    numIndices = pMesh->numIndices;
    if (flags & rpGEOMETRYPRELIT)
    {
        const RwRGBA *pPrelit = pGeometry->preLitLum;
        for (RwInt32 i = 0; i < numIndices; i++, pIndex++)
        {
            const RwRGBA *pColour = &pPrelit[*pIndex];
            RwInt32 green = pColour->green;
            if (green > 230)
                green = 230;
            RwInt32 red = pColour->red;
            if (red > 230)
                red = 230;
            RwInt32 blue = pColour->blue;
            if (blue > 230)
                blue = 230;
            *pColours++ = (RwUInt8)red | ((RwUInt8)green << 8) | ((RwUInt8)blue << 16) | (pColour->alpha << 24);
        }
    }
    else
    {
        for (RwInt32 i = 0; i < numIndices; i++)
            *pColours++ = 0xFFFFFFFF;
    }

    const RwInt8 *pADC = (const RwInt8 *)func_0048D6A0(pGeometry);
    if (pADC)
        SetBuildingVertexADC(pData, pADC, pGeometry->mesh, pPositions);
    return TRUE;
}
