#pragma once

#include <rwcore.h>
#include <rpworld.h>

// the pipeline's ID (GetPipelineID) (name ours, not the original's (unconfirmed))
#define CUSTOM_BUILDING_PIPE_ID 0x53F2009C

class CCustomBuildingPipeline
{
    friend RpMaterial *CustomBuildingMaterialSetupCB(RpMaterial *, void *);
    friend class CCustomBuildingRenderer;  // the PS2's material callback (4bfdb0) calls CustomPipeMaterialSetup
    static RxPipeline *ObjPipeline;
    // the PS2's: the materials' PDS pipeline (0x66C628). Name invented
    static RxPipeline *MatPipeline;
public:
    CCustomBuildingPipeline();
    ~CCustomBuildingPipeline();
    static RwBool CreatePipe();
    static void DestroyPipe();
    static RpAtomic *CustomPipeAtomicSetup(RpAtomic *pAtomic);
private:
    static RpMaterial *CustomPipeMaterialSetup(RpMaterial *pMaterial);
public:
    static void SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture);
    static RwTexture *GetFxEnvTexture(RpMaterial *pMaterial);
    static void SetFxEnvShininess(RpMaterial *pMaterial, float envShininess);
    static float GetFxEnvShininess(RpMaterial *pMaterial);
    static void SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY);
    static float GetFxEnvScaleX(RpMaterial *pMaterial);
    static float GetFxEnvScaleY(RpMaterial *pMaterial);
    static void SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY);
    static float GetFxEnvTransSclX(RpMaterial *pMaterial);
    static float GetFxEnvTransSclY(RpMaterial *pMaterial);
private:
    static void CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);
    static RxPipeline *CreateCustomObjPipe();
};
