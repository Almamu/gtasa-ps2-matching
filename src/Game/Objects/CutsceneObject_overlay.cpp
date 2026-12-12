#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/ModelIds.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Renderer/CutsceneShadow.h"
#include "../RwStuff/handy.h"
#include "CutsceneObject.h"

void CCutsceneObject::CreateShadow()
{
    if (m_nModelIndex >= 0 && m_nModelIndex < MODEL_CUTOBJ01)
    {
        m_pShadow = new CCutsceneShadow;
        if (!m_pShadow->IsCreated())
            m_pShadow->Create(GetRwObject(), 5, false, 2, false);
    }
}

void CCutsceneObject::SetModelIndex(uint32 index)
{
    CEntity::SetModelIndex(index);

    if (RwObjectGetType(m_pRwObject) == rpCLUMP)
    {
        RpAnimBlendClumpInit((RpClump *)m_pRwObject);
        RPANIMBLENDCLUMPDATAPTR(m_pRwObject)->SetVelocityPtr((float *)&m_vecMoveSpeed);
        RPANIMBLENDCLUMPDATAPTR(m_pRwObject)->SetExtract3dVelocity(true);

    }

    CModelInfo::GetModelInfo(index)->SetAlpha(255);
}

// Inferred name for the main executable's cutscene shadow submission routine.
extern void StoreCutsceneShadow(CEntity *entity, float displacementX, float displacementY, float frontX, float frontY,
                                float sideX, float sideY);
extern void StoreVisiblePedShadow(CEntity *entity, float displacementX, float displacementY, float frontX, float frontY,
                                  float sideX, float sideY);

void CCutsceneObject::PreRender()
{
    if (m_boneIndex)
    {
        if (m_pObj)
        {
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromClump((RpClump *)m_pObj->GetRwObject());
            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
            GetMatrix() = pMatrix;
        }
        else
        {
            GetMatrix() = RwFrameGetLTM(m_pFrame);
        }

        if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            RpClump *pClump = (RpClump *)m_pRwObject;
            if (IsClumpSkinned(pClump))
            {
                RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
                CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
                RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
                pGeom->morphTarget->boundingSphere.center = pAnimBlendClump->GetFrameDataArray()->pStdKeyFrame->t;
            }
        }
    }

    if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        UpdateRpHAnim();

    if (m_nModelIndex >= 0 && m_nModelIndex < MODEL_CUTOBJ01)
    {
        if (m_pShadow)
        {
            if (m_pShadow->IsCreated())
                m_pShadow->Update();
            StoreCutsceneShadow(this, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                                CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                                CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                                CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                                CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
        }
        else
        {
            StoreVisiblePedShadow(this, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                  CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                                  CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                                  CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                                  CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                                  CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
        }
    }

    if (m_nModelIndex == 1)
    {
        CPed::ShoulderBoneRotation((RpClump *)m_pRwObject);
        m_nFlags.bDontUpdateHierarchy = true;
    }

    CVector TestCoors = GetPosition();
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue;

    TestCoors.z += 0.5f;
    ReturnValue = CWorld::ProcessVerticalLine(TestCoors, TestCoors.z - 5.0f, TestColPoint, TestEntity, true, false,
                                              false, false, false, false, NULL);
    if (ReturnValue)
    {
        uint8 lighting = TestColPoint.GetLightingB();
        float fLighting = CColTriangle::CalculateLighting(lighting, 0.5f);
        float fChangeRate = CTimer::GetTimeStep() * 0.1f;
        m_lightingFromCollision = (1.0f - fChangeRate) * m_lightingFromCollision + fChangeRate * fLighting;
    }
}
