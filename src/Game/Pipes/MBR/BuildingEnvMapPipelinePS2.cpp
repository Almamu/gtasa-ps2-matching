#include "CustomCarEnvMapPipeline.h"

#include <rpworld.h>

struct RxPS2AllPipeData;

extern "C" RwBool func_00393E18(RxPS2AllPipeData *pData);
extern "C" void func_005090C0(RxPS2AllPipeData *pData, const RwChar *pPipelineName);
extern "C" void func_00508F00();
extern const RwChar D_006293C0[]; // "CVBuildingDNEnvMapPipe"

// The day/night environment-map material pipeline registers these callbacks at 0x008A31F0, 0x008A31F8 and 0x008A3200.
// Callback names are invented.
RwBool BuildingDNEnvMapInstanceTest(RxPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool BuildingDNEnvMapInstance(RxPS2AllPipeData *pData)
{
    func_005090C0(pData, D_006293C0);
    return FALSE;
}

RwBool BuildingDNEnvMapPostMesh(RxPS2AllPipeData *)
{
    func_00508F00();
    return TRUE;
}

struct BuildingPipelineObjectData
{
    RwUInt8 reserved[8];
    RwObject *object;
};

extern RwFrame *D_0066C910;
extern RwObject *D_0066C914;
extern RwUInt32 D_0066C918;
extern RwMatrix D_0086BE00;

extern RwFrame *D_0066C930;
extern RwObject *D_0066C934;
extern RwUInt32 D_0066C938;
extern RwMatrix D_0086BE80;
// Name invented. The material bridge uses this matrix to transform environment-map normals.
template <RwFrame *&cachedFrame, RwObject *&cachedObject, RwUInt32 &cachedFrameId, RwMatrix &cachedMatrix>
static inline void GetBuildingEnvMapViewMatrixCached(const BuildingPipelineObjectData *pData, RwFrame *&pViewFrame, RwMatrix &outMatrix)
{
    RwObject *pObject;
    RwUInt32 renderFrame;
    RpClump *pClump;

    const RwUInt8 worldSectorType = 0xff;
    pClump = NULL;
    if (!pViewFrame)
        pViewFrame = RwCameraGetFrame(RWSRCGLOBAL(curCamera));
    pObject = pData->object;
    renderFrame = RWSRCGLOBAL(renderFrame);

    if (RwObjectGetType(pObject) != worldSectorType && (pClump = RpAtomicGetClump(reinterpret_cast<RpAtomic *>(pObject))))
        pObject = reinterpret_cast<RwObject *>(pClump);

    if (pObject != cachedObject || pViewFrame != cachedFrame || renderFrame != cachedFrameId)
    {
        const RwMatrix *pViewLTM = RwFrameGetLTM(pViewFrame);
        if (RwObjectGetType(pObject) != worldSectorType)
        {
            RwMatrix inverse;
            RwMatrixInvert(&inverse, pViewLTM);
            RwMatrix *pObjectLTM;
            if (pClump)
                pObjectLTM = RwFrameGetLTM(RpClumpGetFrame(pClump));
            else
                pObjectLTM = RwFrameGetLTM(RpAtomicGetFrame(pObject));
            RwMatrixMultiply(&cachedMatrix, pObjectLTM, &inverse);
        }
        else
        {
            RwMatrixInvert(&cachedMatrix, pViewLTM);
        }

        if ((cachedMatrix.flags & rwMATRIXTYPEMASK) != rwMATRIXTYPEORTHONORMAL)
            RwMatrixOrthoNormalize(&cachedMatrix, &cachedMatrix);

        if (pClump)
            cachedObject = reinterpret_cast<RwObject *>(pClump);
        else
            cachedObject = pObject;
        cachedFrameId = renderFrame;
        cachedFrame = pViewFrame;
    }

    outMatrix = cachedMatrix;
}


RwFrame *GetBuildingDNEnvMapViewMatrix(const BuildingPipelineObjectData *pData, RwFrame *pViewFrame, RwMatrix *pMatrix)
{
    GetBuildingEnvMapViewMatrixCached<D_0066C910, D_0066C914, D_0066C918, D_0086BE00>(pData, pViewFrame, *pMatrix);
    return pViewFrame;
}

RwFrame *GetBuildingEnvMapViewMatrix(const BuildingPipelineObjectData *pData, RwFrame *pViewFrame, RwMatrix *pMatrix)
{
    GetBuildingEnvMapViewMatrixCached<D_0066C930, D_0066C934, D_0066C938, D_0086BE80>(pData, pViewFrame, *pMatrix);
    return pViewFrame;
}

// The environment-map material pipeline registers the callbacks at 0x008A3140,
// 0x008A3148 and 0x008A3150. The callback names are invented.
extern const RwChar D_00629460[]; // "CVBuildingEnvMapPipe"

RwBool BuildingEnvMapInstanceTest(RxPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool BuildingEnvMapInstance(RxPS2AllPipeData *pData)
{
    func_005090C0(pData, D_00629460);
    return FALSE;
}

RwBool BuildingEnvMapPostMesh(RxPS2AllPipeData *)
{
    func_00508F00();
    return TRUE;
}

extern RxPipeline *D_0066C900;

RpMaterial *BuildingDNEnvMapMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && D_0066C900)
    {
        pMaterial->pipeline = D_0066C900;
        return pMaterial;
    }
    return NULL;
}

RwTexture *GetBuildingDNEnvMapTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (pData)
        return pData->pEnvTexture;
    return NULL;
}

RwTexture *GetBuildingEnvMapTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (pData)
        return pData->pEnvTexture;
    return NULL;
}

struct BuildingMatFXEnvMapData
{
    RwFrame *frame;
    RwTexture *texture;
};

extern RwInt32 MatFXMaterialDataOffset;

static inline void SetBuildingEnvMapTextureForMaterial(RpMaterial *pMaterial, RwTexture *pTexture)
{
    CustomEnvMapPipeMaterialData *pData = CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
    {
        if (!pTexture)
            pData->pEnvTexture = pMaterial
                ? (*RWPLUGINOFFSET(BuildingMatFXEnvMapData *, pMaterial, MatFXMaterialDataOffset))->texture : NULL;
        else
            pData->pEnvTexture = pTexture;
        RwTexture *pEnvTexture = pData->pEnvTexture;
        if (pEnvTexture)
        {
            RwTextureSetAddressing(pEnvTexture, rwTEXTUREADDRESSWRAP);
            RwTextureSetFilterMode(pEnvTexture, rwFILTERLINEAR);
        }
    }
}


void SetBuildingDNEnvMapTexture(RpMaterial *pMaterial, RwTexture *pTexture)
{
    SetBuildingEnvMapTextureForMaterial(pMaterial, pTexture);
}

void SetBuildingEnvMapTexture(RpMaterial *pMaterial, RwTexture *pTexture)
{
    SetBuildingEnvMapTextureForMaterial(pMaterial, pTexture);
}

#pragma push
#pragma auto_inline on
// These callbacks embed the shared mesh-cache and clip-mode helpers.
#pragma inline_depth(3)
#include "PS2BuildingAtomicSetup.h"

// Registered by the INIT pipeline definition at 0x008A3218. Name inferred.
RwBool BuildingDayNightEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}

// Registered by the INIT pipeline definition at 0x008A3168. Name inferred.
RwBool BuildingEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}
#pragma pop
