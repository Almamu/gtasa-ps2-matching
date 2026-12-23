#pragma inline_depth(8)  // the PS2 inlines deeper than Metrowerks' default here
#include "../Maths/matrix.h"  // first, by the original's layout: CMatrix::Rotate 541e90 ahead of ColModel.h's 541eb0
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "Camera.h"
#include "Physical.h"
#include "EntryInfoList.h"
#include "EntryInfoNode.h"
#include "PtrList.h"
#include "Sector.h"
#include "World.h"
#include "Timer.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Objects/Object.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Weapons/WeaponInfo.h"
#include "ModelIndices.h"
#include "SurfaceTable.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/ScriptAudioEvents.h"
#include "../Collision/Collision.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/ObjectData.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Renderer/HierarchyIds.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Trailer.h"
#include "../Renderer/zonecull.h"
#include "Game.h"
#include "TimeCycle.h"
#include "../Task/TaskJumpFall.h"
#include "player.h"
#include "Stats.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/pickups.h"
#include "../Renderer/glass.h"
#include "../Effects/fx.h"
#include "General.h"
#include "ModelIds.h"

// Android's, nothing here reads them
float TEST_AI_LIGHTING_DAY_MULT = 1.0f;
float TEST_AI_LIGHTING_DAY_ADD = 0.1f;

// Android's TweakFloats: const, as the original loads 0.98 as a float for CMaths::Pow, where a literal folds to a double
static const float POOL_BALL_TABLE_ADHESIVE_LIMIT = 0.001f;
static const float POOL_BALL_CUSHION_ADHESIVE_LIMIT = 10.0f;
static const float POOL_BALL_POCKET_WIDTH = 0.06f;
static const float POOL_BALL_VERTICAL_SPIN_RES = 0.98f;
static const float POOL_BALL_MAX_POT_SPEED = 0.03f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Physical.cpp has 87 of their 90 values as literals too, and no name is
// known for them, so they stay numbers (PC #4452).

CPhysical::CPhysical()
{
    UInt32 loop;

    AllocateStaticMatrix();

    m_pMat->SetUnity();

    m_fMass = 1.0f;
    m_fTurnMass = 1.0f;
    m_fMassMultiplier = 1.0f;
    // the PS2 leaves m_fAirResistance alone (24b730)

    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    m_vecAverageMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecAverageTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    m_pMovingListNode = NULL;
    m_nNoOfStaticFrames = 0;
    m_nNoOfCollisionRecords = 0;
    // PC leaves m_LastMaterialToHaveBeenStandingOn alone

    for (loop = 0; loop < PHYSICAL_MAX_COLLISION_RECORDS; loop++)
    {
        m_aCollisionRecordPtrs[loop] = NULL;
    }

    // the flags in the PS2's order (24b730), which sets bFlyer twice
    m_nPhysicalFlags.bHalfSpeedCollision = false;
    m_nPhysicalFlags.bForceHitReturnFalse = false;
    m_nDamagedPieceType = 0;
    m_fDamageImpulseMagnitude = 0.0f;
    m_pDamageEntity = NULL;
    m_vecDamageNormal = CVector(0.0f, 0.0f, 0.0f);
    m_vecDamagePos = CVector(0.0f, 0.0f, 0.0f);

    SetUsesCollision(true);

    m_fPrevDistFromCam = 100.0f;

    m_vecCOM = CVector(0.0f, 0.0f, 0.0f);
    m_nPhysicalFlags.bExtraHeavy = false;
    m_nPhysicalFlags.bDoGravity = true;
    m_nPhysicalFlags.bInfiniteMass = false;
    m_nPhysicalFlags.bInfiniteMassFixed = false;
    m_nPhysicalFlags.bPedPhysics = false;
    m_nPhysicalFlags.bDoorPhysics = false;
    m_nPhysicalFlags.bHangingPhysics = false;
    m_nPhysicalFlags.bPoolBallPhysics = false;
    m_nPhysicalFlags.bIsInWater = false;
    m_nPhysicalFlags.bTrainForceCol = false;
    m_nPhysicalFlags.bSkipLineCol = false;
    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bCollidedThisFrame = false;
    m_nPhysicalFlags.bIgnoresExplosions = false;
    m_nPhysicalFlags.bNotDamagedByBullets = false;
    m_nPhysicalFlags.bNotDamagedByFlames = false;
    m_nPhysicalFlags.bNotDamagedByCollisions = false;
    m_nPhysicalFlags.bNotDamagedByMelee = false;
    m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
    m_nPhysicalFlags.bFlyer = false;
    m_nPhysicalFlags.bNeverGoStatic = false;
    m_nPhysicalFlags.bUsingSpecialColModel = false;
    m_nPhysicalFlags.bForceFullWaterCheck = false;
    m_nPhysicalFlags.bUsesCollisionRecords = false;
    m_nPhysicalFlags.bUnFreezable = false;
    m_nPhysicalFlags.bCoorsFrozenByScript = false;
    m_nPhysicalFlags.bDontLoadCollision = false;
    m_nPhysicalFlags.bFlyer = false;
    m_nPhysicalFlags.bRenderScorched = false;
    m_nPhysicalFlags.bDoorHitEndStop = false;
    m_nPhysicalFlags.bCarriedByRope = false;
    m_pAttachToEntity = NULL;
    m_pNOCollisionVehicle = NULL;
    m_nPhysicalFlags.bDontProcessCollisionOurSelves = false;

    RtQuatInit(&m_AttachQuat, 0.0f, 0.0f, 0.0f, 0.0f);

    m_lightingFromCollision = 1.0f;
    m_lightingFromPointLights = 0.0f;
}

// the PS2's (24baf0) returns no real-time shadow: it has no m_pRealTimeShadow
CPhysical::~CPhysical()
{
}

CRect CPhysical::GetBoundRect() const
{
    CVector vecCentre = GetBoundCentre();
    float fRadius = GetBoundRadius();

    CRect rect;
    rect.left = vecCentre.x - fRadius;
    rect.bottom = vecCentre.y - fRadius;
    rect.right = vecCentre.x + fRadius;
    rect.top = vecCentre.y + fRadius;
    return rect;
}

void CPhysical::Add()
{
    if (m_nFlags.bIsBIGBuilding)
    {
        CEntity::Add();
        return;
    }

    CRect rect = GetBoundRect();

    int32 nLeft = SECTOR_FROM_COORD(rect.left);
    int32 nBottom = SECTOR_FROM_COORD(rect.bottom);
    int32 nRight = SECTOR_FROM_COORD(rect.right);
    int32 nTop = SECTOR_FROM_COORD(rect.top);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

            CPtrListDoubleLink *pList;
            switch (m_info.nType)
            {
            case ENTITY_TYPE_VEHICLE:
                pList = &rsector.GetOverlapVehiclePtrList();
                break;
            case ENTITY_TYPE_PED:
                pList = &rsector.GetOverlapPedPtrList();
                break;
            case ENTITY_TYPE_OBJECT:
                pList = &rsector.GetOverlapObjectPtrList();
                break;
            }

            CEntryInfoNode *pInfoNode = new CEntryInfoNode(&rsector, pList, pList->Add(this));
            pInfoNode->Add(m_listEntryInfo);
        }
    }
}

void CPhysical::Remove()
{
    if (m_nFlags.bIsBIGBuilding)
    {
        CEntity::Remove();
        return;
    }

    CEntryInfoNode *pInfoNode = m_listEntryInfo.GetHeadPtr();
    while (pInfoNode)
    {
        CPtrListDoubleLink *pList = pInfoNode->GetListPtr();
        CPtrNodeDoubleLink *pNode = pInfoNode->GetNodePtr();
        pNode->Remove(*pList);
        delete pNode;

        CEntryInfoNode *pOldInfoNode = pInfoNode;
        pInfoNode = pInfoNode->GetNextPtr();
        pOldInfoNode->Remove(m_listEntryInfo);
        delete pOldInfoNode;
    }
}

void CPhysical::RemoveAndAdd()
{
    if (m_nFlags.bIsBIGBuilding)
    {
        CEntity::Remove();
        CEntity::Add();
        return;
    }

    CEntryInfoNode *pOldInfoNode = m_listEntryInfo.GetHeadPtr();
    CEntryInfoNode *pInfoNode;
    CPtrListDoubleLink *pList, *pOldList;
    CPtrNodeDoubleLink *pNode;

    CRect rect = GetBoundRect();

    int32 nLeft = SECTOR_FROM_COORD(rect.left);
    int32 nBottom = SECTOR_FROM_COORD(rect.bottom);
    int32 nRight = SECTOR_FROM_COORD(rect.right);
    int32 nTop = SECTOR_FROM_COORD(rect.top);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

            // no default and no null test of pList, unlike Android
            switch (m_info.nType)
            {
            case ENTITY_TYPE_VEHICLE:
                pList = &rsector.GetOverlapVehiclePtrList();
                break;
            case ENTITY_TYPE_PED:
                pList = &rsector.GetOverlapPedPtrList();
                break;
            case ENTITY_TYPE_OBJECT:
                pList = &rsector.GetOverlapObjectPtrList();
                break;
            }

            if (pOldInfoNode)
            {
                pNode = pOldInfoNode->GetNodePtr();
                pOldList = pOldInfoNode->GetListPtr();
                pNode->Remove(*pOldList);
                pNode->Add(*pList);
                pOldInfoNode->SetSectorPtr(&rsector);
                pOldInfoNode->SetListPtr(pList);
                pOldInfoNode = pOldInfoNode->GetNextPtr();
            }
            else
            {
                pNode = new CPtrNodeDoubleLink(this);
                pNode->Add(*pList);
                pInfoNode = new CEntryInfoNode(&rsector, pList, pNode);
                pInfoNode->Add(m_listEntryInfo);
            }
        }
    }

    // the original's DWARF declares this loop's pList, pNode and pOldInfoNode in its block, so the loop walks
    // pInfoNode and the copy to delete is a pOldInfoNode of its own (Android's text swaps the two names)
    pInfoNode = pOldInfoNode;
    while (pInfoNode)
    {
        CPtrListDoubleLink *pList = pInfoNode->GetListPtr();
        CPtrNodeDoubleLink *pNode = pInfoNode->GetNodePtr();
        pNode->Remove(*pList);
        delete pNode;

        CEntryInfoNode *pOldInfoNode = pInfoNode;
        pInfoNode = pInfoNode->GetNextPtr();
        pOldInfoNode->Remove(m_listEntryInfo);
        delete pOldInfoNode;
    }
}

// inlined into ApplyCollision and ApplySoftCollision (CPhysical *) on the PS2 (255794)
#pragma auto_inline on
void CPhysical::AddToMovingList()
{
    if (!m_pMovingListNode && !m_nFlags.bIsStaticWaitingForCollision)
    {
        m_pMovingListNode = new CPtrNodeDoubleLink(this);
        m_pMovingListNode->Add(CWorld::GetMovingEntityPtrList());  // through the accessor: &list in a register (0x24c418)
    }
}
#pragma auto_inline reset

void CPhysical::RemoveFromMovingList()
{
    if (m_pMovingListNode)
    {
        m_pMovingListNode->Remove(CWorld::GetMovingEntityPtrList());
        delete m_pMovingListNode;
        m_pMovingListNode = NULL;
    }
}

void CPhysical::SetDamagedPieceRecord(float fImpulseMagnitude, CEntity *pEntity, CColPoint &colPoint,
                                      float fReverseNormal)
{
    if (fImpulseMagnitude > m_fDamageImpulseMagnitude)
    {
        m_nDamagedPieceType = colPoint.GetPieceTypeA();
        m_fDamageImpulseMagnitude = fImpulseMagnitude;
        TIDYREF(m_pDamageEntity, (CEntity **)&m_pDamageEntity);
        m_pDamageEntity = pEntity;
        REGREF(m_pDamageEntity, &m_pDamageEntity);  // through the pointer just stored, on the PS2 (0x24c518)
        m_vecDamagePos = colPoint.GetPosition();
        m_vecDamageNormal = fReverseNormal * colPoint.GetNormal();

        if (GetIsTypeObject() && colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            ((CObject *)this)->m_nObjectFlags.bLandedOnMovingCol = true;
        else if (pEntity->GetIsTypeObject() && colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            ((CObject *)pEntity)->m_nObjectFlags.bLandedOnMovingCol = true;
    }

    // an if/else storing in each arm on the PS2 (0x24c628)
    if (m_nPhysicalFlags.bPoolBallPhysics && pEntity->GetModelIndex() == MI_POOL_CUE_BALL && GetIsTypeObject())
    {
        if (((CObject *)this)->LastDamagedWeaponType == -1)
            ((CObject *)this)->LastDamagedWeaponType = WEAPONTYPE_DROWNING;
        else
            ((CObject *)this)->LastDamagedWeaponType = WEAPONTYPE_RUNOVERBYCAR;
    }
}

// inlined into every caller in this file on the PS2 (PositionAttachedEntity, ApplyCollision: none calls it)
#pragma auto_inline on
void CPhysical::ApplyMoveForce(CVector vecForce)
{
    if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics)
        return;

    if (m_nPhysicalFlags.bPoolBallPhysics)
        vecForce.z = 0.0f;

    vecForce /= m_fMass;
    m_vecMoveSpeed += vecForce;
}
#pragma auto_inline reset

void CPhysical::ApplyTurnForce(CVector vecForce, CVector vecOffset)
{
    if (m_nPhysicalFlags.bPedPhysics)
        return;

    CVector vecCOM(0.0f, 0.0f, 0.0f);
    float fTurnMass;  // unused: libGTASA's DWARF declares it
    if (!m_nPhysicalFlags.bHangingPhysics)
        vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    if (m_nPhysicalFlags.bDoorPhysics)
    {
        vecForce.z = 0.0f;
        vecOffset.z = 0.0f;
    }

    vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / m_fTurnMass;
    m_vecTurnSpeed += vecForce;
}

void CPhysical::ApplyForce(CVector vecForce, CVector vecOffset, bool bValidTorque)
{
    CVector vecTempForce = vecForce;
    if (m_nPhysicalFlags.bPoolBallPhysics)
        vecTempForce.z = 0.0f;

    if (!m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics)
    {
        vecTempForce /= m_fMass;
        m_vecMoveSpeed += vecTempForce;
    }

    if (!m_nPhysicalFlags.bPedPhysics && bValidTorque)
    {
        CVector vecCOM(0.0f, 0.0f, 0.0f);
        float fTurnMass = m_fTurnMass;
        if (m_nPhysicalFlags.bHangingPhysics)
            fTurnMass += 0.5f * m_fMass * m_vecCOM.z * m_vecCOM.z;  // in this order on the PS2 (0x24C8B0, 0x24DFB0)
        else
            vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

        if (m_nPhysicalFlags.bDoorPhysics)
        {
            vecForce.z = 0.0f;
            vecOffset.z = 0.0f;
        }

        vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / fTurnMass;
        m_vecTurnSpeed += vecForce;
    }
}

// inlined into ApplySpringDampening (257710) and ApplyFriction (2582b0) on the PS2
#pragma auto_inline on
CVector CPhysical::GetSpeed(CVector vecOffset)
{
    CVector vecCOM(0.0f, 0.0f, 0.0f);
    if (!m_nPhysicalFlags.bHangingPhysics)
        vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    return CrossProduct(m_vecTurnSpeed + m_vecTurnFriction, vecOffset - vecCOM) + m_vecMoveSpeed + m_vecMoveFriction;
}
#pragma auto_inline reset

// inlined into ApplySpeed on the PS2 (24cf30)
#pragma auto_inline on
void CPhysical::ApplyMoveSpeed()
{
    if (m_nPhysicalFlags.bCoorsFrozenByScript || m_nPhysicalFlags.bDoorPhysics)
    {
        m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
    }
    else
    {
        GetMatrix().tx += m_vecMoveSpeed.x * CTimer::GetTimeStep();
        GetMatrix().ty += m_vecMoveSpeed.y * CTimer::GetTimeStep();
        GetMatrix().tz += m_vecMoveSpeed.z * CTimer::GetTimeStep();
    }
}
#pragma auto_inline reset

void CPhysical::ApplyTurnSpeed()
{
    if (m_nPhysicalFlags.bCoorsFrozenByScript)
    {
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = m_vecTurnSpeed.z = 0.0f;
    }
    else
    {
        CVector vecTurnSpeed = m_vecTurnSpeed * CTimer::GetTimeStep();

        CVector vec = CrossProduct(vecTurnSpeed, GetMatrix().GetRight());
        GetMatrix().xx += vec.x;
        GetMatrix().yx += vec.y;
        GetMatrix().zx += vec.z;

        vec = CrossProduct(vecTurnSpeed, GetMatrix().GetForward());
        GetMatrix().xy += vec.x;
        GetMatrix().yy += vec.y;
        GetMatrix().zy += vec.z;

        vec = CrossProduct(vecTurnSpeed, GetMatrix().GetUp());
        GetMatrix().xz += vec.x;
        GetMatrix().yz += vec.y;
        GetMatrix().zz += vec.z;

        if (!m_nPhysicalFlags.bHangingPhysics && !m_nPhysicalFlags.bDoorPhysics)  // the PS2 tests them the other way round (24ccd0)
        {
            vec = CrossProduct(vecTurnSpeed, Multiply3x3(GetMatrix(), -m_vecCOM));
            GetMatrix().tx += vec.x;
            GetMatrix().ty += vec.y;
            GetMatrix().tz += vec.z;
        }
    }
}

// Android's TweakFloats, in .rdata here
static const float OBJECT_SPEED_LIMIT = 1.3f;
static const float OBJECT_IMPULSE_MULT = -0.98f;
static const float UPSIDEDOWN_SPEED_LIMIT = 1.4f;
static const float UPSIDEDOWN_IMPULSE_MULT = -0.95f;
static const float BIKE_SPEED_LIMIT_MULT = 1.7f;
static const float BIKE_IMPULSE_MULT = -0.95f;
static const float BOAT_SPEED_LIMIT_MULT = 1.5f;
static const float BOAT_IMPULSE_MULT = -0.95f;


// Android's TweakFloats, in .rdata here
static const float DUMPTRUCK_DETATCH_IMPULSE = 500.0f;
static const float DUMPTRUCK_DETATCH_MAXSPEED = 0.3f;
static const float FORKLIFT_DETACH_OBJECT_IMPULSE = 0.1f;

void CPhysical::ApplySpeed()
{
    float fTimeStep = CTimer::GetTimeStep();

    if (m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (m_nPhysicalFlags.bDoGravity)
        {
            if (GetMatrix().tz + m_vecMoveSpeed.z * CTimer::GetTimeStep() < CWorld::SnookerTableMin.z)
            {
                GetMatrix().tz = CWorld::SnookerTableMin.z;
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            }
        }
        else
        {
            float fCrossTimeX = 1000.0f;
            float fCrossTimeY = 1000.0f;

            if (GetMatrix().tx + m_vecMoveSpeed.x * CTimer::GetTimeStep() > CWorld::SnookerTableMax.x &&
                m_vecMoveSpeed.x > 0.0f)
                fCrossTimeX = (CWorld::SnookerTableMax.x - GetMatrix().tx) / m_vecMoveSpeed.x;
            else if (GetMatrix().tx + m_vecMoveSpeed.x * CTimer::GetTimeStep() < CWorld::SnookerTableMin.x &&
                     m_vecMoveSpeed.x < 0.0f)
                fCrossTimeX = (CWorld::SnookerTableMin.x - GetMatrix().tx) / m_vecMoveSpeed.x;

            if (GetMatrix().ty + m_vecMoveSpeed.y * CTimer::GetTimeStep() > CWorld::SnookerTableMax.y &&
                m_vecMoveSpeed.y > 0.0f)
                fCrossTimeY = (CWorld::SnookerTableMax.y - GetMatrix().ty) / m_vecMoveSpeed.y;
            else if (GetMatrix().ty + m_vecMoveSpeed.y * CTimer::GetTimeStep() < CWorld::SnookerTableMin.y &&
                     m_vecMoveSpeed.y < 0.0f)
                fCrossTimeY = (CWorld::SnookerTableMin.y - GetMatrix().ty) / m_vecMoveSpeed.y;

            bool bXLongEdge = true;
            if (CWorld::SnookerTableMax.y - CWorld::SnookerTableMin.y >
                CWorld::SnookerTableMax.x - CWorld::SnookerTableMin.x)
                bXLongEdge = false;

            float fHitSpeed = 0.0f;
            CVector vecHitNormal(0.0f, 0.0f, 0.0f);

            if (fCrossTimeX < fCrossTimeY && fCrossTimeX < 1000.0f)
            {
                fHitSpeed = CMaths::Abs(m_vecMoveSpeed.x);
                if (m_vecMoveSpeed.x > 0.0f)
                    vecHitNormal.x = -1.0f;
                else
                    vecHitNormal.x = 1.0f;

                CTimer::SetTimeStep(fCrossTimeX);
                ApplyMoveSpeed();
                ApplyTurnSpeed();

                if (GetMatrix().ty > CWorld::SnookerTableMax.y - POOL_BALL_POCKET_WIDTH ||
                    GetMatrix().ty < CWorld::SnookerTableMin.y + POOL_BALL_POCKET_WIDTH ||
                    (!bXLongEdge &&
                     GetMatrix().ty >
                         0.5f * (CWorld::SnookerTableMax.y + CWorld::SnookerTableMin.y) - POOL_BALL_POCKET_WIDTH &&
                     GetMatrix().ty <
                         0.5f * (CWorld::SnookerTableMax.y + CWorld::SnookerTableMin.y) + POOL_BALL_POCKET_WIDTH))
                {
                    m_nPhysicalFlags.bDoGravity = true;
                    if (m_vecMoveSpeed.x * fTimeStep > POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.x = POOL_BALL_MAX_POT_SPEED / fTimeStep;
                    else if (m_vecMoveSpeed.x * fTimeStep < -POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.x = -POOL_BALL_MAX_POT_SPEED / fTimeStep;
                }
                else
                    m_vecMoveSpeed.x *= -1.0f;

                CTimer::SetTimeStep(fTimeStep - fCrossTimeX);
            }
            else if (fCrossTimeY < 1000.0f)
            {
                fHitSpeed = CMaths::Abs(m_vecMoveSpeed.y);
                if (m_vecMoveSpeed.y > 0.0f)
                    vecHitNormal.y = -1.0f;
                else
                    vecHitNormal.y = 1.0f;

                CTimer::SetTimeStep(fCrossTimeY);
                ApplyMoveSpeed();
                ApplyTurnSpeed();

                if (GetMatrix().tx > CWorld::SnookerTableMax.x - POOL_BALL_POCKET_WIDTH ||
                    GetMatrix().tx < CWorld::SnookerTableMin.x + POOL_BALL_POCKET_WIDTH ||
                    (bXLongEdge &&
                     GetMatrix().tx >
                         0.5f * (CWorld::SnookerTableMax.x + CWorld::SnookerTableMin.x) - POOL_BALL_POCKET_WIDTH &&
                     GetMatrix().tx <
                         0.5f * (CWorld::SnookerTableMax.x + CWorld::SnookerTableMin.x) + POOL_BALL_POCKET_WIDTH))
                {
                    m_nPhysicalFlags.bDoGravity = true;
                    if (m_vecMoveSpeed.y * fTimeStep > POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.y = POOL_BALL_MAX_POT_SPEED / fTimeStep;
                    else if (m_vecMoveSpeed.y * fTimeStep < -POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.y = -POOL_BALL_MAX_POT_SPEED / fTimeStep;
                }
                else
                    m_vecMoveSpeed.y *= -1.0f;

                CTimer::SetTimeStep(fTimeStep - fCrossTimeY);
            }

            if (fHitSpeed > 0.0f)
            {
                CColPoint colPoint;
                colPoint.SetPosition(GetPosition() - GetBoundRadius() * vecHitNormal);
                colPoint.SetNormal(vecHitNormal);
                ApplyFriction(POOL_BALL_CUSHION_ADHESIVE_LIMIT * fHitSpeed, colPoint);

                if (GetIsTypeObject())
                {
                    // the cushion as the ball's first touch for the pool script (see SetDamagedPieceRecord)
                    AudioEngine.ReportMissionAudioEvent(SOUND_POOL_HIT_CUSHION, (CObject *)this);
                    // an if/else on the PS2, each arm its own store (24d6d0)
                    if (((CObject *)this)->LastDamagedWeaponType == -1)
                        ((CObject *)this)->LastDamagedWeaponType = WEAPONTYPE_FALL;
                    else
                        ((CObject *)this)->LastDamagedWeaponType = WEAPONTYPE_RUNOVERBYCAR;
                }
            }
        }
    }
    else if (m_nPhysicalFlags.bDoorPhysics && GetIsTypeObject() && ((CObject *)this)->m_fOriginalAngle > -1000.0f)
    {
        static float DOOR_LIMIT_ANGLE = 1.88495576f;
        static float DOOR_LIMIT_BOUNCE_MULT = -0.2f;

        float fOriginalHeading = ((CObject *)this)->m_fOriginalAngle;
        float fAfterHeading;
        float fCurrentHeading = GetHeading();

        if (fCurrentHeading > fOriginalHeading + PI)
            fCurrentHeading -= (2.0f * PI);
        else if (fCurrentHeading < fOriginalHeading - PI)
            fCurrentHeading += (2.0f * PI);

        float fCrossTimeZ = -1000.0f;
        if (m_vecTurnSpeed.z > 0.0f &&
            fCurrentHeading + m_vecTurnSpeed.z * CTimer::GetTimeStep() > fOriginalHeading + DOOR_LIMIT_ANGLE)
            fCrossTimeZ = (fOriginalHeading + DOOR_LIMIT_ANGLE - fCurrentHeading) / m_vecTurnSpeed.z;
        else if (m_vecTurnSpeed.z < 0.0f &&
                 fCurrentHeading + m_vecTurnSpeed.z * CTimer::GetTimeStep() < fOriginalHeading - DOOR_LIMIT_ANGLE)
            fCrossTimeZ = (fOriginalHeading - DOOR_LIMIT_ANGLE - fCurrentHeading) / m_vecTurnSpeed.z;

        // the original reads CTimer::ms_fTimeStep here, where Android has fTimeStep
        if (fCrossTimeZ >= -CTimer::GetTimeStep())
        {
            CTimer::SetTimeStep(fCrossTimeZ);
            ApplyTurnSpeed();
            m_vecTurnSpeed.z *= DOOR_LIMIT_BOUNCE_MULT;
            CTimer::SetTimeStep(fTimeStep - fCrossTimeZ);
            m_nPhysicalFlags.bDoorHitEndStop = true;
        }

        ApplyMoveSpeed();
        ApplyTurnSpeed();
        CTimer::SetTimeStep(fTimeStep);

        if (((CObject *)this)->m_nObjectFlags.bWasDoorLocked)
        {
            fAfterHeading = GetHeading();

            if (fOriginalHeading > fAfterHeading + PI)
                fAfterHeading += (2.0f * PI);
            else if (fOriginalHeading < fAfterHeading - PI)
                fAfterHeading -= (2.0f * PI);

            fCurrentHeading -= fOriginalHeading;
            fAfterHeading -= fOriginalHeading;

            if (CMaths::Abs(fCurrentHeading) < 0.001f)
                fCurrentHeading = 0.0f;
            if (CMaths::Abs(fAfterHeading) < 0.001f)
                fAfterHeading = 0.0f;

            if (fAfterHeading * fCurrentHeading < 0.0f)
                m_vecTurnSpeed.z = 0.0f;
        }
        return;
    }

    ApplyMoveSpeed();
    ApplyTurnSpeed();

    CTimer::SetTimeStep(fTimeStep);
}

// inlined into ApplyCollision (CPhysical *) on the PS2 (2518e0)
#pragma auto_inline on
void CPhysical::UnsetIsInSafePosition()
{
    m_vecMoveSpeed *= -1.0f;
    m_vecTurnSpeed *= -1.0f;
    ApplySpeed();
    m_vecMoveSpeed *= -1.0f;
    m_vecTurnSpeed *= -1.0f;
    SetIsInSafePosition(false);
}
#pragma auto_inline reset

void CPhysical::ApplyFriction()
{
    // locals in Android's: here they're in .data, statics of this function, as the original has them among the
    // function statics after ApplySpeed's
    static float TEST_BIKE_FRICTION_SPEED_LIMIT = 0.05f;
    static float TEST_BIKE_FRICTION_TURN_LIMIT = 0.01f;
    static float TEST_BIKE_FRICTION_SPEED_MULT = 0.5f;

    if (m_nPhysicalFlags.bPoolBallPhysics)
    {
        CColPoint colPoint;
        colPoint.SetPosition(GetPosition() - GetBoundRadius() * CVector(0.0f, 0.0f, 1.0f));
        colPoint.SetNormal(0.0f, 0.0f, 1.0f);
        ApplyFriction(CTimer::GetTimeStep() * POOL_BALL_TABLE_ADHESIVE_LIMIT, colPoint);
        m_vecTurnSpeed.z *= CMaths::Pow(POOL_BALL_VERTICAL_SPIN_RES, CTimer::GetTimeStep());
    }

    m_vecMoveSpeed += m_vecMoveFriction;
    m_vecTurnSpeed += m_vecTurnFriction;
    m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

    // GetStatus(): the PS2 tests the type and status from one read of the byte (24dcec)
    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
        !m_nPhysicalFlags.bCarriedByRope && GetStatus() == STATUS_ABANDONED &&
        CMaths::Abs(GetMatrix().zz) < 0.707f &&
        m_vecMoveSpeed.MagnitudeSqr() < TEST_BIKE_FRICTION_SPEED_LIMIT * TEST_BIKE_FRICTION_SPEED_LIMIT &&
        m_vecTurnSpeed.MagnitudeSqr() < TEST_BIKE_FRICTION_TURN_LIMIT * TEST_BIKE_FRICTION_TURN_LIMIT)
    {
        m_vecMoveSpeed *= CMaths::Pow(TEST_BIKE_FRICTION_SPEED_MULT, CTimer::GetTimeStep());
    }
}

// after ApplyFriction's statics, where the original's .sdata has them
float HIGHSPEED_ELASTICITY_MULT_COPCAR = 2.0f;
float PHYSICAL_SHIFT_SPEED_DAMP = 0.707f;

void CPhysical::ApplyAirResistance()
{
    if (m_fAirResistance > 0.1f && !GetIsTypeVehicle())
    {
        float fPow = CMaths::Pow(m_fAirResistance, CTimer::GetTimeStep());
        m_vecMoveSpeed *= fPow;
        m_vecTurnSpeed *= fPow;
    }
    else
    {
        float dragDv = m_fAirResistance * m_vecMoveSpeed.Magnitude();
        if (CCullZones::DoExtraAirResistanceForPlayer() && GetIsTypeVehicle() &&
            (((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_CAR ||
             ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_BIKE))
            dragDv *= CVehicle::m_fAirResistanceMult;

        dragDv = 1.0f - dragDv;  // into dragDv's register first on the PS2 (24df2c)
        m_vecMoveSpeed *= CMaths::Pow(dragDv, CTimer::GetTimeStep());
        m_vecTurnSpeed *= 0.99f;
    }
}

// inlined into ProcessControl (24e200) on the PS2
#pragma auto_inline on
void CPhysical::ApplyGravity()
{
    if (m_nPhysicalFlags.bDoGravity && !m_nPhysicalFlags.bDoorPhysics)
    {
        if (m_nPhysicalFlags.bHangingPhysics)
        {
            // the PS2's product order (24e370)
            CVector vecGrav(0.0f, 0.0f, m_fMass * (-PHYSICAL_GRAVITY * CTimer::GetTimeStep()));
            CVector vecPos = Multiply3x3(GetMatrix(), m_vecCOM);
            ApplyForce(vecGrav, vecPos, true);
        }
        else if (GetUsesCollision())
            m_vecMoveSpeed.z -= CTimer::GetTimeStep() * PHYSICAL_GRAVITY;
    }
}
#pragma auto_inline reset

// inlined into ApplyFriction (2582b0) on the PS2
#pragma auto_inline on
void CPhysical::ApplyFrictionMoveForce(CVector vecForce)
{
    if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics)
        return;

    if (m_nPhysicalFlags.bPoolBallPhysics)
        vecForce.z = 0.0f;

    vecForce /= m_fMass;
    m_vecMoveFriction += vecForce;
}
#pragma auto_inline reset

void CPhysical::ApplyFrictionTurnForce(CVector vecForce, CVector vecOffset)
{
    if (m_nPhysicalFlags.bPedPhysics)
        return;

    CVector vecCOM(0.0f, 0.0f, 0.0f);
    float fTurnMass = m_fTurnMass;
    if (m_nPhysicalFlags.bHangingPhysics)
        fTurnMass += m_vecCOM.z * m_fMass * m_vecCOM.z * 0.5f;
    else
        vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    if (m_nPhysicalFlags.bDoorPhysics)
    {
        vecForce.z = 0.0f;
        vecOffset.z = 0.0f;
    }

    vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / fTurnMass;
    m_vecTurnFriction += vecForce;
}

void CPhysical::ApplyFrictionForce(CVector vecForce, CVector vecOffset)
{
    CVector vecTempForce = vecForce;
    if (m_nPhysicalFlags.bPoolBallPhysics)
        vecTempForce.z = 0.0f;

    if (!m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics)
    {
        vecTempForce /= m_fMass;
        m_vecMoveFriction += vecTempForce;
    }

    if (!m_nPhysicalFlags.bPedPhysics)
    {
        CVector vecCOM(0.0f, 0.0f, 0.0f);
        float fTurnMass = m_fTurnMass;
        if (m_nPhysicalFlags.bHangingPhysics)
            fTurnMass += 0.5f * m_fMass * m_vecCOM.z * m_vecCOM.z;
        else
            vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

        if (m_nPhysicalFlags.bDoorPhysics)
        {
            vecForce.z = 0.0f;
            vecOffset.z = 0.0f;
        }

        vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / fTurnMass;
        m_vecTurnFriction += vecForce;
    }
}

void CPhysical::ProcessControl()
{
    if (!GetIsTypePed())
        m_nPhysicalFlags.bIsInWater = false;
    SetHasContacted(false);
    m_nFlags.bIsInSafePosition = false;
    SetWasPostponed(false);
    SetHasHitWall(false);

    if (m_info.nStatus != STATUS_SIMPLE)
    {
        FlushCollisionRecords();  // first on the PS2 (24e2bc)
        m_nPhysicalFlags.bCollidedThisFrame = false;
        m_nPhysicalFlags.bDoorHitEndStop = false;
        FlushDamagedPieceRecord();

        ApplyFriction();
        if (!m_pAttachToEntity || m_nPhysicalFlags.bHangingPhysics)
        {
            ApplyGravity();
            ApplyAirResistance();
        }
    }
}

// SetWasPostponed(false) here and in ProcessControl, where Android clears the bit itself: the original has
// CEntity::SetWasPostponed's copy (542020) among this file's, between GetIsInSafePosition's and SetHasHitWall's, and
// these two are the only places this file writes the bit (PC #3751)
void CPhysical::SkipPhysics()
{
    if (!GetIsTypePed() && !GetIsTypeVehicle())  // one range test on the PS2 (24e41c)
        m_nPhysicalFlags.bIsInWater = false;
    SetHasContacted(false);
    m_nFlags.bIsInSafePosition = false;
    SetWasPostponed(false);
    SetHasHitWall(false);

    if (m_info.nStatus != STATUS_SIMPLE)
    {
        FlushCollisionRecords();  // first on the PS2 (24e4c4)
        m_nPhysicalFlags.bCollidedThisFrame = false;
        FlushDamagedPieceRecord();
        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
    }
}

// Android's, with PC's names and cheat index and the PC forms the asm shows: MassMultB starts at 1.0f (the door arm
// stores nothing), MAX(0.0f, ...), an infinite-mass static object returns first, the object's impulse is worked out
// per GetHasHitWall() as in ApplySoftCollision(CEntity *), the ped-ped branch and the two one-ped branches each have
// their own `return false` (without it the second ReportCollision of each loads AudioEngine after its last push), the
// branch where only pPhysical is a ped zeroes vecForceB.z before the 0.01 test (with Android's order vecSpeedB and
// vecForceB sit at the top of the frame, 12 bytes from the original's), and the other car's normal is tested as
// `z * -1.0f < 0.7f`. The infinite-mass test sets bPhysicalMovingInfiniteMass before clearing
// bThisStandingOnPhysical, as the original stores them.
// ProcessCollisionSectorList only matches with this compiled above it.
// The PS2's forms, here and in ApplySoftCollision (CPhysical *): E as a division by 2.0f, Vcog + E * -(V - Vcog), the
// multipliers after the masses, the impulses' speed before the mass, the forces through vecForceA/B (and the friction
// forces through vecSpeedA/B), TreatAsPlayerForCollisions() for the status test (250490, 254b30).

// Android's with if/else chains where it has switches (on the status and on the vehicle type). The wheel ratios are
// reset with a literal 1.0f: with Android's BILLS_EXTENSION_LIMIT (a static const) cl loads it from .rdata into the
// register the unrolled loop stores, where the original has `mov ecx, 3f800000h`. The ped test checks
// bTestForBlockedPositions before bIsStanding, as the original does
void CPhysical::ProcessCollision()
{
    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bHalfSpeedCollision = false;
    m_nPhysicalFlags.bSkipLineCol = false;

    if (!GetUsesCollision() || m_nPhysicalFlags.bDontProcessCollisionOurSelves)
    {
        SetIsStuck(false);
        SetIsInSafePosition(true);
        RemoveAndAdd();
        return;
    }

    if (GetStatus() == STATUS_SIMPLE)
    {
        if (CheckCollision_SimpleCar() && GetStatus() == STATUS_SIMPLE)
        {
            SetStatus(STATUS_PHYSICS);
            if (GetIsTypeVehicle())
                CCarCtrl::SwitchVehicleToRealPhysics((CVehicle *)this);
        }
        SetIsStuck(false);
        SetIsInSafePosition(true);
        RemoveAndAdd();
        return;
    }
    else if (GetStatus() == STATUS_GHOST)
    {
        CVehicle *pVeh = (CVehicle *)this;
        CColPoint *pWheelColPoints;
        float *pWheelRatios;
        CVector *pGroundOffsets;
        if (pVeh->GetVehicleType() == VEHICLE_TYPE_CAR)
        {
            pWheelColPoints = ((CAutomobile *)pVeh)->m_aWheelColPoints;
            pWheelRatios = ((CAutomobile *)pVeh)->m_aWheelRatios;
            pGroundOffsets = ((CAutomobile *)pVeh)->m_aGroundOffsets;
            for (Int32 C = 0; C < MAX_WHEELS; C++)
                ((CAutomobile *)pVeh)->m_aGroundPhysicalPtrs[C] = NULL;
        }
        else
        {
            pWheelColPoints = ((CBike *)pVeh)->m_aWheelColPoints;
            pWheelRatios = ((CBike *)pVeh)->m_aWheelRatios;
            pGroundOffsets = ((CBike *)pVeh)->m_aGroundOffsets;
            for (Int32 C = 0; C < NUM_BIKE_WHEEL_LINES; C++)
                ((CBike *)pVeh)->m_aGroundPhysicalPtrs[C] = NULL;
        }

        CColModel &Col = GetColModel();
        CCollisionData *pColData = Col.GetCollisionData();

        for (Int32 SuspensionLine = 0; SuspensionLine < pColData->GetNoOfLines(); SuspensionLine++)
        {
            CColLine &Line = pColData->GetLine(SuspensionLine);
            CVector LineStart, LineEnd;
            LineStart = GetMatrix() * Line.m_vecStart;
            LineEnd = GetMatrix() * Line.m_vecEnd;

            pWheelColPoints[SuspensionLine].SetNormal(CVector(0.0f, 0.0f, 1.0f));
            pWheelColPoints[SuspensionLine].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            pWheelColPoints[SuspensionLine].SetSurfaceTypeB(SURFACE_TYPE_TARMAC);
            pWheelColPoints[SuspensionLine].SetDepth(0.0f);

            float GhostRoadHeight = CCarCtrl::FindGhostRoadHeight(pVeh);

            if (GhostRoadHeight > LineStart.z)
            {
                pWheelRatios[SuspensionLine] = 0.0f;
                pWheelColPoints[SuspensionLine].SetPosition(LineStart);
            }
            else if (GhostRoadHeight > LineEnd.z)
            {
                pWheelRatios[SuspensionLine] = (LineStart.z - GhostRoadHeight) / (LineStart.z - LineEnd.z);
                pWheelColPoints[SuspensionLine].SetPosition(LineStart +
                                                            pWheelRatios[SuspensionLine] * (LineEnd - LineStart));
            }
            else
            {
                pWheelRatios[SuspensionLine] = BILLS_EXTENSION_LIMIT;
                pWheelColPoints[SuspensionLine].SetPosition(LineEnd);
            }

            pGroundOffsets[SuspensionLine] = pWheelColPoints[SuspensionLine].GetPosition() - GetPosition();
        }

        SetIsStuck(false);
        SetIsInSafePosition(true);

        m_vecMoveSpeed.z = 0.0f;
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = 0.0f;

        GetMatrix().ForceUpVector(CVector(0.0f, 0.0f, 1.0f));

        GetMatrix().tz = CCarCtrl::FindGhostRoadHeight(pVeh) + pVeh->GetHeightAboveRoad();  // PS2 (24ea80)

        ApplySpeed();
        GetMatrix().Reorthogonalise();

        RemoveAndAdd();
        pVeh->m_nVehicleFlags.bVehicleColProcessed = true;
        return;
    }

    float fOrigElasticity = m_fElasticity;

    bool bDoPreCheckAtFullSpeed = false;
    bool bDoPreCheckAtHalfSpeed = false;
    CVector vecMoveSpeedPreCheck = m_vecMoveSpeed;

    uint8 nNumChecks = 1;
    float fStepTime;

    float fTimeOld = CTimer::GetTimeStep();

    CMatrix matOld(GetMatrix());

    nNumChecks = SpecialEntityCalcCollisionSteps(bDoPreCheckAtFullSpeed, bDoPreCheckAtHalfSpeed);
    fStepTime = fTimeOld / nNumChecks;

    if (bDoPreCheckAtFullSpeed)
    {
        ApplySpeed();
        GetMatrix().Reorthogonalise();
        m_nPhysicalFlags.bHalfSpeedCollision = false;
        m_nPhysicalFlags.bSkipLineCol = false;

        bool bUsesCollision = GetUsesCollision();
        SetUsesCollision(false);
        m_nPhysicalFlags.bForceHitReturnFalse = true;

        if (CheckCollision())
        {
            SetUsesCollision(bUsesCollision);
            m_nPhysicalFlags.bForceHitReturnFalse = false;

            GetMatrix() = matOld;
            m_vecMoveSpeed = vecMoveSpeedPreCheck;

            if (GetIsTypeVehicle() && ((CVehicle *)this)->GetIsLawEnforcer())
                m_fElasticity *= HIGHSPEED_ELASTICITY_MULT_COPCAR;
        }
        else
        {
            SetUsesCollision(bUsesCollision);
            m_nPhysicalFlags.bForceHitReturnFalse = false;

            if (GetIsTypeVehicle())
                ((CVehicle *)this)->m_nVehicleFlags.bVehicleColProcessed = true;

            goto ShiftDone;
        }
    }

    for (uint16 i = 1; i < nNumChecks; i++)
    {
        CTimer::SetTimeStep(i * fStepTime);

        ApplySpeed();

        if (CheckCollision())
        {
            if (GetIsTypePed() && m_vecMoveSpeed.z == 0.0f && !((CPed *)this)->GetWasStanding() &&
                ((CPed *)this)->GetIsStanding())
                matOld.GetTranslate().z = GetMatrix().GetTranslate().z;
            GetMatrix() = matOld;
            CTimer::SetTimeStep(fTimeOld);
            m_fElasticity = fOrigElasticity;
            return;
        }

        if (GetIsTypePed() && m_vecMoveSpeed.z == 0.0f && !((CPed *)this)->GetWasStanding() &&
            ((CPed *)this)->GetIsStanding())
            matOld.GetTranslate().z = GetMatrix().GetTranslate().z;

        GetMatrix() = matOld;
        CTimer::SetTimeStep(fTimeOld);

        if (GetIsTypeVehicle())
        {
            uint16 j;
            if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                for (j = 0; j < MAX_WHEELS; j++)
                    ((CAutomobile *)this)->m_aWheelRatios[j] = 1.0f;
            }
            else if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                for (j = 0; j < NUM_BIKE_WHEEL_LINES; j++)
                    ((CBike *)this)->m_aWheelRatios[j] = 1.0f;
            }
            else if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_TRAILER)
            {
                for (j = 0; j < 3; j++)
                    ((CTrailer *)this)->m_aWheelRatios[j] = 1.0f;
            }
        }
    }

    ApplySpeed();
    GetMatrix().Reorthogonalise();

    m_nPhysicalFlags.bHalfSpeedCollision = false;
    m_nPhysicalFlags.bSkipLineCol = false;

    if (m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f && m_vecMoveSpeed.z == 0.0f && m_vecTurnSpeed.x == 0.0f &&
        m_vecTurnSpeed.y == 0.0f && m_vecTurnSpeed.z == 0.0f && !m_nPhysicalFlags.bTrainForceCol &&
        GetStatus() != STATUS_PLAYER &&
        !(GetIsTypeVehicle() && ((CVehicle *)this)->m_nVehicleFlags.bRestingOnPhysical) &&
        !(GetIsTypePed() && (((CPed *)this)->IsPlayer() || ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions ||
                             !((CPed *)this)->m_nPedFlags.bIsStanding)))
    {
        if (GetIsTypePed())
            ((CPed *)this)->SetIsStanding(true);
    }
    else
    {
        if (GetIsTypeVehicle())
            ((CVehicle *)this)->m_nVehicleFlags.bVehicleColProcessed = true;

        if (CheckCollision())
        {
            GetMatrix() = matOld;
            m_fElasticity = fOrigElasticity;
            return;
        }
    }

ShiftDone:
    SetIsStuck(false);
    SetIsInSafePosition(true);

    m_nPhysicalFlags.bTrainForceCol = false;
    m_fTrueDistanceTravelled = (GetMatrix().GetTranslate() - matOld.GetTranslate()).Magnitude();
    m_nPhysicalFlags.bSkipLineCol = false;
    m_fElasticity = fOrigElasticity;

    RemoveAndAdd();
}

bool CPhysical::CheckCollision()
{
    SetCollisionProcessed(false);

    // the PS2 tests the three flags the other way round (0x24f264)
    if (GetIsTypePed() && !m_pAttachToEntity && !m_nPhysicalFlags.bForceHitReturnFalse &&
        !m_nPhysicalFlags.bHalfSpeedCollision && !m_nPhysicalFlags.bSkipLineCol)
    {
        ((CPed *)this)->m_pGroundPhysical = NULL;
        if (((CPed *)this)->GetIsStanding())
        {
            ((CPed *)this)->m_nPedFlags.bIsStanding = false;
            ((CPed *)this)->SetWasStanding(true);
        }
    }

    if (GetIsTypePed() && ((CPed *)this)->IsPlayer() && ((CPed *)this)->GetPedIntelligence()->GetTaskClimb() &&
        ((CPed *)this)->GetPedIntelligence()->GetTaskClimb()->GetSkipLegCollision())
        m_nPhysicalFlags.bSkipLineCol = true;

    CWorld::AdvanceCurrentScanCode();

    CRect rect = GetBoundRect();
    int32 nLeft = SECTOR_FROM_COORD(rect.left);
    int32 nBottom = SECTOR_FROM_COORD(rect.bottom);
    int32 nRight = SECTOR_FROM_COORD(rect.right);
    int32 nTop = SECTOR_FROM_COORD(rect.top);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            if (ProcessCollisionSectorList(x, y))
                return true;
        }
    }

    return false;
}

bool CPhysical::CheckCollision_SimpleCar()
{
    SetCollisionProcessed(false);
    CWorld::AdvanceCurrentScanCode();

    CEntryInfoNode *pInfoNode;
    for (pInfoNode = m_listEntryInfo.GetHeadPtr(); pInfoNode; pInfoNode = pInfoNode->GetNextPtr())
    {
        if (ProcessCollisionSectorList_SimpleCar(pInfoNode->GetRepeatSectorPtr()))
            return true;
    }

    return false;
}

void CPhysical::ProcessShift()
{
    CRect rect = GetBoundRect();
    m_fTrueDistanceTravelled = 0.0f;
    int32 nLeft, nBottom, nRight, nTop;

    if (GetStatus() == STATUS_SIMPLE || m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics ||
        m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics || m_nPhysicalFlags.bPoolBallPhysics)
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        SetIsStuck(false);
        SetIsInSafePosition(true);
        RemoveAndAdd();
        return;
    }

    if (GetHasHitWall())
    {
        if ((GetIsTypePed() &&
             !(((CPed *)this)->m_pGroundPhysical && ((CPed *)this)->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass &&
               !((CPed *)this)->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMassFixed)) ||
            CWorld::bSecondShift)
        {
            m_vecMoveSpeed *= CMaths::Pow(PHYSICAL_SHIFT_SPEED_DAMP, CTimer::GetTimeStep());
            m_vecTurnSpeed *= CMaths::Pow(PHYSICAL_SHIFT_SPEED_DAMP, CTimer::GetTimeStep());
        }
    }

    CMatrix matOld(GetMatrix());
    ApplySpeed();
    GetMatrix().Reorthogonalise();

    CWorld::AdvanceCurrentScanCode();
    bool bShifted = false;
    if (GetIsTypeVehicle())
        m_nPhysicalFlags.bHalfSpeedCollision = true;

    nLeft = SECTOR_FROM_COORD(rect.left);
    nBottom = SECTOR_FROM_COORD(rect.bottom);
    nRight = SECTOR_FROM_COORD(rect.right);
    nTop = SECTOR_FROM_COORD(rect.top);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            if (ProcessShiftSectorList(x, y))
                bShifted = true;
        }
    }

    m_nPhysicalFlags.bHalfSpeedCollision = false;

    if (bShifted || GetIsTypeVehicle())
    {
        CWorld::AdvanceCurrentScanCode();
        bool bReturnLater = false;
        int32 nLeft = SECTOR_FROM_COORD(rect.left);
        int32 nBottom = SECTOR_FROM_COORD(rect.bottom);
        int32 nRight = SECTOR_FROM_COORD(rect.right);
        int32 nTop = SECTOR_FROM_COORD(rect.top);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                if (ProcessCollisionSectorList(x, y))
                {
                    // the second shift's case first on the PS2 (24fad8)
                    if (CWorld::bSecondShift)
                        bReturnLater = true;
                    else
                    {
                        GetMatrix() = matOld;
                        return;
                    }
                }
            }
        }

        if (bReturnLater)
        {
            GetMatrix() = matOld;
            return;
        }
    }

    SetIsStuck(false);
    SetIsInSafePosition(true);
    m_fTrueDistanceTravelled = (GetMatrix().GetTranslate() - matOld.GetTranslate()).Magnitude();
    RemoveAndAdd();
}

bool CPhysical::TestCollision(bool bApplySpeed)
{
    CMatrix matOld(GetMatrix());
    bool bUsesCollision = GetUsesCollision();
    SetUsesCollision(false);
    // bForceHitReturnFalse first on the PS2 (0x24FC10), here and below
    m_nPhysicalFlags.bForceHitReturnFalse = true;
    m_nPhysicalFlags.bSkipLineCol = true;

    bool bTestForBlockedPositions = false;
    if (GetIsTypePed() && ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions)
    {
        bTestForBlockedPositions = true;
        ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions = false;
    }

    if (bApplySpeed)
        ApplySpeed();

    bool bResult = CheckCollision();

    SetUsesCollision(bUsesCollision);
    m_nPhysicalFlags.bForceHitReturnFalse = false;
    m_nPhysicalFlags.bSkipLineCol = false;
    GetMatrix() = matOld;

    if (bTestForBlockedPositions)
        ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions = true;

    return bResult;
}

void CPhysical::AddCollisionRecord(CEntity *pEntity)
{
    m_nPhysicalFlags.bCollidedThisFrame = true;
    m_LastCollisionTime = CTimer::GetTimeInMilliseconds();

    // a car crash sets off an armed car alarm (fitted, not sounding) for 15 seconds
    if (GetType() == ENTITY_TYPE_VEHICLE && pEntity->GetType() == ENTITY_TYPE_VEHICLE)
    {
        if (((CVehicle *)this)->CarAlarmState == CAR_ALARM_FITTED)
            ((CVehicle *)this)->CarAlarmState = CAR_ALARM_DURATION;
        if (((CVehicle *)pEntity)->CarAlarmState == CAR_ALARM_FITTED)
            ((CVehicle *)pEntity)->CarAlarmState = CAR_ALARM_DURATION;
    }

    if (GetUsesCollisionRecords())
    {
        for (int32 i = 0; i < m_nNoOfCollisionRecords; i++)
        {
            if (m_aCollisionRecordPtrs[i] == pEntity)
                return;
        }

        if (m_nNoOfCollisionRecords < PHYSICAL_MAX_COLLISION_RECORDS)
        {
            m_aCollisionRecordPtrs[m_nNoOfCollisionRecords] = pEntity;
            m_nNoOfCollisionRecords++;
        }
    }
}

bool CPhysical::GetHasCollidedWith(CEntity *pEntity)
{
    if (!GetUsesCollisionRecords())
        return false;

    for (int32 i = 0; i < m_nNoOfCollisionRecords; i++)
    {
        if (m_aCollisionRecordPtrs[i] == pEntity)
            return true;
    }

    return false;
}

bool CPhysical::GetHasCollidedWithAnyObject()
{
    if (!GetUsesCollisionRecords())
        return false;

    for (int32 i = 0; i < m_nNoOfCollisionRecords; i++)
    {
        if (m_aCollisionRecordPtrs[i])
        {
            if (m_aCollisionRecordPtrs[i]->GetIsTypeObject())
                return true;
        }
    }

    return false;
}

bool CPhysical::ApplyCollision(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude)
{
    // The three named constants come first, as the original numbers three more locals ahead of the ped branch (fmb,
    // 2026-11-24; was FAKEMATCH PC #1153's three unused locals): with fewer, its dot product loads m_vecMoveSpeed.x and
    // multiplies by the normal's x, where the original loads the normal first. A vehicle hit on a steep slope (a normal
    // below fSteepNormalZ) keeps only part of the force's z
    const float fSteepNormalZ = 0.7f;
    const float fSteepForceMult = 0.3f;
    const float fRelVelSqr = 1.0f;

    if (m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        if (fSpeedAlongNormal < 0.0f)
        {
            fImpulseMagnitude = -fSpeedAlongNormal * m_fMass;
            {
                CVector vecForce = colPoint.GetNormal() * fImpulseMagnitude;
                ApplyMoveForce(vecForce);
            }

            AudioEngine.ReportCollision(this, pEntity, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitude / m_fMass,
                                        fRelVelSqr, false, false);
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffset = colPoint.GetPosition() - GetMatrix().GetTranslate();
        CVector vecSpeed = GetSpeed(vecOffset);
        CVector vecCollisionNormal = colPoint.GetNormal();
        float fSpeedAlongNormal = DotProduct(vecSpeed, vecCollisionNormal);
        if (fSpeedAlongNormal < 0.0f)
        {
            CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
            float fMass = 1.0f / (1.0f / m_fMass +
                                  CrossProduct(vecOffset - vecCOM, vecCollisionNormal).MagnitudeSqr() / m_fTurnMass);
            fImpulseMagnitude = -(1.0f + m_fElasticity) * fSpeedAlongNormal * fMass;

            CVector vecForce = vecCollisionNormal * fImpulseMagnitude;
            if (GetIsTypeVehicle() && vecCollisionNormal.z < fSteepNormalZ)
                vecForce.z *= fSteepForceMult;

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyForce(vecForce, vecOffset, !GetIsTypeVehicle() || !CWorld::bNoMoreCollisionTorque);

            AudioEngine.ReportCollision(this, pEntity, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitude / fMass,
                                        fRelVelSqr, false, false);
            return true;
        }
        return false;
    }
}

bool CPhysical::ApplyCollision(CPhysical *pPhysical, CColPoint &colPoint, float &fImpulseMagnitudeA,
                               float &fImpulseMagnitudeB)
{
    CVector vecOffsetA;
    CVector vecOffsetB;
    CVector vecSpeedA;
    CVector vecSpeedB;
    CVector vecForceA;
    CVector vecForceB;
    float Va, Vb;
    float Va2, Vb2;
    float Vcog;
    float E;
    float Ma, Mb;
    float TurnMassA, TurnMassB;
    float MassMultA = 1.0f; // libGTASA's location list starts at 1.0f, as the r15c splice of this initialiser gives (crF)
    float MassMultB = 1.0f;
    bool bThisStandingOnPhysical = false;
    bool bPhysicalStandingOnThis = false;
    bool bPhysicalMovingInfiniteMass = false;

    if (pPhysical->m_nPhysicalFlags.bPedPhysics && !m_nPhysicalFlags.bDoorPhysics)
    {
        MassMultA = 10.0f;
        if (pPhysical->GetIsTypePed() && ((CPed *)pPhysical)->m_pGroundPhysical == this)
            bPhysicalStandingOnThis = true;
    }
    else
    {
        if (m_nPhysicalFlags.bExtraHeavy)
            MassMultA = 2.0f;
        else
            MassMultA = 1.0f;
    }

    if (m_nPhysicalFlags.bPedPhysics)
    {
        if (GetIsTypePed() && ((CPed *)this)->IsPlayer() && pPhysical->GetIsTypeVehicle() &&
            (pPhysical->GetStatus() == STATUS_ABANDONED || pPhysical->GetStatus() == STATUS_WRECKED ||
             m_nFlags.bHasHitWall))
            MassMultB = 1.0f / (1.0f + MAX(0.0f, pPhysical->m_fMass - 2000.0f) * 0.0002f);
        else if (!pPhysical->m_nPhysicalFlags.bDoorPhysics)
            MassMultB = 10.0f;

        if (GetIsTypePed() && ((CPed *)this)->m_pGroundPhysical == pPhysical)
        {
            bThisStandingOnPhysical = true;
            MassMultB = 10.0f;
        }
    }
    else if (GetIsTypeVehicle() && ((CVehicle *)this)->m_pVehicleBeingTowed)
        MassMultB = (((CVehicle *)this)->m_pVehicleBeingTowed->m_fMass + m_fMass) / m_fMass;
    else
    {
        if (pPhysical->m_nPhysicalFlags.bExtraHeavy)
            MassMultB = 2.0f;
        else
            MassMultB = 1.0f;
    }

    if ((pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bInfiniteMassFixed) ||
        (pPhysical->m_pAttachToEntity && !pPhysical->m_nPhysicalFlags.bHangingPhysics))
    {
        bPhysicalMovingInfiniteMass = true;
        bThisStandingOnPhysical = false;
    }

    CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);
    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOMa = CVector(0.0f, 0.0f, 0.0f);

    if (pPhysical->m_nPhysicalFlags.bHangingPhysics)
        vecCOMb = CVector(0.0f, 0.0f, 0.0f);

    if ((GetIsTypeVehicle() && pPhysical->GetIsTypeObject() &&
         ((CObject *)pPhysical)->m_nObjectFlags.bLampPostCollision) ||
        (pPhysical->GetIsTypeVehicle() && GetIsTypeObject() && ((CObject *)this)->m_nObjectFlags.bLampPostCollision))
        colPoint.GetNormal().z = 0.0f;

    if (pPhysical->GetIsStatic() && !bPhysicalMovingInfiniteMass)
    {
        if (m_nPhysicalFlags.bPedPhysics)
        {
            float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
            if (fSpeedAlongNormal < 0.0f)
            {
                if (!pPhysical->GetIsTypeObject())
                {
                    if (pPhysical->m_nPhysicalFlags.bInfiniteMass)
                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                    else
                        pPhysical->SetIsStatic(false);
                }
                else
                {
                    CObject *pObject = (CObject *)pPhysical;

                    fImpulseMagnitudeA = -fSpeedAlongNormal * m_fMass;
                    fImpulseMagnitudeB = fImpulseMagnitudeA;

                    if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                        pObject->m_pObjectInfo->m_fUprootLimit < 9999.0f &&
                        fImpulseMagnitudeA > pObject->m_pObjectInfo->m_fUprootLimit)
                    {
                        if (CGlass::IsObjectGlass(pObject))
                            CGlass::WindowRespondsToCollision(pObject, fImpulseMagnitudeA, m_vecMoveSpeed,
                                                              colPoint.GetPosition(), false);
                        else if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                        {
                            pPhysical->SetIsStatic(false);
                            CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 2;
                            CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % 30 + 30);
                        }
                    }
                    else
                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                }
            }
        }
        else
        {
            vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
            vecSpeedA = GetSpeed(vecOffsetA);
            if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
                colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
                vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

            float fSpeedAlongNormal = DotProduct(vecSpeedA, colPoint.GetNormal());

            if (fSpeedAlongNormal < 0.0f)
            {
                if (!pPhysical->GetIsTypeObject())
                {
                    if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                    {
                        pPhysical->SetIsStatic(false);
                        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 2;
                        CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % 30 + 30);
                    }
                    else
                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                }
                else
                {
                    CObject *pObject = (CObject *)pPhysical;

                    float fMass =
                        1.0f / (1.0f / m_fMass +
                                CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / m_fTurnMass);

                    if (GetHasHitWall())
                        fImpulseMagnitudeA = -1.0f * fSpeedAlongNormal * fMass;
                    else
                        fImpulseMagnitudeA = -(1.0f + m_fElasticity) * fSpeedAlongNormal * fMass;
                    fImpulseMagnitudeB = fImpulseMagnitudeA;

                    float fSmashMult = 1.0f;
                    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_BIKE)
                        fSmashMult = 3.0f;

                    if (pObject->m_nCollisionDamageEffect && fSmashMult * fImpulseMagnitudeA > 20.0f)
                    {
                        pObject->ObjectDamage(fSmashMult * fImpulseMagnitudeA, &colPoint.GetPosition(),
                                              &colPoint.GetNormal(), this, WEAPONTYPE_UNIDENTIFIED);
                        if (!pObject->m_nFlags.bUsesCollision)
                        {
                            if (!m_nPhysicalFlags.bInfiniteMass)
                            {
                                // through vecForceA on the PS2 (250f80)
                                vecForceA = colPoint.GetNormal() * fImpulseMagnitudeA /
                                            (2.0f * pObject->m_pObjectInfo->m_fCollisionDamageMultiplier);
                                ApplyForce(vecForceA, vecOffsetA, true);
                            }

                            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(),
                                                        colPoint.GetSurfaceTypeB(), colPoint.GetPosition(),
                                                        &colPoint.GetNormal(),
                                                        fImpulseMagnitudeA / fMass * 2.0f *
                                                            pObject->m_pObjectInfo->m_fCollisionDamageMultiplier,
                                                        1.0f, false, false);
                            return false;
                        }
                    }

                    if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                        pObject->m_pObjectInfo->m_fUprootLimit < 9999.0f &&
                        (fImpulseMagnitudeA > pObject->m_pObjectInfo->m_fUprootLimit ||
                         (GetIsStuck() && GetHasHitWall())))
                    {
                        if (CGlass::IsObjectGlass(pObject))
                            CGlass::WindowRespondsToCollision(pObject, fImpulseMagnitudeA, m_vecMoveSpeed,
                                                              colPoint.GetPosition(), false);
                        else
                            pPhysical->SetIsStatic(false);

                        if (pObject->GetModelIndex() == miFireHydrant && !pObject->m_nObjectFlags.bHasExploded)
                        {
                            g_fx.TriggerWaterHydrant(pObject->GetPosition());
                            pObject->m_nObjectFlags.bHasExploded = true;
                        }
                        else if ((pObject->GetModelIndex() == MI_PARKINGMETER ||
                                  pObject->GetModelIndex() == miParkingmeterG) &&
                                 !pObject->m_nObjectFlags.bHasExploded)
                        {
                            CPickups::CreateSomeMoney(pObject->GetPosition(), CGeneral::GetRandomNumber() % 100);
                            pObject->m_nObjectFlags.bHasExploded = true;
                        }
                        else if (pObject->GetIsTypeObject() && !pObject->m_pObjectInfo->m_causesExplosion)
                            pObject->m_nObjectFlags.bHasExploded = true;

                        if (!m_nPhysicalFlags.bInfiniteMass && pObject->m_pObjectInfo->m_fUprootLimit > 200.0f)
                        {
                            static float TEST_HIT_TREE_FORCE_MULT = 0.2f;
                            vecForceA = TEST_HIT_TREE_FORCE_MULT * colPoint.GetNormal() * fImpulseMagnitudeA;
                            ApplyForce(vecForceA, vecOffsetA, true);
                        }
                    }
                    else
                    {
                        if (CGlass::IsObjectGlass(pObject))
                            CGlass::WindowRespondsToSoftCollision(pObject, fImpulseMagnitudeA);

                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                    }
                }
            }
        }

        if (!pPhysical->GetIsStatic())  // the return after, as in ApplySoftCollision
        {
            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                pPhysical->AddToMovingList();
        }
        else
            return false;
    }

    if (m_nPhysicalFlags.bPedPhysics && pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        Ma = m_fMass;
        Mb = pPhysical->m_fMass;

        bool bForceSecondPedResponse = false;

        if (m_nPhysicalFlags.bInfiniteMass || m_nPhysicalFlags.bCoorsFrozenByScript)
        {
            Vcog = Va;
            bForceSecondPedResponse = true;
        }
        else if (pPhysical->m_nPhysicalFlags.bInfiniteMass || pPhysical->m_nPhysicalFlags.bCoorsFrozenByScript)
            Vcog = Vb;
        else if (((CPed *)this)->m_nPedFlags.bPushOtherPeds)
        {
            static float PED_PUSH_PED_MULT = 4.0f;
            Vcog = (PED_PUSH_PED_MULT * Ma * Va + Mb * Vb) / (PED_PUSH_PED_MULT * Ma + Mb);
            bForceSecondPedResponse = true;
        }
        else
            Vcog = MIN(Vb, 0.0f);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;

            vecForceA = colPoint.GetNormal() * fImpulseMagnitudeA;  // the forces, not the speeds, on the PS2 (2516f0)
            if (!m_nPhysicalFlags.bInfiniteMass && !m_nPhysicalFlags.bCoorsFrozenByScript)
            {
                ApplyMoveForce(vecForceA);

                AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                            colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma,
                                            1.0f, false, false);
            }

            if (bForceSecondPedResponse)
            {
                if (pPhysical->GetHasHitWall())
                    Vb2 = Vcog;
                else
                    Vb2 = Vcog + E * -(Vb - Vcog);

                fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

                vecForceB = colPoint.GetNormal() * -fImpulseMagnitudeB;
                if (!pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bCoorsFrozenByScript)
                {
                    if (pPhysical->GetIsInSafePosition())
                        pPhysical->UnsetIsInSafePosition();

                    pPhysical->ApplyMoveForce(vecForceB);

                    AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                                colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb,
                                                1.0f, false, false);
                }
            }
            return true;
        }
        return false;
    }
    else if (m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();
        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        Ma = m_fMass * MassMultA;
        if (pPhysical->m_nPhysicalFlags.bDoorPhysics)
            Mb = 1.0f / (CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                         (pPhysical->m_fTurnMass * MassMultB));
        else
            Mb = 1.0f / (1.0f / (pPhysical->m_fMass * MassMultB) +
                         CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                             (pPhysical->m_fTurnMass * MassMultB));

        if (bPhysicalMovingInfiniteMass)
            Vcog = Vb;
        else
            Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog + E * -(Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * -(fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;

                if (bThisStandingOnPhysical)
                {
                    vecForceA.x *= 2.0f;
                    vecForceA.y *= 2.0f;
                }

                ApplyMoveForce(vecForceA);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass && !bThisStandingOnPhysical)
            {
                if (pPhysical->GetIsInSafePosition())
                    pPhysical->UnsetIsInSafePosition();

                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else if (pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        if (m_nPhysicalFlags.bDoorPhysics)
            Ma = 1.0f /
                 (CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (m_fTurnMass * MassMultA));
        else
            Ma = 1.0f /
                 (1.0f / (m_fMass * MassMultA) +
                  CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (m_fTurnMass * MassMultA));
        Mb = pPhysical->m_fMass * MassMultB;

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog + E * -(Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass && !bPhysicalStandingOnThis)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;
                ApplyForce(vecForceA, vecOffsetA, true);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceB.z < 0.0f)
                {
                    vecForceB.z = 0.0f;
                    if (CMaths::Abs(Va) < 0.01f)
                        vecForceB *= 0.5f;
                }

                if (bPhysicalStandingOnThis)
                {
                    vecForceB.x *= 2.0f;
                    vecForceB.y *= 2.0f;
                }

                if (pPhysical->GetIsInSafePosition())
                    pPhysical->UnsetIsInSafePosition();

                pPhysical->ApplyMoveForce(vecForceB);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else
    {
        vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
        vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();

        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        if (m_nPhysicalFlags.bDoorPhysics)
            Ma = 1.0f /
                 (CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (m_fTurnMass * MassMultA));
        else
            Ma = 1.0f /
                 (1.0f / (m_fMass * MassMultA) +
                  CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (m_fTurnMass * MassMultA));

        if (pPhysical->m_nPhysicalFlags.bDoorPhysics)
            Mb = 1.0f / (CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                         (pPhysical->m_fTurnMass * MassMultB));
        else
            Mb = 1.0f / (1.0f / (pPhysical->m_fMass * MassMultB) +
                         CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                             (pPhysical->m_fTurnMass * MassMultB));

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog + E * -(Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (GetIsTypeVehicle() && !GetHasHitWall() && !m_nPhysicalFlags.bInfiniteMass)
            {
                if (colPoint.GetNormal().z < 0.7f)
                    vecForceA.z *= 0.3f;

                if (TreatAsPlayerForCollisions())
                    vecOffsetA *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                {
                    vecSpeedA = -0.3f * vecForceA;
                    ApplyFrictionForce(vecSpeedA, vecOffsetA);
                }
            }

            if (pPhysical->GetIsTypeVehicle() && !pPhysical->GetHasHitWall() &&
                !pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (colPoint.GetNormal().z * -1.0f < 0.7f)
                    vecForceB.z *= 0.3f;

                if (pPhysical->TreatAsPlayerForCollisions())
                    vecOffsetB *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                {
                    vecSpeedB = -0.3f * vecForceB;
                    pPhysical->ApplyFrictionForce(vecSpeedB, vecOffsetB);
                }
            }

            if (CCheat::IsCheatActive(CCheat::SUPERPOWERCAR_CHEAT))
            {
                if (FindPlayerVehicle() == this && pPhysical->GetIsTypeVehicle() &&
                    ((CVehicle *)pPhysical)->GetVehicleCreatedBy() != MISSION_VEHICLE)
                    pPhysical->m_nPhysicalFlags.bDoGravity = false;

                if (FindPlayerVehicle() == pPhysical && GetIsTypeVehicle() &&
                    ((CVehicle *)this)->GetVehicleCreatedBy() != MISSION_VEHICLE)
                    m_nPhysicalFlags.bDoGravity = false;
            }

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyForce(vecForceA, vecOffsetA, true);

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (pPhysical->GetIsInSafePosition())
                    pPhysical->UnsetIsInSafePosition();

                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
    }

    return false;
}

bool CPhysical::ApplyCollisionAlt(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude, CVector &vecMoveInc,
                                  CVector &vecTurnInc)
{
    if (m_pAttachToEntity && m_pAttachToEntity->GetIsPhysical() && m_pAttachToEntity->GetType() != ENTITY_TYPE_PED)
    {
        float fTempImpulseMagnitude = 0.0f;
        // a copy moved to the attached entity for hanging physics, which the PS2 makes and doesn't use (253880)
        CColPoint tempAttachCol = colPoint;
        if (m_nPhysicalFlags.bHangingPhysics)
            tempAttachCol.SetPosition(m_pAttachToEntity->GetPosition());
        ((CPhysical *)m_pAttachToEntity)->ApplySoftCollision(pEntity, colPoint, fTempImpulseMagnitude);
    }

    if (m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        if (fSpeedAlongNormal < 0.0f)
        {
            fImpulseMagnitude = -fSpeedAlongNormal * m_fMass;
            {
                CVector vecForce = colPoint.GetNormal() * fImpulseMagnitude;
                ApplyMoveForce(vecForce);
            }

            AudioEngine.ReportCollision(this, pEntity, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitude / m_fMass,
                                        1.0f, false, false);
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffset = colPoint.GetPosition() - GetMatrix().GetTranslate();

        CVector vecSpeed = GetSpeed(vecOffset);

        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
        {
            vecSpeed += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffset);
        }

        CVector vecCollisionNormal = colPoint.GetNormal();

        float fSpeedAlongNormal = DotProduct(vecSpeed, vecCollisionNormal);

        if (fSpeedAlongNormal < 0.0f)
        {
            float fTurnMass = m_fTurnMass;  // unused: libGTASA's DWARF declares it
            CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
            if (m_nPhysicalFlags.bHangingPhysics)
                vecCOM = CVector(0.0f, 0.0f, 0.0f);

            float fMass = 1.0f / (1.0f / m_fMass +
                                  CrossProduct(vecOffset - vecCOM, vecCollisionNormal).MagnitudeSqr() / m_fTurnMass);

            float fSpeedLimit = CTimer::GetTimeStep() * PHYSICAL_GRAVITY;
            int16 nMaybeDoLessBouncyCollision = 0;
            if (GetIsTypeObject())
            {
                nMaybeDoLessBouncyCollision = 1;
                fSpeedLimit *= OBJECT_SPEED_LIMIT;
            }
            else if (GetIsTypeVehicle() && !m_nPhysicalFlags.bIsInWater)
            {
                if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
                    (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED))
                {
                    nMaybeDoLessBouncyCollision = 3;
                    fSpeedLimit *= BIKE_SPEED_LIMIT_MULT;
                }
                else if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    nMaybeDoLessBouncyCollision = 4;
                    fSpeedLimit *= BOAT_SPEED_LIMIT_MULT;
                }
                else if (GetMatrix().GetUp().z < -0.3f)
                {
                    nMaybeDoLessBouncyCollision = 2;
                    fSpeedLimit *= UPSIDEDOWN_SPEED_LIMIT;
                }
            }

            float fSpeedForAudio = 1.0f;
            if (nMaybeDoLessBouncyCollision == 1 && !GetHasContacted() && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = OBJECT_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }

            // the PS2 multiplies by the speed, then the mass, in each arm (2541a8); the bike arm before the upside-down
            // one, where Android has them the other way round
            if (nMaybeDoLessBouncyCollision == 3 && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = BIKE_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }
            else if (nMaybeDoLessBouncyCollision == 2 && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                     CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = UPSIDEDOWN_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }
            else if (nMaybeDoLessBouncyCollision == 4 && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                     CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = BOAT_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }
            else if (GetIsTypeVehicle() && ((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                     (colPoint.GetSurfaceTypeB() == SURFACE_TYPE_WOOD_SOLID || vecCollisionNormal.z < 0.5f))
            {
                fImpulseMagnitude = -(1.0f + 2.0f * m_fElasticity) * fSpeedAlongNormal * fMass;
            }
            else
            {
                fImpulseMagnitude = -(1.0f + m_fElasticity) * fSpeedAlongNormal * fMass;
            }

            CVector vecForce = vecCollisionNormal * fImpulseMagnitude;

            if (m_nPhysicalFlags.bHangingPhysics || m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bPoolBallPhysics)
            {
                ApplyForce(vecForce, vecOffset, true);
            }
            else
            {
                CVector vecMoveForce = vecForce / m_fMass;
                if (GetIsTypeVehicle())
                {
                    if (GetHasHitWall() &&
                        (m_vecMoveSpeed.MagnitudeSqr() > 0.1f ||
                         !(pEntity->GetIsTypeBuilding() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass)))
                        vecMoveInc += vecMoveForce;
                    else
                        vecMoveInc += vecMoveForce * 1.2f;

                    vecForce *= 0.8f;
                }
                else
                    vecMoveInc += vecMoveForce;

                CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
                CVector vecTurnForce = CrossProduct(vecOffset - vecCOM, vecForce) / m_fTurnMass;
                vecTurnInc += vecTurnForce;
            }

            AudioEngine.ReportCollision(this, pEntity, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitude / fMass,
                                        fSpeedForAudio, false, false);
            return true;
        }
        return false;
    }
}

// after ApplyCollision's statics, where the original's .sdata has them
float SOFTCOL_DEPTH_MIN = 0.5f;
float SOFTCOL_DEPTH_MULT = 2.0f;
float SOFTCOL_SPEED_MULT = 0.95f;
float SOFTCOL_SPEED_MULT2 = 1.05f;
float SOFTCOL_CARLINE_SPEED_MULT = 0.4f;
float DAMPING_LIMIT_IN_FRAME = 0.25f;
float DAMPING_LIMIT_OF_SPRING_FORCE = 0.999f;

// Android returns false in the non-wheel arm's `else`; here it only zeroes the impulse and the test below returns
// false, which puts that arm after the `return true` as the original has it
bool CPhysical::ApplySoftCollision(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude)
{
    if (m_nPhysicalFlags.bPedPhysics)
        ApplyCollision(pEntity, colPoint, fImpulseMagnitude);

    CVector vecOffset = colPoint.GetPosition() - GetMatrix().GetTranslate();
    CVector vecSpeed = GetSpeed(vecOffset);
    CVector vecCollisionNormal = colPoint.GetNormal();
    float SPEED_MULT = SOFTCOL_SPEED_MULT;

    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK)
    {
        float fNormComponent = DotProduct(vecCollisionNormal, GetMatrix().GetUp());
        if (fNormComponent < -0.9f)
            return false;

        if (fNormComponent < 0.0f)
        {
            vecCollisionNormal -= fNormComponent * GetMatrix().GetUp();
            vecCollisionNormal.Normalise();
        }
        else if (fNormComponent > 0.5f)
        {
            SPEED_MULT = SOFTCOL_SPEED_MULT2;
        }
    }

    float fSpeedAlongNormal = DotProduct(vecSpeed, vecCollisionNormal);

    float fTurnMass;  // unused: libGTASA's DWARF declares it
    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOM = CVector(0.0f, 0.0f, 0.0f);

    float fMass =
        1.0f / (1.0f / m_fMass + CrossProduct(vecOffset - vecCOM, vecCollisionNormal).MagnitudeSqr() / m_fTurnMass);

    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_CAR &&
        colPoint.GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
        colPoint.GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
    {
        // the time step last on the PS2 (254940)
        fImpulseMagnitude = colPoint.GetDepth() * SOFTCOL_DEPTH_MULT * fMass * PHYSICAL_GRAVITY * CTimer::GetTimeStep();
        if (fSpeedAlongNormal < 0.0f)
            fImpulseMagnitude -= SOFTCOL_CARLINE_SPEED_MULT * fSpeedAlongNormal * fMass;

        float fTempNormal = DotProduct(vecCollisionNormal, GetMatrix().GetRight());
        vecCollisionNormal -= 0.9f * fTempNormal * GetMatrix().GetRight();  // the 0.9f outside the local (25495c)
    }
    else
    {
        fImpulseMagnitude = MIN(SOFTCOL_DEPTH_MIN, colPoint.GetDepth()) * SOFTCOL_DEPTH_MULT * fMass * PHYSICAL_GRAVITY *
                            CTimer::GetTimeStep();
        if (fSpeedAlongNormal < 0.0f)
            fImpulseMagnitude -= SPEED_MULT * fSpeedAlongNormal * fMass;
        else
            fImpulseMagnitude = 0.0f;
    }

    if (fImpulseMagnitude != 0.0f)
    {
        CVector vecForce = vecCollisionNormal * fImpulseMagnitude;
        ApplyForce(vecForce, vecOffset, true);

        if (fImpulseMagnitude < 0.0f)
            fImpulseMagnitude *= -1.0f;
        return true;
    }

    return false;
}

// Android's with PC's mass multiplier and impulse forms. Every branch but the last has its own `return false` (as in
// ApplyCollision(CPhysical *)): with those the last two branches share one pair of ReportCollision calls, as the
// original does. The branch where only pPhysical is a ped zeroes vecForceB.z before the 0.01 test, and the other car's
// normal is tested as `z * -1.0f < 0.7f`. Android declares TurnMassA and TurnMassB and never uses them; here each holds
// the cross product's term of its mass, which is what gives the ped-ped branch's dot product the original's operand
// order (one more valued local each) and keeps the last branch's second CrossProduct call inside its scheduling
// region (docs/symptoms/2026-11-13-0407-a-declared-local).
// ProcessCollisionSectorList only matches with this compiled above it.
bool CPhysical::ApplySoftCollision(CPhysical *pPhysical, CColPoint &colPoint, float &fImpulseMagnitudeA,
                                   float &fImpulseMagnitudeB)
{
    CVector vecOffsetA;
    CVector vecOffsetB;
    CVector vecSpeedA;
    CVector vecSpeedB;
    CVector vecForceA;
    CVector vecForceB;
    float Va, Vb;
    float Va2, Vb2;
    float Vcog;
    float E;
    float Ma, Mb;
    float MassMultA, MassMultB;
    float TurnMassA, TurnMassB;
    bool bThisStandingOnPhysical = false;
    bool bPhysicalStandingOnThis = false;
    bool bPhysicalMovingInfiniteMass = false;

    // the hanging flag tested first, in both (254bac)
    if (pPhysical->m_nPhysicalFlags.bPedPhysics && !m_nPhysicalFlags.bHangingPhysics && !m_nPhysicalFlags.bDoorPhysics)
    {
        MassMultA = 10.0f;
        if (((CPed *)pPhysical)->m_pGroundPhysical == this)
            bPhysicalStandingOnThis = true;
    }
    else
    {
        if (m_nPhysicalFlags.bExtraHeavy)
            MassMultA = 2.0f;
        else
            MassMultA = 1.0f;
    }

    if (m_nPhysicalFlags.bPedPhysics && !pPhysical->m_nPhysicalFlags.bHangingPhysics &&
        !pPhysical->m_nPhysicalFlags.bDoorPhysics)
    {
        if (GetIsTypePed() && ((CPed *)this)->IsPlayer() && pPhysical->GetIsTypeVehicle() &&
            (pPhysical->GetStatus() == STATUS_ABANDONED || pPhysical->GetStatus() == STATUS_WRECKED ||
             m_nFlags.bHasHitWall))
            MassMultB = 1.0f / (1.0f + MAX(0.0f, pPhysical->m_fMass - 2000.0f) * 0.0002f);
        else
            MassMultB = 10.0f;

        if (GetIsTypePed() && ((CPed *)this)->m_pGroundPhysical == pPhysical)
            bThisStandingOnPhysical = true;
    }
    else
    {
        if (pPhysical->m_nPhysicalFlags.bExtraHeavy)
            MassMultB = 2.0f;
        else
            MassMultB = 1.0f;
    }

    if (pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bInfiniteMassFixed)
    {
        bPhysicalMovingInfiniteMass = true;
        bThisStandingOnPhysical = false;
    }

    CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);

    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOMa = CVector(0.0f, 0.0f, 0.0f);

    if (pPhysical->m_nPhysicalFlags.bHangingPhysics)
        vecCOMb = CVector(0.0f, 0.0f, 0.0f);

    if (pPhysical->GetIsStatic() && !bPhysicalMovingInfiniteMass)
    {
        if (m_nPhysicalFlags.bPedPhysics)
            return ApplySoftCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);

        vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
        vecSpeedA = GetSpeed(vecOffsetA);

        float fSpeedAlongNormal = DotProduct(vecSpeedA, colPoint.GetNormal());

        if (fSpeedAlongNormal < 0.0f)
        {
            if (!pPhysical->GetIsTypeObject())
            {
                if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                {
                    pPhysical->SetIsStatic(false);
                    CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 2;
                    CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % 30 + 30);
                }
            }
            else
            {
                CObject *pObject = (CObject *)pPhysical;

                float fMass =
                    1.0f / (1.0f / m_fMass +
                            CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / m_fTurnMass);

                // the speed, then the mass, on the PS2 (255194)
                if (GetHasHitWall())
                    fImpulseMagnitudeA = -1.0f * fSpeedAlongNormal * fMass;
                else
                    fImpulseMagnitudeA = -(1.0f + m_fElasticity) * fSpeedAlongNormal * fMass;
                fImpulseMagnitudeB = fImpulseMagnitudeA;

                if (pObject->m_nCollisionDamageEffect && fImpulseMagnitudeA > 20.0f)
                {
                    pObject->ObjectDamage(fImpulseMagnitudeA, &colPoint.GetPosition(), &colPoint.GetNormal(), this,
                                          WEAPONTYPE_UNIDENTIFIED);
                    if (!pObject->m_nFlags.bUsesCollision)
                    {
                        if (!m_nPhysicalFlags.bInfiniteMass)
                        {
                            vecForceA = 0.2f * colPoint.GetNormal() * fImpulseMagnitudeA;  // through vecForceA (2552a0)
                            ApplyForce(vecForceA, vecOffsetA, true);
                        }

                        AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(),
                                                    colPoint.GetSurfaceTypeB(), colPoint.GetPosition(),
                                                    &colPoint.GetNormal(), fImpulseMagnitudeA * 0.2f / fMass, 1.0f,
                                                    false, false);
                        return false;
                    }
                }

                if ((fImpulseMagnitudeA > pObject->m_pObjectInfo->m_fUprootLimit || GetIsStuck()) &&
                    !pPhysical->m_nPhysicalFlags.bInfiniteMass)
                {
                    if (CGlass::IsObjectGlass(pObject))
                        CGlass::WindowRespondsToCollision(pObject, fImpulseMagnitudeA, m_vecMoveSpeed,
                                                          colPoint.GetPosition(), false);
                    else if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                        pPhysical->SetIsStatic(false);

                    if (pObject->GetModelIndex() == miFireHydrant && !pObject->m_nObjectFlags.bHasExploded)
                    {
                        g_fx.TriggerWaterHydrant(pObject->GetPosition());
                        pObject->m_nObjectFlags.bHasExploded = true;
                    }
                    else if ((pObject->GetModelIndex() == MI_PARKINGMETER ||
                              pObject->GetModelIndex() == miParkingmeterG) &&
                             !pObject->m_nObjectFlags.bHasExploded)
                    {
                        CPickups::CreateSomeMoney(pObject->GetPosition(), CGeneral::GetRandomNumber() % 100);
                        pObject->m_nObjectFlags.bHasExploded = true;
                    }
                    else if (pObject->GetIsTypeObject() &&
                             !CModelInfo::GetModelInfo(pObject->GetModelIndex())->AsAtomicModelInfoPtr())
                        pObject->m_nObjectFlags.bHasExploded = true;
                }
                else
                {
                    if (CGlass::IsObjectGlass(pObject))
                        CGlass::WindowRespondsToSoftCollision(pObject, fImpulseMagnitudeA);

                    vecForceA = colPoint.GetNormal() * fImpulseMagnitudeA;
                    if (GetIsTypeVehicle() && colPoint.GetNormal().z < 0.7f)
                        vecForceA.z *= 0.3f;

                    if (!m_nPhysicalFlags.bInfiniteMass)
                        ApplyForce(vecForceA, vecOffsetA, !GetIsTypeVehicle() || !CWorld::bNoMoreCollisionTorque);

                    AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                                colPoint.GetPosition(), &colPoint.GetNormal(),
                                                fImpulseMagnitudeA / fMass, 1.0f, false, false);
                    return true;
                }
            }
        }

        if (!pPhysical->GetIsStatic())  // the return after, on the PS2 (255778)
        {
            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                pPhysical->AddToMovingList();
        }
        else
            return false;
    }

    if (m_nPhysicalFlags.bPedPhysics && pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        Ma = m_fMass;
        Mb = pPhysical->m_fMass;

        bool bForceSecondPedResponse = false;

        if (((CPed *)this)->GetPedState() == PED_FOLLOW_PATH)
        {
            Vcog = (2.0f * Ma * Va + Mb * Vb) / (2.0f * Ma + Mb);
            bForceSecondPedResponse = true;
        }
        else
            Vcog = MIN(Vb, 0.0f);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;

            vecForceA = colPoint.GetNormal() * fImpulseMagnitudeA;  // the forces, not the speeds, on the PS2 (2559b8)
            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyMoveForce(vecForceA);

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);

            if (bForceSecondPedResponse && Vb - Vcog < 0.0f)
            {
                if (pPhysical->GetHasHitWall())
                    Vb2 = Vcog;
                else
                    Vb2 = Vcog + E * -(Vb - Vcog);

                fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

                vecForceB = colPoint.GetNormal() * -fImpulseMagnitudeB;
                if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                    pPhysical->ApplyMoveForce(vecForceB);

                AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                            colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb,
                                            1.0f, false, false);
            }
            return true;
        }
        return false;
    }
    else if (m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();
        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        Ma = m_fMass * MassMultA;
        // the PS2 divides by the turn mass in Mb's expression, the multipliers after the masses (2557a4)
        TurnMassB = CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr();
        Mb = 1.0f / (1.0f / (pPhysical->m_fMass * MassMultB) + TurnMassB / (pPhysical->m_fTurnMass * MassMultB));

        if (bPhysicalMovingInfiniteMass)
            Vcog = Vb;
        else
            Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog + E * -(Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * -(fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;

                if (bThisStandingOnPhysical)
                {
                    vecForceA.x *= 2.0f;
                    vecForceA.y *= 2.0f;
                }

                ApplyMoveForce(vecForceA);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass && !bThisStandingOnPhysical)
                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else if (pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        TurnMassA = CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr();
        Ma = 1.0f / (1.0f / (m_fMass * MassMultA) + TurnMassA / (m_fTurnMass * MassMultA));
        Mb = pPhysical->m_fMass * MassMultB;

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog + E * -(Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass && !bPhysicalStandingOnThis)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;
                ApplyForce(vecForceA, vecOffsetA, true);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceB.z < 0.0f)
                {
                    vecForceB.z = 0.0f;
                    if (CMaths::Abs(Va) < 0.01f)  // a float on the PS2 (2567d0)
                        vecForceB *= 0.5f;
                }

                if (bPhysicalStandingOnThis)
                {
                    vecForceB.x *= 2.0f;
                    vecForceB.y *= 2.0f;
                }

                pPhysical->ApplyMoveForce(vecForceB);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else
    {
        vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
        vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();

        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        Ma = 1.0f /
             (1.0f / (m_fMass * MassMultA) +
              CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (m_fTurnMass * MassMultA));
        Mb = 1.0f / (1.0f / (pPhysical->m_fMass * MassMultB) +
                     CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                         (pPhysical->m_fTurnMass * MassMultB));

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) / 2.0f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog + E * -(Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog + E * -(Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (GetIsTypeVehicle() && !GetHasHitWall())
            {
                if (colPoint.GetNormal().z < 0.7f)
                    vecForceA.z *= 0.3f;

                if (TreatAsPlayerForCollisions())  // (257090)
                    vecOffsetA *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                {
                    vecSpeedA = -0.3f * vecForceA;  // through vecSpeedA on the PS2 (2575f0)
                    ApplyFrictionForce(vecSpeedA, vecOffsetA);
                }
            }

            if (pPhysical->GetIsTypeVehicle() && !pPhysical->GetHasHitWall())
            {
                if (colPoint.GetNormal().z * -1.0f < 0.7f)
                    vecForceB.z *= 0.3f;

                if (pPhysical->TreatAsPlayerForCollisions())
                    vecOffsetB *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                {
                    vecSpeedB = -0.3f * vecForceB;
                    pPhysical->ApplyFrictionForce(vecSpeedB, vecOffsetB);
                }
            }

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyForce(vecForceA, vecOffsetA, true);

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                // UnsetIsInSafePosition() spelled out: the original neither calls nor inlines it here
                if (pPhysical->GetIsInSafePosition())
                {
                    pPhysical->m_vecMoveSpeed *= -1.0f;
                    pPhysical->m_vecTurnSpeed *= -1.0f;
                    pPhysical->ApplySpeed();
                    pPhysical->m_vecMoveSpeed *= -1.0f;
                    pPhysical->m_vecTurnSpeed *= -1.0f;
                    pPhysical->SetIsInSafePosition(false);
                }

                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.GetPosition(), &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
    }

    return false;
}

bool CPhysical::ApplySpringCollision(float fSpringStrength, CVector &vecDirection, CVector &vecOffset,
                                     float fCompressionRatio, float fSuspensionBias, float &fImpulseMagnitude)
{
    // bracketed as in ApplySpringCollisionAlt: libGTASA's 3622 has the subtraction at 29, one character after
    // `\tfloat fCompression = 1.0f ` (the body's tab depth from 3629's MIN at 19 and 3635's ApplyForce at 2)
    float fCompression = (1.0f - fCompressionRatio);
    if (fCompression <= 0.0f)
        return true;

    float timeStep = MIN(CTimer::GetTimeStep(), PHYSICAL_SPRING_MAX_TIMESTEP);
    // Android's product: the PS2 (0x2574E0) multiplies by 0.008f and 2.0f in turn
    fImpulseMagnitude = timeStep * (fCompression * (m_fMass * 0.008f * 2.0f * fSpringStrength)) * fSuspensionBias;

    CVector vecForce = vecDirection * -fImpulseMagnitude;
    ApplyForce(vecForce, vecOffset, true);
    return true;
}

// The parentheses round fCompression's value give the original's y, z, x order of the dot product's terms (without
// them cl sums z, y, x). They're the original's: libGTASA's 3646 has the subtraction at 29, one character after
// `\tfloat fCompression = 1.0f ` (the body's tab depth from 3657's MIN at 19), as in ApplySpringCollision's 3622
bool CPhysical::ApplySpringCollisionAlt(float fSpringStrength, CVector &vecDirection, CVector &vecOffset,
                                        float fCompressionRatio, float fSuspensionBias, CVector &vecColNormal,
                                        float &fImpulseMagnitude)
{
    float fCompression = (1.0f - fCompressionRatio);
    if (fCompression <= 0.0f)
        return true;

    if (DotProduct(vecDirection, vecColNormal) > 0.0f)
        vecColNormal *= -1.0f;

    float timeStep = MIN(CTimer::GetTimeStep(), PHYSICAL_SPRING_MAX_TIMESTEP);
    // Android's product, which the PS2 has (0.008f and 2.0f at 0x257640); PC's was folded into 0.016f
    // (FAKEMATCH PC #2504 there)
    fImpulseMagnitude = timeStep * (fCompression * (m_fMass * 0.008f * 2.0f * fSpringStrength)) * fSuspensionBias;
    if (m_nPhysicalFlags.bExtraHeavy)
        fImpulseMagnitude *= 0.75f;

    CVector vecForce = vecColNormal * fImpulseMagnitude;
    ApplyForce(vecForce, vecOffset, true);
    return true;
}

bool CPhysical::ApplySpringDampening(float fDampeningScalar, float fSpringForce, CVector &vecDirection,
                                     CVector &vecOffset, CVector &vecSpeed)
{
    float fSpeedAlongDirection = DotProduct(vecSpeed, vecDirection);
    float trueSpeed = DotProduct(GetSpeed(vecOffset), vecDirection);

    float timeStep = MIN(CTimer::GetTimeStep(), PHYSICAL_SPRING_MAX_TIMESTEP);
    float fImpulseMagnitude = fDampeningScalar * timeStep;

    if (m_nPhysicalFlags.bExtraHeavy)
        fImpulseMagnitude *= 2.0f;

    if (fImpulseMagnitude > DAMPING_LIMIT_IN_FRAME)
        fImpulseMagnitude = DAMPING_LIMIT_IN_FRAME;
    else if (fImpulseMagnitude < -DAMPING_LIMIT_IN_FRAME)
        fImpulseMagnitude = -DAMPING_LIMIT_IN_FRAME;

    fImpulseMagnitude = -fSpeedAlongDirection * fImpulseMagnitude;

    if (fImpulseMagnitude > 0.0f && trueSpeed + fImpulseMagnitude > 0.0f)
    {
        if (trueSpeed < 0.0f)
            fImpulseMagnitude = -trueSpeed;
        else
            fImpulseMagnitude = 0.0f;
    }
    else if (fImpulseMagnitude < 0.0f && trueSpeed + fImpulseMagnitude < 0.0f)
    {
        if (trueSpeed > 0.0f)
            fImpulseMagnitude = -trueSpeed;
        else
            fImpulseMagnitude = 0.0f;
    }

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    float fMass = 1.0f / (1.0f / m_fMass + CrossProduct(vecOffset - vecCOM, vecDirection).MagnitudeSqr() / m_fTurnMass);

    fImpulseMagnitude *= fMass;
    if (fImpulseMagnitude > CMaths::Abs(fSpringForce) * DAMPING_LIMIT_OF_SPRING_FORCE)
        fImpulseMagnitude = CMaths::Abs(fSpringForce) * DAMPING_LIMIT_OF_SPRING_FORCE;

    ApplyForce(fImpulseMagnitude * vecDirection, vecOffset, true);
    return true;
}

bool CPhysical::ApplyFriction(float fAdhesiveLimit, CColPoint &colPoint)
{
    if (m_nPhysicalFlags.bInfiniteMass)
        return false;

    if (m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurface = m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormal;
        float fSpeedAlongSurface = vecSpeedAlongSurface.Magnitude();

        if (fSpeedAlongSurface > 0.0f)
        {
            CVector vecNormalAlongSurface = vecSpeedAlongSurface / fSpeedAlongSurface;

            float fImpulseMagnitude = -fSpeedAlongSurface;

            fAdhesiveLimit *= CTimer::GetTimeStep() / m_fMass;
            if (fImpulseMagnitude < -fAdhesiveLimit)
                fImpulseMagnitude = -fAdhesiveLimit;

            CVector vecForce = vecNormalAlongSurface * fImpulseMagnitude;
            vecForce.z = 0.0f;

            m_vecMoveFriction += vecForce;
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffset = colPoint.GetPosition() - GetMatrix().GetTranslate();

        CVector vecSpeed = GetSpeed(vecOffset);

        float fSpeedAlongNormal = DotProduct(vecSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurface = vecSpeed - colPoint.GetNormal() * fSpeedAlongNormal;
        float fSpeedAlongSurface = vecSpeedAlongSurface.Magnitude();

        if (fSpeedAlongSurface > 0.0f)
        {
            CVector vecNormalAlongSurface = vecSpeedAlongSurface / fSpeedAlongSurface;

            CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
            float fMass = 1.0f / (1.0f / m_fMass +
                                  CrossProduct(vecOffset - vecCOM, vecNormalAlongSurface).MagnitudeSqr() / m_fTurnMass);

            float fImpulseMagnitude = -fSpeedAlongSurface * fMass;

            if (fImpulseMagnitude < -fAdhesiveLimit)
                fImpulseMagnitude = -fAdhesiveLimit;

            CVector vecForce = vecNormalAlongSurface * fImpulseMagnitude;

            ApplyFrictionForce(vecForce, vecOffset);

            if (fSpeedAlongSurface > 0.1f)
            {
                if (g_surfaceInfos.GetFrictionEffect(colPoint.GetSurfaceTypeB()) != FRICTION_FX_NONE)
                {
                    if (g_surfaceInfos.GetFrictionEffect(colPoint.GetSurfaceTypeA()) == FRICTION_FX_SPARKS ||
                        GetIsTypeVehicle())
                    {
                        // the PS2 returns from here for a ridden BMX (2580bc) and from the end of the speed test
                        // block, its return false after it (258280)
                        if (GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_BMX &&
                            ((CVehicle *)this)->pDriver &&
                            CMaths::Abs(DotProduct(colPoint.GetNormal(), GetMatrix().GetRight())) < 0.8667f)
                            return true;
                        {
                            const float TWEAK_FRICTION_SPARK_CREATION_MOVESPEED = 0.25f;
                            CVector vecMoveSpeed =
                                fSpeedAlongSurface * TWEAK_FRICTION_SPARK_CREATION_MOVESPEED * vecNormalAlongSurface;

                            const float TWEAK_FRICTION_SPARK_MOVESPEED = 0.25f;
                            float sparkSpeed = TWEAK_FRICTION_SPARK_MOVESPEED * 50.0f * fSpeedAlongSurface;
                            CVector sparkDir = vecNormalAlongSurface;

                            const float TWEAK_FRICTION_ADD_OUTWARD_NORMAL = 0.1f;
                            sparkDir += TWEAK_FRICTION_ADD_OUTWARD_NORMAL * colPoint.GetNormal();

                            const float TWEAK_FRICTION_SPARK_DIRECTION = 0.1f;
                            const int TWEAK_FRICTION_NUM_SPARKS = 8;

                            CVector vec = CrossProduct(colPoint.GetNormal(), m_vecMoveSpeed);
                            vec.Normalise();

                            for (int32 i = 0; i < TWEAK_FRICTION_NUM_SPARKS; i++)
                            {
                                CVector sparkPos = colPoint.GetPosition() + CGeneral::GetRandomNumberInRange(
                                                                                -2.0f * TWEAK_FRICTION_SPARK_DIRECTION,
                                                                                2.0f * TWEAK_FRICTION_SPARK_DIRECTION) *
                                                                                vec;

                                g_fx.AddSparks(sparkPos, sparkDir, sparkSpeed, 1, vecMoveSpeed, false, 0.1f, 1.0f);
                            }
                        }
                    }
                }
            }
            return true;
        }
        return false;
    }
}

// Every DotProduct and Magnitude here takes its x87 order from Vector.h: with the bracketed sum inside Magnitude's
// Sqrt, Android's text matches with no brackets round the calls
bool CPhysical::ApplyFriction(CPhysical *pPhysical, float fAdhesiveLimit, CColPoint &colPoint)
{
    if (m_nPhysicalFlags.bPedPhysics && pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormalA = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurfaceA = m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = pPhysical->m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        float Ma = m_fMass;
        float Mb = pPhysical->m_fMass;

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            fAdhesiveLimit *= CTimer::GetTimeStep();
            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;
            // the original tests A twice here
            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            ApplyFrictionMoveForce(vecForceA);
            pPhysical->ApplyFrictionMoveForce(vecForceB);
            return true;
        }
        return false;
    }
    else if (m_nPhysicalFlags.bPedPhysics)
    {
        if (pPhysical->GetIsTypeVehicle())
            return false;

        CVector vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();

        CVector vecSpeedB = pPhysical->GetSpeed(vecOffsetB);

        float fSpeedAlongNormalA = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(vecSpeedB, colPoint.GetNormal());

        CVector vecSpeedAlongSurfaceA = m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = vecSpeedB - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        float Ma = m_fMass;
        CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);
        float Mb =
            1.0f / (1.0f / pPhysical->m_fMass +
                    CrossProduct(vecOffsetB - vecCOMb, vecNormalAlongSurface).MagnitudeSqr() / pPhysical->m_fTurnMass);

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            fAdhesiveLimit *= CTimer::GetTimeStep();
            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            if (fImpulseMagnitudeB > fAdhesiveLimit)
                fImpulseMagnitudeB = fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            ApplyFrictionMoveForce(vecForceA);
            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                pPhysical->ApplyFrictionForce(vecForceB, vecOffsetB);
            return true;
        }
        return false;
    }
    else if (pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        if (GetIsTypeVehicle())
            return false;

        CVector vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();

        CVector vecSpeedA = GetSpeed(vecOffsetA);

        float fSpeedAlongNormalA = DotProduct(vecSpeedA, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurfaceA = vecSpeedA - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = pPhysical->m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
        float Ma = 1.0f / (1.0f / m_fMass +
                           CrossProduct(vecOffsetA - vecCOMa, vecNormalAlongSurface).MagnitudeSqr() / m_fTurnMass);
        float Mb = pPhysical->m_fMass;

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            fAdhesiveLimit *= CTimer::GetTimeStep();
            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            if (fImpulseMagnitudeB > fAdhesiveLimit)
                fImpulseMagnitudeB = fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyFrictionForce(vecForceA, vecOffsetA);
            pPhysical->ApplyFrictionMoveForce(vecForceB);
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
        CVector vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();

        CVector vecSpeedA = GetSpeed(vecOffsetA);
        CVector vecSpeedB = pPhysical->GetSpeed(vecOffsetB);

        float fSpeedAlongNormalA = DotProduct(vecSpeedA, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(vecSpeedB, colPoint.GetNormal());

        // static here, and the bound is worked out at run time from two of them, which libGTASA's clang folds into one
        // literal (0.1414, Android's TEST_FRICTION_SIDE_LIMIT_DOTPROD). MULT's value is Android's. libGTASA's DWARF
        // declares the three as function-local statics (their DIEs come before the parameters) in the order MULT 4139,
        // DOTPROD 4140, SPEED 4141, none with a location. Which of DOTPROD and SPEED holds 0.707 and which 0.2 rests on
        // meaning only (0.707 is cos 45 degrees, a dot-product bound; libGTASA's folded bound is 0.707f * 0.2f, so SPEED
        // is a real factor): PC's .data doesn't keep declaration order (in Main.cpp's statics, the first declared sits
        // higher), so 8cd7c4/8cd7c8/8cd7cc don't tell them apart
        static float TEST_FRICTION_SIDE_LIMIT_MULT = 0.05f;
        static float TEST_FRICTION_SIDE_LIMIT_DOTPROD = 0.707f;
        static float TEST_FRICTION_SIDE_LIMIT_SPEED = 0.2f;
        if (CMaths::Abs(fSpeedAlongNormalA) < TEST_FRICTION_SIDE_LIMIT_DOTPROD * TEST_FRICTION_SIDE_LIMIT_SPEED)
            fAdhesiveLimit *= TEST_FRICTION_SIDE_LIMIT_MULT;

        CVector vecSpeedAlongSurfaceA = vecSpeedA - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = vecSpeedB - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
        float Ma = 1.0f / (1.0f / m_fMass +
                           CrossProduct(vecOffsetA - vecCOMa, vecNormalAlongSurface).MagnitudeSqr() / m_fTurnMass);

        CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);
        float Mb =
            1.0f / (1.0f / pPhysical->m_fMass +
                    CrossProduct(vecOffsetB - vecCOMb, vecNormalAlongSurface).MagnitudeSqr() / pPhysical->m_fTurnMass);

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            if (fImpulseMagnitudeB > fAdhesiveLimit)
                fImpulseMagnitudeB = fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyFrictionForce(vecForceA, vecOffsetA);
            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                pPhysical->ApplyFrictionForce(vecForceB, vecOffsetB);
            return true;
        }
        return false;
    }

    return false;
}

// after ApplyFriction's statics, where the original's .sdata has them
float PHYSICAL_CAR_FRICTION_MULT = 150.0f;
float PHYSICAL_CARCAR_FRICTION_MULT = 1.0f;
float PHYSICAL_CAR_FRICTION_SPEED_LIMSQR = 0.02f;
float PHYSICAL_CAR_FRICTION_TURN_LIMSQR = 0.01f;

// Android's, with ProcessShiftSectorList's pList (no default, a dead `pList++`) and PC's differences: piece A tested
// twice in the last soft-collision test, nNoOfSoftCollisions zeroed before the `nNoOfCollisions > 0` test, the boat
// test's SetDamagedPieceRecord written in both arms, `nDone > 0` and `this == FindPlayerPed(-1)`. The two bounding
// boxes are read through CModelInfo::GetBoundingBox(index): with Android's GetModelInfo(index)->GetBoundingBox(), the
// reciprocal of nDone and the fAdhesiveLimit products are scheduled differently (two bytes long)
bool CPhysical::ProcessCollisionSectorList(Int32 x, Int32 y)
{
    static CColPoint aColPoints[MAX_COLLISION_POINTS];
    int32 count = 4;
    float fImpulseMagnitudeA = -1.0f, fImpulseMagnitudeB = -1.0f;
    Int32 i = 0, nNoOfCollisions, nNoOfSoftCollisions;  // i first, by the PS2's registers (259ebc)
    CPtrList *pList;
    bool bSkipTest = false;
    bool bSwitchOffCol = false;
    bool bForceBuildingCol = false;
    bool bIsTouching = true;
    bool bReturnTrueAtEnd = false;
    bool bForceSoftCollision = false;

    CVuVector centre;  // VU0's on the PS2 (GetIsTouching's subtraction)

    float radius = GetBoundRadius();

    GetBoundCentre(centre);

    CSector &sector = CWorld::GetSector(x, y);
    CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

    while (count--)
    {
        switch (count)
        {
        case 3:
            pList = &sector.GetOverlapBuildingPtrList();
            break;
        case 2:
            pList = &rsector.GetOverlapVehiclePtrList();
            break;
        case 1:
            pList = &rsector.GetOverlapObjectPtrList();
            break;
        case 0:
            pList = &rsector.GetOverlapPedPtrList();
            break;
        }

        CPtrNode *pNode = pList->GetHeadPtr();
        while (pNode)
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();
            bIsTouching = true;

            if (pEntity->GetUsesCollision() && pEntity != this &&
                pEntity->GetScanCode() != CWorld::GetCurrentScanCode() &&
                (bIsTouching = pEntity->GetIsTouching(centre, radius)))
            {
                bSkipTest = false;
                bSwitchOffCol = false;
                bForceBuildingCol = false;
                bForceSoftCollision = false;
                m_nPhysicalFlags.bSkipLineCol = false;

                if (pEntity->GetIsTypeBuilding())
                {
                    bSwitchOffCol = false;
                    if (m_nPhysicalFlags.bHangingPhysics && GetIsStuck())
                        bForceSoftCollision = true;

                    if (m_nPhysicalFlags.bInfiniteMass &&
                        (!GetIsTypeVehicle() || ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
                        bSkipTest = true;
                    else if (m_pAttachToEntity && m_pAttachToEntity->GetIsPhysical() &&
                             ((CPhysical *)m_pAttachToEntity)->m_nPhysicalFlags.bInfiniteMass)
                        bSkipTest = true;
                    else if (m_pNOCollisionVehicle == pEntity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bPoolBallPhysics && !m_nPhysicalFlags.bDoGravity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bFlyer && GetStatus() != STATUS_PLAYER &&
                             GetStatus() != STATUS_PLAYER_REMOTE && pEntity->DoesNotCollideWithFlyers())
                        bSkipTest = true;
                }
                else
                    SpecialEntityPreCollisionStuff((CPhysical *)pEntity, false, bSkipTest, bSwitchOffCol,
                                                   bForceBuildingCol, bForceSoftCollision);

                if (!GetUsesCollision() || bSwitchOffCol || bSkipTest)
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (!bSkipTest)
                    {
                        nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);
                        if (m_nPhysicalFlags.bForceHitReturnFalse && !bSwitchOffCol && nNoOfCollisions > 0)
                            return true;
                        else if (nNoOfCollisions == 0 && m_pNOCollisionVehicle == pEntity &&
                                 this == FindPlayerPed())
                            m_pNOCollisionVehicle = NULL;
                    }
                }
                else if (pEntity->GetIsTypeBuilding() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed ||
                         bForceBuildingCol)
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                    nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                    nNoOfSoftCollisions = 0;  // counted here too on the PS2, and not read (259e94)

                    if (nNoOfCollisions > 0)
                    {
                        uint8 nDone = 0;
                        float fMaxImpulse = 0.0f;
                        CVector vecMoveSpeedIncrement(0.0f, 0.0f, 0.0f);
                        CVector vecTurnSpeedIncrement(0.0f, 0.0f, 0.0f);

                        if (GetHasContacted())
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    if (ApplySoftCollision(pEntity, aColPoints[i], fImpulseMagnitudeA))
                                    {
                                        if (aColPoints[i].GetSurfaceTypeA() != SURFACE_TYPE_WHEELBASE ||
                                            aColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_WHEELBASE)
                                        {
                                            // nothing: the PS2 tests the surfaces and does no friction here (259f34)
                                        }
                                    }
                                }
                                else if (ApplyCollisionAlt(pEntity, aColPoints[i], fImpulseMagnitudeA,
                                                           vecMoveSpeedIncrement, vecTurnSpeedIncrement))
                                {
                                    nDone++;
                                    if (fImpulseMagnitudeA > fMaxImpulse)
                                        fMaxImpulse = fImpulseMagnitudeA;

                                    if (GetIsTypeVehicle())
                                    {
                                        if (((CVehicle *)this)->GetBaseVehicleType() != VEHICLE_TYPE_BOAT ||
                                            aColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_WOOD_SOLID)
                                            SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    }
                                    else
                                        SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                }
                            }
                        }
                        else
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    if (ApplySoftCollision(pEntity, aColPoints[i], fImpulseMagnitudeA))
                                    {
                                        if (aColPoints[i].GetSurfaceTypeA() != SURFACE_TYPE_WHEELBASE ||
                                            aColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_WHEELBASE)
                                        {
                                            float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]);

                                            if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                                SetHasContacted(true);
                                        }
                                    }
                                }
                                else if (ApplyCollisionAlt(pEntity, aColPoints[i], fImpulseMagnitudeA,
                                                           vecMoveSpeedIncrement, vecTurnSpeedIncrement))
                                {
                                    nDone++;
                                    if (fImpulseMagnitudeA > fMaxImpulse)
                                        fMaxImpulse = fImpulseMagnitudeA;

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle())
                                    {
                                        // the record first on the PS2 (25a270)
                                        if (((CVehicle *)this)->GetBaseVehicleType() != VEHICLE_TYPE_BOAT ||
                                            aColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_WOOD_SOLID)
                                            SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                        else
                                            fAdhesiveLimit = 0.0f;

                                        if (GetModelIndex() == MODEL_RCBANDIT)
                                            fAdhesiveLimit *= 0.2f;
                                        else if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                                        {
                                            if (aColPoints[i].GetNormal().z > 0.6f)
                                            {
                                                if (g_surfaceInfos.GetAdhesionGroup(aColPoints[i].GetSurfaceTypeB()) ==
                                                        ADHESION_GROUP_LOOSE ||
                                                    g_surfaceInfos.GetAdhesionGroup(aColPoints[i].GetSurfaceTypeB()) ==
                                                        ADHESION_GROUP_SAND)
                                                    fAdhesiveLimit *= 3.0f;
                                            }
                                            else
                                                fAdhesiveLimit = 0.0f;
                                        }
                                        else if (((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                                            ;
                                        else if (GetStatus() == STATUS_WRECKED)
                                            fAdhesiveLimit *= 3.0f;
                                        else if (GetMatrix().GetUp().z > 0.3f &&
                                                 m_vecMoveSpeed.MagnitudeSqr() < PHYSICAL_CAR_FRICTION_SPEED_LIMSQR &&
                                                 m_vecTurnSpeed.MagnitudeSqr() < PHYSICAL_CAR_FRICTION_TURN_LIMSQR)
                                            fAdhesiveLimit = 0.0f;
                                        else if (GetStatus() == STATUS_ABANDONED ||
                                                 DotProduct(aColPoints[i].GetNormal(), GetMatrix().GetUp()) < 0.707f)
                                            fAdhesiveLimit *= PHYSICAL_CAR_FRICTION_MULT * fImpulseMagnitudeA / m_fMass;

                                        if (GetIsTypeVehicle() &&
                                            ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                                            fAdhesiveLimit *= 2.0f;

                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else
                                    {
                                        fAdhesiveLimit *= PHYSICAL_CAR_FRICTION_MULT * fImpulseMagnitudeA;

                                        SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);

                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                }
                            }
                        }

                        if (nDone > 0)
                        {
                            m_vecMoveSpeed += vecMoveSpeedIncrement / (float)nDone;
                            m_vecTurnSpeed += vecTurnSpeedIncrement / (float)nDone;

                            if (!CWorld::bNoMoreCollisionTorque && TreatAsPlayerForCollisions() &&
                                m_info.nType == ENTITY_TYPE_VEHICLE && ABS(m_vecMoveSpeed.x) > 0.2f &&
                                ABS(m_vecMoveSpeed.y) > 0.2f && !m_nPhysicalFlags.bIsInWater)
                            {
                                m_vecMoveFriction.x += -0.3f * vecMoveSpeedIncrement.x / nNoOfCollisions;
                                m_vecMoveFriction.y += -0.3f * vecMoveSpeedIncrement.y / nNoOfCollisions;
                                m_vecTurnFriction += -0.3f * vecTurnSpeedIncrement / nNoOfCollisions;
                            }

                            if (pEntity->GetIsTypeObject() && ((CObject *)pEntity)->m_nCollisionDamageEffect &&
                                fMaxImpulse > 20.0f)
                                ((CObject *)pEntity)
                                    ->ObjectDamage(fMaxImpulse, &aColPoints[0].GetPosition(),
                                                   &aColPoints[0].GetNormal(), this, WEAPONTYPE_UNIDENTIFIED);

                            if (CWorld::bSecondShift)
                                bReturnTrueAtEnd = true;
                            else
                                return true;
                        }
                    }
                }
                else
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                    nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                    CPhysical *pPhysical = (CPhysical *)pEntity;

                    nNoOfSoftCollisions = 0;

                    if (nNoOfCollisions > 0)
                    {
                        bool bDone = false;
                        float fMaxImpulseA = 0.0f;
                        float fMaxImpulseB = 0.0f;

                        if (GetHasContacted() && pEntity->GetHasContacted())
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL) ||
                                    (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);
                                }
                            }
                        }
                        else if (GetHasContacted())
                        {
                            CVector vecOldMoveFriction = m_vecMoveFriction;
                            CVector vecOldTurnFriction = m_vecTurnFriction;

                            SetHasContacted(false);
                            m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                            m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL) ||
                                    (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle() && pEntity->GetIsTypeVehicle() &&
                                        (m_vecMoveSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_SPEED_LIMSQR ||
                                         m_vecTurnSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_TURN_LIMSQR))
                                        fAdhesiveLimit *= PHYSICAL_CARCAR_FRICTION_MULT * fImpulseMagnitudeA;

                                    if (pEntity->GetIsStatic())
                                    {
                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                    {
                                        SetHasContacted(true);
                                        pEntity->SetHasContacted(true);
                                    }
                                }
                            }

                            if (!GetHasContacted())
                            {
                                SetHasContacted(true);
                                m_vecMoveFriction = vecOldMoveFriction;
                                m_vecTurnFriction = vecOldTurnFriction;
                            }
                        }
                        else if (pEntity->GetHasContacted())
                        {
                            CVector vecOldMoveFriction = pPhysical->m_vecMoveFriction;
                            CVector vecOldTurnFriction = pPhysical->m_vecTurnFriction;

                            pEntity->SetHasContacted(false);
                            pPhysical->m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                            pPhysical->m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL) ||
                                    (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle() && pEntity->GetIsTypeVehicle() &&
                                        (m_vecMoveSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_SPEED_LIMSQR ||
                                         m_vecTurnSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_TURN_LIMSQR))
                                        fAdhesiveLimit *= PHYSICAL_CARCAR_FRICTION_MULT * fImpulseMagnitudeA;

                                    if (pEntity->GetIsStatic())
                                    {
                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                    {
                                        SetHasContacted(true);
                                        pEntity->SetHasContacted(true);
                                    }
                                }
                            }

                            if (!pEntity->GetHasContacted())
                            {
                                pEntity->SetHasContacted(true);
                                pPhysical->m_vecMoveFriction = vecOldMoveFriction;
                                pPhysical->m_vecTurnFriction = vecOldTurnFriction;
                            }
                        }
                        else
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                // PC tests piece A twice, where Android tests it once
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL) ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle() && pEntity->GetIsTypeVehicle() &&
                                        (m_vecMoveSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_SPEED_LIMSQR ||
                                         m_vecTurnSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_TURN_LIMSQR))
                                        fAdhesiveLimit *= PHYSICAL_CARCAR_FRICTION_MULT * fImpulseMagnitudeA;

                                    if (pEntity->GetIsStatic())
                                    {
                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                    {
                                        SetHasContacted(true);
                                        pEntity->SetHasContacted(true);
                                    }
                                }
                            }
                        }

                        if (pEntity->GetIsTypePed() && GetIsTypeVehicle() &&
                            (!((CPed *)pEntity)->IsPlayer() ||
                             (pEntity->m_nFlags.bHasHitWall && m_vecMoveSpeed.MagnitudeSqr() > 0.05f * 0.05f)))

                            ((CPed *)pEntity)->KillPedWithCar((CVehicle *)this, fMaxImpulseB, false);
                        else if (GetIsTypePed() && pEntity->GetIsTypeVehicle() &&
                                 ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
                                 (DotProduct(pPhysical->m_vecMoveSpeed, m_vecDamageNormal) > 0.2f ||
                                  (((CPed *)this)->m_nPedFlags.bFallenDown &&
                                   pPhysical->m_vecMoveSpeed.MagnitudeSqr() > 0.0005f)))
                            ((CPed *)this)->KillPedWithCar((CVehicle *)pEntity, 2.0f * fMaxImpulseA, false);
                        else if (pEntity->GetIsTypeObject() && pEntity->GetUsesCollision() && GetIsTypeVehicle())
                        {
                            if (((CObject *)pPhysical)->m_nCollisionDamageEffect && fMaxImpulseB > 20.0f)
                                ((CObject *)pPhysical)
                                    ->ObjectDamage(fMaxImpulseB, &aColPoints[0].GetPosition(),
                                                   &aColPoints[0].GetNormal(), this, WEAPONTYPE_RUNOVERBYCAR);
                            else if (((CObject *)pPhysical)->m_nCollisionDamageEffect >= D_EFFECT_SMASH_COMPLETELY)
                            {
                                // a car on top of the object smashes it. Here and below, vecCentre is the bounding
                                // box's size (max - min), not its centre (an original slip, unconfirmed)
                                CMatrix matInv;
                                CVector vecCentre =
                                    CModelInfo::GetModelInfo(pEntity->m_nModelIndex)
                                        ->GetBoundingBox()
                                        .GetBoundBoxMax() -
                                    CModelInfo::GetModelInfo(pEntity->m_nModelIndex)->GetBoundingBox().GetBoundBoxMin();
                                vecCentre = pPhysical->GetMatrix() * vecCentre;
                                if (GetPosition().z > vecCentre.z)
                                    ((CObject *)pEntity)
                                        ->ObjectDamage(50.0f, &aColPoints[0].GetPosition(), &aColPoints[0].GetNormal(),
                                                       this, WEAPONTYPE_RUNOVERBYCAR);
                                else
                                {
                                    matInv = Invert(GetMatrix(), matInv);
                                    if ((matInv * vecCentre).z < 0.0f)
                                        ((CObject *)pEntity)
                                            ->ObjectDamage(50.0f, &aColPoints[0].GetPosition(),
                                                           &aColPoints[0].GetNormal(), this, WEAPONTYPE_RUNOVERBYCAR);
                                }
                            }
                        }
                        else if (GetIsTypeObject() && GetUsesCollision() && pEntity->GetIsTypeVehicle())
                        {
                            if (((CObject *)this)->m_nCollisionDamageEffect && fMaxImpulseB > 20.0f)
                                ((CObject *)this)
                                    ->ObjectDamage(fMaxImpulseB, &aColPoints[0].GetPosition(),
                                                   &aColPoints[0].GetNormal(), pEntity, WEAPONTYPE_RUNOVERBYCAR);
                            // original bug: pPhysical is the vehicle here (this is the object), read as a CObject
                            else if (((CObject *)pPhysical)->m_nCollisionDamageEffect >= D_EFFECT_SMASH_COMPLETELY)
                            {
                                CMatrix matInv;
                                CVector vecCentre =
                                    CModelInfo::GetModelInfo(m_nModelIndex)->GetBoundingBox().GetBoundBoxMax() -
                                    CModelInfo::GetModelInfo(m_nModelIndex)->GetBoundingBox().GetBoundBoxMin();
                                vecCentre = GetMatrix() * vecCentre;
                                if (vecCentre.z < pEntity->GetPosition().z)
                                    ((CObject *)this)
                                        ->ObjectDamage(50.0f, &aColPoints[0].GetPosition(), &aColPoints[0].GetNormal(),
                                                       pEntity, WEAPONTYPE_RUNOVERBYCAR);
                                else
                                {
                                    matInv = Invert(pPhysical->GetMatrix(), matInv);
                                    if ((matInv * vecCentre).z < 0.0f)
                                        ((CObject *)this)
                                            ->ObjectDamage(50.0f, &aColPoints[0].GetPosition(),
                                                           &aColPoints[0].GetNormal(), pEntity,
                                                           WEAPONTYPE_RUNOVERBYCAR);
                                }
                            }
                        }

                        if (pEntity->GetStatus() == STATUS_SIMPLE)
                        {
                            pEntity->SetStatus(STATUS_PHYSICS);
                            if (pEntity->GetIsTypeVehicle())
                                CCarCtrl::SwitchVehicleToRealPhysics((CVehicle *)pEntity);
                        }

                        if (CWorld::bSecondShift)
                            bReturnTrueAtEnd = true;
                        else if (nNoOfCollisions > nNoOfSoftCollisions)
                            return true;
                    }
                }
            }
            else if (!bIsTouching)
            {
                if (m_pNOCollisionVehicle == pEntity && m_pAttachToEntity != pEntity)
                    m_pNOCollisionVehicle = NULL;
                if (pEntity->GetIsPhysical() && ((CPhysical *)pEntity)->m_pNOCollisionVehicle == this &&
                    ((CPhysical *)pEntity)->m_pAttachToEntity != this)
                    ((CPhysical *)pEntity)->m_pNOCollisionVehicle = NULL;
            }
        }

        pList++;  // dead: the switch above sets pList again for the next list
    }

    return bReturnTrueAtEnd;
}

bool CPhysical::ProcessShiftSectorList(Int32 x, Int32 y)
{
    CColPoint aColPoints[MAX_COLLISION_POINTS];
    int32 count = 4;
    CVector vecShiftIncrement(0.0f, 0.0f, 0.0f);  // zeroed on the PS2 (25c000)
    CPtrList *pList;  // not set to NULL here, unlike Android: the original stores nothing to it before the switch
    bool bApplyShift = false;
    bool bSkipTest = false;
    bool bSwitchOffCol = false;
    bool bTreatAsBuilding = false;

    bool bForceSoftCollision = false;
    bool bForceBuildingCol = false;

    CVector vecAveNormal(0.0f, 0.0f, 0.0f);
    uint32 nNumNormals = 0;
    float fDeepestCol = 0.0f;

    CEntity *pBoatToRedoProcessEntityCol = NULL;

    CVuVector centre;  // VU0's on the PS2 (GetIsTouching's subtraction)

    float radius = GetBoundRadius();

    GetBoundCentre(centre);

    CSector &sector = CWorld::GetSector(x, y);
    CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

    while (count--)
    {
        switch (count)
        {
        case 0:
            pList = &sector.GetOverlapBuildingPtrList();
            break;
        case 1:
            pList = &rsector.GetOverlapVehiclePtrList();
            break;
        case 2:
            pList = &rsector.GetOverlapPedPtrList();
            break;
        case 3:
            pList = &rsector.GetOverlapObjectPtrList();
            break;
        }

        CPtrNode *pNode = pList->GetHeadPtr();
        while (pNode)
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            bSwitchOffCol = false;
            bSkipTest = false;

            if (pEntity->GetIsTypeBuilding() ||
                (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass))
                bTreatAsBuilding = true;  // two assignments on the PS2 (25c228)
            else if (GetIsTypePed() && pEntity->GetIsTypeObject() && pEntity->GetIsStatic() &&
                     !((CObject *)pEntity)->m_nObjectFlags.bHasExploded)
                bTreatAsBuilding = true;
            else
                bTreatAsBuilding = false;

            if (pEntity != this && pEntity->GetScanCode() != CWorld::GetCurrentScanCode() &&
                pEntity->GetUsesCollision() && (!GetHasHitWall() || bTreatAsBuilding) &&
                pEntity->GetIsTouching(centre, radius))
            {
                if (pEntity->GetIsTypeBuilding())
                {
                    bSwitchOffCol = false;

                    if (m_nPhysicalFlags.bInfiniteMass &&
                        (!GetIsTypeVehicle() || ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
                        bSkipTest = true;
                    else if (m_pAttachToEntity && m_pAttachToEntity->GetIsPhysical() &&
                             ((CPhysical *)m_pAttachToEntity)->m_nPhysicalFlags.bInfiniteMass)
                        bSkipTest = true;
                    else if (m_pNOCollisionVehicle == pEntity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bPoolBallPhysics && !m_nPhysicalFlags.bDoGravity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bFlyer && GetStatus() != STATUS_PLAYER &&
                             GetStatus() != STATUS_PLAYER_REMOTE && pEntity->DoesNotCollideWithFlyers())
                        bSkipTest = true;
                }
                else
                    SpecialEntityPreCollisionStuff((CPhysical *)pEntity, true, bSkipTest, bSwitchOffCol,
                                                   bForceBuildingCol, bForceSoftCollision);

                if (GetIsTypePed())
                    m_nPhysicalFlags.bSkipLineCol = true;

                if (!bSwitchOffCol && !bSkipTest)
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    int32 nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                    if (nNoOfCollisions > 0)
                    {
                        for (int32 i = 0; i < nNoOfCollisions; i++)
                        {
                            if (aColPoints[i].GetDepth() > 0.0f &&
                                !(aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                  aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                            {
                                nNumNormals++;

                                if (GetIsTypeVehicle() && pEntity->GetIsTypePed() && aColPoints[i].GetNormal().z < 0.0f)
                                    vecAveNormal += aColPoints[i].GetNormal() * CVector(1.0f, 1.0f, 0.0f);
                                else if (GetIsTypePed() && pEntity->GetIsTypeObject() &&
                                         ((CPhysical *)pEntity)->m_nPhysicalFlags.bDoorPhysics &&
                                         CMaths::Abs(aColPoints[i].GetNormal().z) > 0.1f)
                                    continue;
                                else
                                    vecAveNormal += aColPoints[i].GetNormal();

                                if (aColPoints[i].GetDepth() > fDeepestCol)
                                    fDeepestCol = aColPoints[i].GetDepth();
                            }
                        }
                    }
                }
            }
        }

        pList++;  // dead: the switch above sets pList again for the next list
    }

    if (nNumNormals > 0)
    {
        float fMagnitudeOfAverage = vecAveNormal.Magnitude();
        if (fMagnitudeOfAverage > 1.0f)
            vecAveNormal /= fMagnitudeOfAverage;

        static float SHIFT_DEPTH_MULT = 1.5f;
        static float SHIFT_DOWN_DEPTH_MULT = 0.75f;

        if (vecAveNormal.z < -0.5f)
            vecShiftIncrement = vecAveNormal * fDeepestCol * SHIFT_DOWN_DEPTH_MULT;
        else if (GetIsTypePed())
            vecShiftIncrement = vecAveNormal * CMaths::Min(0.3f, CMaths::Max(0.005f, fDeepestCol * SHIFT_DEPTH_MULT));
        else
            vecShiftIncrement = vecAveNormal * fDeepestCol * SHIFT_DEPTH_MULT;

        CVector vec = GetPosition() + vecShiftIncrement;
        SetPosition(vec);

        // PC tests a tweak of its own (PHYSICAL_SHIFT_SPEED_DAMP, 1.5f, no name in Android) and multiplies by a literal, where
        // Android multiplies by TEST_ADD_SPEED_IN_DIRN_SHIFT (0.008f). The first of the function's statics in PC's .data
        // (8cd7d0), and after SHIFT_DEPTH_MULT's in the PS2 original's .sdata
        static float PHYSICAL_SHIFT_SPEED_DAMP = 1.5f;
        if (GetIsTypeVehicle() && PHYSICAL_SHIFT_SPEED_DAMP > 0.0f)
        {
            if (vecAveNormal.z < 0.0f)
                vecAveNormal.z = 0.0f;
            m_vecMoveSpeed += 0.008f * vecAveNormal * CTimer::GetTimeStep();
        }

        // never set here, but the PS2 keeps the test (25cb00)
        if (pBoatToRedoProcessEntityCol)
            ProcessEntityCollision(pBoatToRedoProcessEntityCol, aColPoints);

        return true;
    }

    return false;
}

bool CPhysical::ProcessCollisionSectorList_SimpleCar(CRepeatSector *pSectorList)
{
    static CColPoint aColPoints[MAX_COLLISION_POINTS];
    CPtrList *pList;
    int32 count = 2;
    float fImpulseMagnitudeA = -1.0f, fImpulseMagnitudeB = -1.0f;
    Int32 nNoOfCollisions, i = 0;
    uint8 nAllHalfSpeedCollisions;
    bool bSwitchOffCol = false;

    if (!GetUsesCollision())
        return false;

    CVuVector centre;  // VU0's on the PS2 (GetIsTouching's subtraction)

    float radius = GetBoundRadius();

    GetBoundCentre(centre);

    while (count--)
    {
        switch (count)
        {
        case 0:
            pList = &pSectorList->GetOverlapVehiclePtrList();
            break;
        case 1:
            pList = &pSectorList->GetOverlapObjectPtrList();
            break;
        }

        CPtrNode *pNode = pList->GetHeadPtr();
        for (; pNode;)
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            // a lamp post that's already been knocked over (leaning more than ~49 degrees) is skipped
            bool bKnockedOverLampPost = false;
            if (pEntity->GetIsTypeObject() && ((CObject *)pEntity)->m_nObjectFlags.bLampPostCollision &&
                pEntity->GetMatrix().GetUp().z < 0.66f)
                bKnockedOverLampPost = true;

            if (pEntity != this && !bKnockedOverLampPost && pEntity->GetScanCode() != CWorld::GetCurrentScanCode() &&
                pEntity->GetUsesCollision() && pEntity->GetIsTouching(centre, radius))
            {
                pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                CPhysical *pPhysical = (CPhysical *)pEntity;

                if (nNoOfCollisions > 0)
                {
                    bool bDone = false;

                    if (GetHasContacted() && pEntity->GetHasContacted())
                    {
                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);
                            }
                        }
                    }
                    else if (GetHasContacted())
                    {
                        CVector vecOldMoveFriction = m_vecMoveFriction;
                        CVector vecOldTurnFriction = m_vecTurnFriction;

                        SetHasContacted(false);
                        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                {
                                    SetHasContacted(true);
                                    pEntity->SetHasContacted(true);
                                }
                            }
                        }

                        if (!GetHasContacted())
                        {
                            SetHasContacted(true);
                            m_vecMoveFriction = vecOldMoveFriction;
                            m_vecTurnFriction = vecOldTurnFriction;
                        }
                    }
                    else if (pEntity->GetHasContacted())
                    {
                        CVector vecOldMoveFriction = pPhysical->m_vecMoveFriction;
                        CVector vecOldTurnFriction = pPhysical->m_vecTurnFriction;

                        pEntity->SetHasContacted(false);
                        pPhysical->m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                        pPhysical->m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                {
                                    SetHasContacted(true);
                                    pEntity->SetHasContacted(true);
                                }
                            }
                        }

                        if (!pEntity->GetHasContacted())
                        {
                            pEntity->SetHasContacted(true);
                            pPhysical->m_vecMoveFriction = vecOldMoveFriction;
                            pPhysical->m_vecTurnFriction = vecOldTurnFriction;
                        }
                    }
                    else
                    {
                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                {
                                    SetHasContacted(true);
                                    pEntity->SetHasContacted(true);
                                }
                            }
                        }
                    }

                    if (pEntity->GetStatus() == STATUS_SIMPLE)
                    {
                        pEntity->SetStatus(STATUS_PHYSICS);
                        if (pEntity->GetIsTypeVehicle())
                            CCarCtrl::SwitchVehicleToRealPhysics((CVehicle *)pEntity);
                    }

                    return true;
                }
            }
        }
    }

    return false;
}

int32 CPhysical::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    int32 nNoOfCollisions =
        CCollision::ProcessColModels(GetMatrix(), CModelInfo::GetColModel(m_nModelIndex), pEntity->GetMatrix(),
                                     pEntity->GetColModel(), aColPoints, NULL, NULL, false);
    if (nNoOfCollisions > 0)
    {
        AddCollisionRecord(pEntity);
        if (!pEntity->GetIsTypeBuilding())
            ((CPhysical *)pEntity)->AddCollisionRecord(this);
        if (pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic())
            SetHasHitWall(true);
    }

    return nNoOfCollisions;
}

// `(timeStep * m_fMass)` gives the original's order for the impulse's product
bool CPhysical::ApplySpringDampeningOld(float fDampeningScalar, float fSpringForce, CVector &vecDirection,
                                        CVector &vecOffset, CVector &vecSpeed)
{
    float fSpeedAlongDirection = DotProduct(vecSpeed, vecDirection);
    float trueSpeed = DotProduct(GetSpeed(vecOffset), vecDirection);
    fSpeedAlongDirection = (fSpeedAlongDirection + trueSpeed) * 0.5f;

    float timeStep = MIN(CTimer::GetTimeStep(), PHYSICAL_SPRING_MAX_TIMESTEP);
    float fImpulseMagnitude = (timeStep * m_fMass) * fSpeedAlongDirection * fDampeningScalar * -0.53f;

    if (m_nPhysicalFlags.bExtraHeavy)
        fImpulseMagnitude *= 2.0f;

    float fMagnitudeLimit = m_fTurnMass / ((vecOffset.MagnitudeSqr() + 1.0f) * m_fMass * 2.0f);
    if (fMagnitudeLimit > 1.0f)
        fMagnitudeLimit = 1.0f;

    float fCheckMagnitude = ABS(fImpulseMagnitude / (trueSpeed * m_fMass));
    if (fCheckMagnitude > fMagnitudeLimit)
        fImpulseMagnitude *= fMagnitudeLimit / fCheckMagnitude;

    CVector vecForce = vecDirection * fImpulseMagnitude;
    ApplyForce(vecForce, vecOffset, true);
    return true;
}

void CPhysical::RemoveRefsToEntity(CEntity *pEntity)
{
    Int16 C = 0, RemoveLoop;

    while (C < m_nNoOfCollisionRecords)
    {
        if (m_aCollisionRecordPtrs[C] == pEntity)
        {
            for (RemoveLoop = C; RemoveLoop < m_nNoOfCollisionRecords - 1; RemoveLoop++)
                m_aCollisionRecordPtrs[RemoveLoop] = m_aCollisionRecordPtrs[RemoveLoop + 1];
            m_nNoOfCollisionRecords--;
        }
        else
            C++;
    }
}

void CPhysical::PlacePhysicalRelativeToOtherPhysical(CPhysical *pBasePhysical, CPhysical *pToBePlacedPhysical,
                                                     CVector Offset)
{
    CVector NewCoors;
    NewCoors = pBasePhysical->GetMatrix() * Offset;
    NewCoors += pBasePhysical->GetMoveSpeed() * (CTimer::GetTimeStep() * 0.9f);

    CWorld::Remove(pToBePlacedPhysical);
    pToBePlacedPhysical->GetMatrix() = pBasePhysical->GetMatrix();
    pToBePlacedPhysical->SetPosition(NewCoors);
    pToBePlacedPhysical->SetMoveSpeed(pBasePhysical->GetMoveSpeed());
    pToBePlacedPhysical->UpdateRwMatrix();
    pToBePlacedPhysical->UpdateRwFrame();
    CWorld::Add(pToBePlacedPhysical);
}

CEntity *CPhysical::AttachEntityToEntity(CEntity *pEnt, CVector vecPos, CVector vecTilt)
{
    if (!pEnt)
        return NULL;

    m_pAttachToEntity = pEnt;
    REGREF(m_pAttachToEntity, &m_pAttachToEntity);
    m_vecAttachPosnOffset = vecPos;
    if (m_nPhysicalFlags.bHangingPhysics)
        m_vecAttachTiltOffset = GetPosition();
    else
        m_vecAttachTiltOffset = vecTilt;
    RtQuatInit(&m_AttachQuat, 0.0f, 0.0f, 0.0f, 0.0f);
    m_pNOCollisionVehicle = m_pAttachToEntity;

    if (m_nPhysicalFlags.bInfiniteMass)
        m_nPhysicalFlags.bInfiniteMassFixed = false;
    else if (pEnt->GetIsPhysical() && ((CPhysical *)pEnt)->m_nPhysicalFlags.bInfiniteMass && GetIsTypeObject() &&
             !m_nPhysicalFlags.bHangingPhysics)
    {
        m_nPhysicalFlags.bInfiniteMass = true;
        m_fMass = 99999.9f;
        m_fTurnMass = 99999.9f;
    }

    PositionAttachedEntity();
    return pEnt;
}

CEntity *CPhysical::AttachEntityToEntity(CEntity *pEnt, CVector *pVecPos, RtQuat *pQuat)
{
    if (!pEnt)
        return NULL;

    m_pAttachToEntity = pEnt;
    REGREF(m_pAttachToEntity, &m_pAttachToEntity);

    CMatrix sourceMatrix(pEnt->GetMatrix());
    if (GetIsTypeObject() && pEnt->GetModelIndex() == MODEL_FORKLIFT && ((CAutomobile *)pEnt)->m_aCarNodes[CAR_MISC_A])
        sourceMatrix.UpdateMatrix(RwFrameGetLTM(((CAutomobile *)pEnt)->m_aCarNodes[CAR_MISC_A]));

    if (pVecPos)
        m_vecAttachPosnOffset = *pVecPos;
    else
    {
        CVector vecOffset = GetPosition() - sourceMatrix.GetTranslate();
        m_vecAttachPosnOffset.x = DotProduct(vecOffset, sourceMatrix.GetRight());
        m_vecAttachPosnOffset.y = DotProduct(vecOffset, sourceMatrix.GetForward());
        m_vecAttachPosnOffset.z = DotProduct(vecOffset, sourceMatrix.GetUp());
    }

    if (pQuat)
        m_AttachQuat = *pQuat;
    else
    {
        CMatrix matAB;
        RwMatrix rwMatrixAB;
        Invert(sourceMatrix, matAB);
        matAB *= GetMatrix();
        matAB.CopyToRwMatrix(&rwMatrixAB);
        RtQuatConvertFromMatrix(&m_AttachQuat, &rwMatrixAB);
    }

    if (m_nPhysicalFlags.bInfiniteMass)
        m_nPhysicalFlags.bInfiniteMassFixed = false;
    else if (pEnt->GetIsPhysical() && ((CPhysical *)pEnt)->m_nPhysicalFlags.bInfiniteMass && GetIsTypeObject() &&
             !m_nPhysicalFlags.bHangingPhysics)
    {
        m_nPhysicalFlags.bInfiniteMass = true;
        m_fMass = 99999.9f;
        m_fTurnMass = 99999.9f;
    }

    if (m_nPhysicalFlags.bHangingPhysics)
        m_vecAttachTiltOffset = GetPosition();

    m_pNOCollisionVehicle = m_pAttachToEntity;
    PositionAttachedEntity();
    return pEnt;
}

void CPhysical::DettachEntityFromEntity(float height, float direction, float strength, bool bMakeSpin)
{
    CEntity *pTempEnt = m_pAttachToEntity;
    CVector vecTemp;
    CMatrix matTemp, matNew;
    CVector vecTempFront, vecTempRight, vecTempUp;

    if (GetIsTypeVehicle() && pTempEnt && pTempEnt->GetIsTypeVehicle())
    {
        CColModel &thisCol = GetColModel();
        CCollisionData *pColData = thisCol.GetCollisionData();
        if (pColData)
        {
            uint32 nNumLines = pColData->m_nNoOfLines;
            pColData->m_nNoOfLines = 0;
            if (CCollision::ProcessColModels(GetMatrix(), thisCol, pTempEnt->GetMatrix(), pTempEnt->GetColModel(),
                                             CWorld::m_aTempColPts, NULL, NULL, false))
                m_pNOCollisionVehicle = pTempEnt;
            else if (m_pNOCollisionVehicle == pTempEnt)
                m_pNOCollisionVehicle = NULL;
            pColData->m_nNoOfLines = nNumLines;
        }
        else if (m_pNOCollisionVehicle == pTempEnt)
            m_pNOCollisionVehicle = NULL;
    }
    else
        m_pNOCollisionVehicle = pTempEnt;

    matTemp.ResetOrientation();
    matTemp.RotateZ(direction);
    matTemp.RotateX(height);
    matNew = pTempEnt->GetMatrix();
    matNew *= matTemp;
    vecTemp = matNew.GetForward();
    vecTemp *= strength;

    CWorld::Remove(this);
    SetIsStatic(false);
    SetNeverGoStatic(false);
    CWorld::Add(this);

    if (m_nPhysicalFlags.bInfiniteMass)
    {
        if (GetIsTypeObject() && ((CObject *)this)->m_pObjectInfo->m_fMass < OBJECT_INFINITE_MASS_MIN)
        {
            m_nPhysicalFlags.bInfiniteMass = false;
            m_fMass = ((CObject *)this)->m_pObjectInfo->m_fMass;
            m_fTurnMass = ((CObject *)this)->m_pObjectInfo->m_fTurnMass;
        }
        else
        {
            m_nPhysicalFlags.bInfiniteMassFixed = true;
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecMoveSpeed = m_vecTurnSpeed;
            bMakeSpin = false;
        }
    }

    if (!m_nPhysicalFlags.bInfiniteMass && m_pAttachToEntity->GetIsPhysical())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecMoveSpeed;
        m_vecMoveSpeed += vecTemp;
    }
    if (bMakeSpin)
        ApplyTurnForce(vecTemp, vecTemp / 2.0f);

    m_pAttachToEntity = NULL;
    RtQuatInit(&m_AttachQuat, 0.0f, 0.0f, 0.0f, 0.0f);
    m_vecAttachPosnOffset = CVector(0.0f, 0.0f, 0.0f);
}

void CPhysical::DettachAutoAttachedEntity()
{
    SetIsStatic(false);
    SetNeverGoStatic(false);
    m_nNoOfStaticFrames = 0;

    if (m_nPhysicalFlags.bInfiniteMass)
    {
        m_nPhysicalFlags.bInfiniteMassFixed = true;
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveSpeed = m_vecTurnSpeed;
    }
    else if (m_pAttachToEntity->GetIsTypeVehicle())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecMoveSpeed;
        m_vecTurnSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecTurnSpeed;
    }

    m_pNOCollisionVehicle = NULL;
    m_pAttachToEntity = NULL;
    RtQuatInit(&m_AttachQuat, 0.0f, 0.0f, 0.0f, 0.0f);
    m_vecAttachPosnOffset = CVector(0.0f, 0.0f, 0.0f);

    if (GetIsTypeObject())
        SetElasticity(((CObject *)this)->m_pObjectInfo->m_fElasticity);
}

float CPhysical::ApplyScriptCollision(CVector vecColNormal, float fElasticity, float fAdhesiveLimit,
                                      CVector *pVecColPos)
{
    float fTempImpulseMag = 0.0f;
    float fStoreElasticity = m_fElasticity;

    CVector vecColPt;
    CColPoint tempColPt;
    tempColPt.SetNormal(vecColNormal);

    // each arm copies into vecColPt and sets the position from it: libGTASA's rows put the copy at 5516:12 (`=`, two
    // tabs in, a braced arm) and its one inlined SetPosition at 5523, the line after the else arm's -= (5522), where
    // clang sank both arms' stores; Android's single SetPosition after the brace would be 5524
    if (pVecColPos)
    {
        vecColPt = *pVecColPos;
        tempColPt.SetPosition(vecColPt);
    }
    else
    {
        vecColPt = GetPosition();
        vecColPt -= vecColNormal * GetColModel().GetBoundRadius();
        tempColPt.SetPosition(vecColPt);
    }

    m_fElasticity = fElasticity;
    if (ApplyCollision(this, tempColPt, fTempImpulseMag) && fAdhesiveLimit > 0.0f)
        ApplyFriction(fAdhesiveLimit, tempColPt);
    m_fElasticity = fStoreElasticity;

    return fTempImpulseMag;
}

void CPhysical::PositionAttachedEntity()
{
    if (m_pAttachToEntity == NULL)
        return;

    CMatrix newMatrix;
    CMatrix tempMatrix;
    CMatrix sourceMatrix(m_pAttachToEntity->GetMatrix());
    if (m_pAttachToEntity->GetIsTypeVehicle() &&
        ((CVehicle *)m_pAttachToEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)m_pAttachToEntity)->CalculateLeanMatrix();
        sourceMatrix = ((CBike *)m_pAttachToEntity)->m_LeanMatrix;
    }
    else if (GetIsTypeObject() && m_pAttachToEntity->GetModelIndex() == MODEL_FORKLIFT &&
             ((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_A])
    {
        sourceMatrix.UpdateMatrix(RwFrameGetLTM(((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_A]));
    }

    if (m_AttachQuat.imag.x != 0.0f || m_AttachQuat.imag.y != 0.0f || m_AttachQuat.imag.z != 0.0f)
    {
        RwMatrix rwNewMatrix;
        RtQuatConvertToMatrix(&m_AttachQuat, &rwNewMatrix);
        newMatrix.UpdateMatrix(&rwNewMatrix);
        newMatrix = sourceMatrix * newMatrix;

        CVector vecFinalPosition = sourceMatrix * m_vecAttachPosnOffset;
        newMatrix.SetTranslateOnly(vecFinalPosition);
    }
    else
    {
        if (m_nPhysicalFlags.bHangingPhysics)
            newMatrix = GetMatrix();
        else
        {
            tempMatrix.ResetOrientation();
            tempMatrix.Rotate(m_vecAttachTiltOffset);

            newMatrix = sourceMatrix;
            newMatrix *= tempMatrix;
        }

        CVector vecFinalPosition = Multiply3x3(sourceMatrix, m_vecAttachPosnOffset) + sourceMatrix.GetTranslate();
        newMatrix.tx = vecFinalPosition.x;
        newMatrix.ty = vecFinalPosition.y;
        newMatrix.tz = vecFinalPosition.z;
    }

    SetMatrix(newMatrix);

    if (GetIsTypeObject())
    {
        if (GetIsStatic())
            SetIsStatic(false);

        SetNeverGoStatic(true);
        m_nNoOfStaticFrames = 0;
    }

    if (m_pAttachToEntity->GetIsTypeVehicle() && (GetIsTypeObject() || GetIsTypeVehicle()))
    {
        // the `||` leads the second line at the if's column (libGTASA's two compares at 5810:3)
        if (m_pAttachToEntity->GetModelIndex() == MODEL_DUMPER
        || m_pAttachToEntity->GetModelIndex() == MODEL_FORKLIFT)
        {
            CAutomobile *pParentCar = (CAutomobile *)m_pAttachToEntity;
            bool bForceDetach = false;

            if (m_pAttachToEntity->GetModelIndex() == MODEL_DUMPER)
            {
                if (pParentCar->m_nSuspensionHydraulics != 0 &&
                    pParentCar->m_nSuspensionHydraulics != pParentCar->m_nOldSuspensionHydraulics)
                    bForceDetach = true;
                else if (GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() &&
                         GetDamageEntity()->GetIsTypeBuilding())
                    bForceDetach = true;
            }
            else if (m_pAttachToEntity->GetModelIndex() == MODEL_FORKLIFT)
            {
                // against the current value, as the dumper's test (the PS2's beq, 25e95c)
                if (pParentCar->m_nSuspensionHydraulics == 0 &&
                    pParentCar->m_nSuspensionHydraulics != pParentCar->m_nOldSuspensionHydraulics)
                    bForceDetach = true;
                else if (GetDamageImpulseMagnitude() > FORKLIFT_DETACH_OBJECT_IMPULSE * m_fMass && GetDamageEntity() &&
                         GetDamageEntity()->GetIsTypeBuilding())
                    bForceDetach = true;
            }

            if (bForceDetach ||
                (pParentCar->GetDamageImpulseMagnitude() > 0.0f && pParentCar->GetMatrix().GetUp().z < 0.1f) ||
                (pParentCar->GetDamageImpulseMagnitude() > 1.0f && pParentCar->GetMatrix().GetForward().z > 0.87f) ||
                (pParentCar->GetDamageImpulseMagnitude() > DUMPTRUCK_DETATCH_IMPULSE &&
                 DotProduct(pParentCar->m_vecDamageNormal, pParentCar->GetMatrix().GetUp()) < 0.7f &&
                 pParentCar->m_vecMoveSpeed.MagnitudeSqr() < DUMPTRUCK_DETATCH_MAXSPEED * DUMPTRUCK_DETATCH_MAXSPEED))
            {
                CEntity *pTempEnt = m_pAttachToEntity;
                DettachAutoAttachedEntity();
                if (!m_nPhysicalFlags.bInfiniteMass)
                {
                    float fRandomDirection = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                    ApplyMoveForce(0.01f * m_fMass *
                                   (fRandomDirection * pTempEnt->GetMatrix().GetForward() +
                                    fRandomDirection * pTempEnt->GetMatrix().GetRight()));
                    if (((CAutomobile *)pTempEnt)->m_nSuspensionHydraulics >
                        ((CAutomobile *)pTempEnt)->m_nOldSuspensionHydraulics)
                        ApplyMoveForce(0.02f * m_fMass * pTempEnt->GetMatrix().GetUp());
                }
                return;
            }
        }
        else if (GetIsTypeVehicle())
        {
            if (CMaths::Abs(m_pAttachToEntity->GetMatrix().GetRight().z) > 0.707f ||
                CMaths::Abs(m_pAttachToEntity->GetMatrix().GetForward().z) > 0.707f)
            {
                DettachEntityFromEntity(0.0f, 0.0f, 1.0f, false);
                return;
            }
        }
    }
    else if (GetModelIndex() == MODEL_SATCHEL && m_pAttachToEntity->GetIsTypeObject())
    {
        if (!m_pAttachToEntity->GetUsesCollision())
        {
            DettachAutoAttachedEntity();
            SetUsesCollision(true);
            return;
        }
    }

    if (m_nPhysicalFlags.bHangingPhysics)
    {
        CVector vecOrigVel = m_vecMoveSpeed;
        CVector vecDelta = GetPosition() - m_vecAttachTiltOffset;

        m_vecAttachTiltOffset = GetPosition();

        if (vecDelta.MagnitudeSqr() > 4.0f)
            vecDelta *= 2.0f / vecDelta.Magnitude();

        CVector vecNewVel = vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());
        vecDelta = vecNewVel - GetMoveSpeed();  // the accessor: its pointer (25f10c)
        SetMoveSpeed(vecNewVel);

        vecDelta *= -m_fMass;

        CVector vecPos = Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyForce(vecDelta, vecPos, true);

        if (m_pAttachToEntity->GetIsTypeVehicle() || m_pAttachToEntity->GetIsTypeObject())
        {
            if (m_pAttachToEntity->GetUsesCollision() &&
                !((CPhysical *)m_pAttachToEntity)->m_nPhysicalFlags.bInfiniteMass)
                ((CPhysical *)m_pAttachToEntity)
                    ->ApplyForce(-vecDelta, vecPos + GetPosition() - m_pAttachToEntity->GetPosition(), true);

            static float HANGING_ATTACH_APPLY_TURNSPEED_MULT = 0.00001f;
            static float HANGING_ATTACH_APPLY_TURNSPEED_CAP = 0.5f;
            float fHeadingDiff = m_pAttachToEntity->GetHeading() - GetHeading();

            if (fHeadingDiff > PI)
                fHeadingDiff -= 2.0f * PI;
            else if (fHeadingDiff < -PI)
                fHeadingDiff += 2.0f * PI;

            if (fHeadingDiff > HANGING_ATTACH_APPLY_TURNSPEED_CAP)
                fHeadingDiff = HANGING_ATTACH_APPLY_TURNSPEED_CAP;
            else if (fHeadingDiff < -HANGING_ATTACH_APPLY_TURNSPEED_CAP)
                fHeadingDiff = -HANGING_ATTACH_APPLY_TURNSPEED_CAP;

            // the PS2 multiplies the heading by the mass first, then by the tweak (25f414)
            m_vecTurnSpeed.z += fHeadingDiff * m_fMass * HANGING_ATTACH_APPLY_TURNSPEED_MULT;
        }
    }
    else if (m_pAttachToEntity->GetIsTypeVehicle() || m_pAttachToEntity->GetIsTypeObject())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->GetSpeed(GetPosition() - m_pAttachToEntity->GetPosition());
        m_vecTurnSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecTurnSpeed;
    }
}

// inlined into GetLightingTotal on the PS2 (25f770)
#pragma auto_inline on
// after PositionAttachedEntity's statics, where the original's .sdata has it
float TEST_ADD_AMBIENT_LIGHT_FRAC = 0.5f;

float CPhysical::GetLightingFromCol(bool bLightForRender) const
{
    float fLight = m_lightingFromCollision;
    float fAmbientLight =
        // the PS2 has no before-brightness ambient: 0x25f680 calls GetAmbientRed, Green and Blue (0x27b3f0-0x27b430)
        (CTimeCycle::GetAmbientRed() + CTimeCycle::GetAmbientGreen() + CTimeCycle::GetAmbientBlue()) *
        0.333333f;
    fLight += fAmbientLight;

    if (!bLightForRender)
    {
        fAmbientLight =
            (CTimeCycle::GetPostFx1Red() + CTimeCycle::GetPostFx1Green() + CTimeCycle::GetPostFx1Blue()) / 765.0f;
        fLight *= (1.0f - TEST_ADD_AMBIENT_LIGHT_FRAC) + TEST_ADD_AMBIENT_LIGHT_FRAC * fAmbientLight;

        fAmbientLight =
            (CTimeCycle::GetPostFx2Red() + CTimeCycle::GetPostFx2Green() + CTimeCycle::GetPostFx2Blue()) / 765.0f;
        fLight += TEST_ADD_AMBIENT_LIGHT_FRAC * fAmbientLight;
    }

    return fLight;
}

float CPhysical::GetLightingTotal() const
{
    bool bIgnorePostFxLights = false;
    if (m_areaCode != AREA_MAIN_MAP ||
        (GetIsTypePed() && ((CPed *)this)->GetPlayerData() &&
         (CGame::currArea != AREA_MAIN_MAP || ((CPed *)this)->GetPlayerData()->m_bForceInteriorLighting)))
        bIgnorePostFxLights = true;

    float fBaseLight = GetLightingFromCol(bIgnorePostFxLights);
    return fBaseLight + m_lightingFromPointLights;
}
#pragma auto_inline reset

Bool8 CPhysical::CanPhysicalBeDamaged(eWeaponType WeaponUsed, Bool8 *pBeingShotAt)
{
    if (pBeingShotAt)
        *pBeingShotAt = false;

    switch (WeaponUsed)
    {
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_GOLFCLUB:
    case WEAPONTYPE_NIGHTSTICK:
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_BASEBALLBAT:
    case WEAPONTYPE_SHOVEL:
    case WEAPONTYPE_POOL_CUE:
    case WEAPONTYPE_KATANA:
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
    case WEAPONTYPE_FLOWERS:
    case WEAPONTYPE_CANE:
        if (m_nPhysicalFlags.bNotDamagedByMelee)
            return false;
        break;
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_MINIGUN:
    case WEAPONTYPE_UZI_DRIVEBY:
        if (m_nPhysicalFlags.bNotDamagedByBullets)
            return false;
        if (pBeingShotAt)
            *pBeingShotAt = true;
        break;
    case WEAPONTYPE_FLAMETHROWER:
        if (m_nPhysicalFlags.bNotDamagedByFlames)
            return false;
        break;
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_ROCKET:
    case WEAPONTYPE_ROCKET_HS:
    case WEAPONTYPE_FREEFALL_BOMB:
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
    case WEAPONTYPE_DETONATOR:
    case WEAPONTYPE_EXPLOSION:
        if (GetIgnoresExplosions())
            return false;
        if (pBeingShotAt)
            *pBeingShotAt = true;
        break;
    case WEAPONTYPE_MOLOTOV:
        if (GetIgnoresExplosions() || m_nPhysicalFlags.bNotDamagedByFlames)
            return false;
        if (pBeingShotAt)
            *pBeingShotAt = true;
        break;
    case WEAPONTYPE_RAMMEDBYCAR:
    case WEAPONTYPE_RUNOVERBYCAR:
    case WEAPONTYPE_FALL:
        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return false;
        break;
    // the PS2's jump table runs to WEAPONTYPE_FLARE (59 entries, 64cfa0), its entry the default's
    case WEAPONTYPE_FLARE:
    default:
        break;
    }

    return true;
}
