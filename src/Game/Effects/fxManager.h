// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>

#include "../Core/dma.h"
#include "fxList.h"
#include "fxMem.h"
#include "fxSystem.h"

// names ours, not the original's (unconfirmed)
// 800 on the PS2: FxManager_c::Init's new[] is 800 * 60 + 16 bytes (0x3D4110)
#define FX_NUM_EMITTER_PARTICLES 800  // the particles all emitters share
// a random float in [-1, 1), as the effects write it (needs rand from stdlib.h). Its own parentheses are what
// FxInfoNoise_c::GetValue and FxInfoJitter_c::GetValue need (PC #1766), and the other matched users take it too; the
// product's own parentheses are what FxEmitter_c::CreateParticle (4a2580) and FxInfoGroundCollide_c::GetValue (4a7100),
// both matched now, need: Android's `(rand() % 10000) * 0.0002f - 1.0f` leaves them 33 bytes off
#define FX_RAND_SIGNED() (((rand() % 10000) * 0.0002f) - 1.0f)

class FxEmitterPrt_c;
class Particle_c;

// 0xbc bytes: FxSphere_c::operator new takes g_fxMan.m_fxMemPool at 0xac
class FxManager_c
{
    // the particles come from, and go back to, the manager
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;
    // the wind's direction and strength are the manager's
    friend class FxInfoWind_c;

    List_c m_fxSystemBPList;
    List_c m_fxSystemList;
    FxEmitterPrt_c *m_emitterParticles;
    List_c m_emitterParticleList;
    int32 m_txdIndex;
    RwV3d *m_windDir;
    float *m_windStrength;
    FxFrustumInfo_c m_frustumInfo;
    // PC's temporary matrix stack (m_currTempMatrix, m_pFxMatrices[8], FxRwMatrixCreate/Destroy) isn't the PS2's:
    // m_fxMemPool is at 136 (FxManager_c::Init, 0x3D4110) and the callers use a matrix on the stack
    // (FxSystem_c::Update, 0x3D5F20)
public:
    FxMemoryPool_c m_fxMemPool;
    bool8 m_foundHeatHazeInfo;
    FxManager_c();
    ~FxManager_c();
    bool8 Init();
    void Exit();
    void Update(RwCamera *camPtr, float deltaTime);
    void Render(RwCamera *camPtr, bool8 doHeatHaze);
    bool8 LoadFxProject(char *filename);
    void UnloadFxProject();
    FxSystem_c *CreateFxSystem(char *bpName, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(char *bpName, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystem_c *CreateFxSystem(FxSystemBP_c *fxSysBPPtr, RwV3d *offsetPos, RwMatrix *parentMat, bool8 forceCreation);
    void DestroyFxSystem(FxSystem_c *fxSysPtr);
    void DestroyAllFxSystems();
    FxSystemBP_c *FindFxSystemBP(char *name);
    void SetWindData(RwV3d *dir, float *strength);
    FxFrustumInfo_c *GetFrustumInfo();
private:
    bool8 ShouldCreate(FxSystemBP_c *fxSysBPPtr, RwMatrix *offsetMat, RwMatrix *parentMat, bool8 forceCreation);
    FxSystemBP_c *LoadFxSystemBP(char *filename, s_native fileId);
    Particle_c *GetParticle(int8 primType);
    void ReturnParticle(FxEmitterPrt_c *prtPtr);
    void CalcFrustumInfo(RwCamera *camPtr);
    void FreeUpParticle();
};

extern FxManager_c g_fxMan;
