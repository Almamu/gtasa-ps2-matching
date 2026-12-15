// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>

#include "../Core/dma.h"
#include "MBR/CustomCarEnvMapPipeline.h"

class CVehicleModelInfo;
struct RxPS2AllPipeData;

// the dirt levels, from clean to the full grunge texture (name ours, not the original's (unconfirmed))
#define NUM_DIRT_TEXTURES 16

class CCarFXRenderer
{
    static RwTexture *ms_aDirtTextures[NUM_DIRT_TEXTURES];
public:
    static RwBool Initialise();
    static void PreRenderUpdate();  // Android's (the PS2's at 3c8d10)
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
    // PS2: the dirt level CVehicle::Render stores (167f50) for the car pipeline (4ffd30, 506de0): name invented
    static UInt8 ms_nDirtLevel;
};

// Real names unknown (invented): the PS2's other vehicle renderer, the unit between CFileLoader's and CMonsterTruck's
// (3c8cf0-3c9000), whose first function is CCarFXRenderer::RegisterPlugins. Its pipelines carry the ids 0x53f20084
// and 0x53f20086; CVehicleModelInfo::SetRenderPipelinesCB (28fba0) jumps to its atomic setup, where PC's calls
// CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB
class CVehicleRendererPS2
{
public:
    static RwBool Initialise();  // 0x0089D0C0
    static RwBool IsPipelineAttached(RpAtomic *pAtomic);  // 3c8d20
    static RpAtomic *AtomicSetup(RpAtomic *pAtomic, void *data);  // 3c8fa0
};

// Real names unknown (invented): the PS2's other vehicle pipeline, the unit after RenderWare's UV animation plugin
// (4ffce0-500700, VehiclePipelinePS2.cpp), whose render callback (4ffd30) draws with CCarFXRenderer::ms_nDirtLevel.
// CVehicleRendererPS2::AtomicSetup sets it up; its atomic and material setup are the car pipeline's (510250, 510300)
class CVehiclePipelinePS2
{
public:
    static RwBool CreatePipe();  // 0x0089D840
    static RxPipeline *ObjPipeline;  // 0x66C73C
    static RxPipeline *MatPipeline;  // 0x66C738
    static RpAtomic *CustomPipeAtomicSetup(RpAtomic *pAtomic);  // 500620
    static RpMaterial *CustomPipeMaterialSetup(RpMaterial *pMaterial);  // 5006d0
    static RwBool BridgeCallBack(RxPS2AllPipeData *pData);  // 4ffd30: name invented
    static RwBool EnvMapBridgeCallBack(RxPS2AllPipeData *pData);  // 506de0: name invented
};

// Real name unknown (invented): the PS2's fallback for the model infos' atomics none of the renderers above claims: an
// atomic with no skin gets the default pipeline (3aaea0, after FlagPipelineLightsChanged)
void SetDefaultAtomicPipeline(RpAtomic *pAtomic);
void SetDefaultMaterialPipeline(RpMaterial *pMaterial);

// PC's, where Android's CCarFXRenderer::PreRenderUpdate is: not in Android's source
void DoRWRenderHorizon();
