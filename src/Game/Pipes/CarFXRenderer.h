// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>

#include "../Core/dma.h"
#include "MBR/CustomCarEnvMapPipeline.h"

class CVehicleModelInfo;

// the dirt levels, from clean to the full grunge texture (name ours, not the original's (unconfirmed))
#define NUM_DIRT_TEXTURES 16

class CCarFXRenderer
{
    static RwTexture *ms_aDirtTextures[NUM_DIRT_TEXTURES];
public:
    static RwBool Initialise();
    static RwBool RegisterPlugins();
    static void Shutdown();
    static RpClump *CustomCarPipeClumpSetup(RpClump *pClump);
    static RpAtomic *CustomCarPipeAtomicSetup(RpAtomic *pAtomic);
    static RpMaterial *CustomCarPipeMaterialSetup(RpMaterial *pMaterial, void *data);  // the PS2's
    static RwBool IsCCPCPipelineAttached(RpAtomic *pAtomic);
    static RpAtomic *SetCustomFXAtomicRenderPipelinesVMICB(RpAtomic *pAtomic, void *pData);
    // inline on the PS2: CRenderer::SetupVehiclePedLights stores the multiplier itself (0x2704e4), and the game has no
    // out-of-line copy
    static void SetFxEnvMapLightMult(float m) { CCustomCarEnvMapPipeline::SetEnvMapLightingMult(m); }
    static float GetFxEnvMapLightMult();
    static RwBool InitialiseDirtTexture();
    static void RemapDirt(CVehicleModelInfo *pModelInfo, UInt32 dirtLevel);
private:
    static RpMaterial *MaterialRemapDirtCB(RpMaterial *pMaterial, void *pData);
    static RpAtomic *AtomicRemapDirtCB(RpAtomic *pAtomic, void *pData);
};

// PC's, where Android's CCarFXRenderer::PreRenderUpdate is: not in Android's source
void DoRWRenderHorizon();
