// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../../Game/Audio/AEUserRadioTrackManager.h"
#include "CustomBuildingPipeline.h"
#include "../PS2VertexADC.h"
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
