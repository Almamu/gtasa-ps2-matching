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
extern "C" RwMatrix *func_00335498(RwMatrix *out, const RwMatrix *in);

// Name invented. The material bridge uses this matrix to transform environment-map normals.
RwFrame *GetBuildingDNEnvMapViewMatrix(const BuildingPipelineObjectData *pData, RwFrame *pViewFrame, RwMatrix *pMatrix)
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

    if (pObject != D_0066C914 || pViewFrame != D_0066C910 || renderFrame != D_0066C918)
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
            RwMatrixMultiply(&D_0086BE00, pObjectLTM, &inverse);
        }
        else
        {
            RwMatrixInvert(&D_0086BE00, pViewLTM);
        }

        if ((D_0086BE00.flags & rwMATRIXTYPEMASK) != rwMATRIXTYPEORTHONORMAL)
            func_00335498(&D_0086BE00, &D_0086BE00);

        if (pClump)
            D_0066C914 = reinterpret_cast<RwObject *>(pClump);
        else
            D_0066C914 = pObject;
        D_0066C918 = renderFrame;
        D_0066C910 = pViewFrame;
    }

    *pMatrix = D_0086BE00;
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
