#include "explosion.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (855920-8559c0, PC #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include "../Audio/AEExplosionAudioEntity.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/gamelogic.h"
#include "../Core/Crime.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Shadows.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Core/Entity.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Collision/ColPoint.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Renderer/color.h"
#include "../Renderer/pointlights.h"
#pragma inline_depth(8)  // the PS2 inlines CVector's constructor inside the headers' inlines too

CAEExplosionAudioEntity CExplosion::m_ExplosionAudioEntity;
// The PS2 array initializer at 0x00658150 calls the empty element constructor.
static CExplosion gaExplosion[MAX_EXPLOSIONS];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Explosion.cpp has 31 of their 31 values as literals too, and no name
// is known for them, so they stay numbers (PC #4452).

void CExplosion::Initialise()
{
    ClearAllExplosions();
}

void CExplosion::ClearAllExplosions()
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        gaExplosion[i].m_eExplosionType = EXP_TYPE_GRENADE;
        gaExplosion[i].m_vecExplosionPosition = CVector(0.0f, 0.0f, 0.0f);
        gaExplosion[i].m_fExplosionRadius = 1.0f;
        gaExplosion[i].m_fExplosionForce = 0.0f;
        gaExplosion[i].m_fExplosionPropagationRate = 0.0f;
        gaExplosion[i].m_fGroundZ = 0.0f;
        gaExplosion[i].m_pEntExplosionOwner = NULL;
        gaExplosion[i].m_pExplodingEntity = NULL;
        gaExplosion[i].m_TimeExpires = 0.0f;
        gaExplosion[i].m_cExplosionActive = false;
        gaExplosion[i].m_ParticleTimer = 0.0f;
        gaExplosion[i].m_bMakeSound = true;
        gaExplosion[i].m_fuelTime = 0;

        // this i is the one indexing gaExplosion too, as the strides of 0x88 and 0x80 in the original show
        for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
        {
            gaExplosion[i].m_fuelDir[i].x = 0.0f;
            gaExplosion[i].m_fuelDir[i].y = 0.0f;
            gaExplosion[i].m_fuelDir[i].z = 0.0f;
            gaExplosion[i].m_fuelOffsetDist[i] = 0.0f;
            gaExplosion[i].m_fuelSpeed[i] = 0.0f;
        }
    }
}

void CExplosion::Shutdown()
{
}

uint8 CExplosion::GetExplosionActiveCounter(UInt8 i)
{
    return gaExplosion[i].m_nTriggerExplosionSfx;
}

void CExplosion::ResetExplosionActiveCounter(UInt8 i)
{
    gaExplosion[i].m_nTriggerExplosionSfx = 0;
}

bool8 CExplosion::DoesExplosionMakeSound(UInt8 i)
{
    return gaExplosion[i].m_bMakeSound;
}

eExplosionType CExplosion::GetExplosionType(UInt8 i)
{
    return gaExplosion[i].m_eExplosionType;
}

CVector &CExplosion::GetExplosionPosition(UInt8 i)
{
    return gaExplosion[i].m_vecExplosionPosition;
}

bool CExplosion::TestForExplosionInArea(Int32 TestExplosionType, float MinX, float MaxX, float MinY, float MaxY,
                                        float MinZ, float MaxZ)
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            if (gaExplosion[i].m_eExplosionType == TestExplosionType || TestExplosionType == -1)
            {
                if (gaExplosion[i].m_vecExplosionPosition.x >= MinX && gaExplosion[i].m_vecExplosionPosition.x <= MaxX)
                {
                    if (gaExplosion[i].m_vecExplosionPosition.y >= MinY &&
                        gaExplosion[i].m_vecExplosionPosition.y <= MaxY)
                    {
                        if (gaExplosion[i].m_vecExplosionPosition.z >= MinZ &&
                            gaExplosion[i].m_vecExplosionPosition.z <= MaxZ)
                            return true;
                    }
                }
            }
        }
    }
    return false;
}

void CExplosion::RemoveAllExplosionsInArea(CVector Centre, float Radius)
{
    int32 i;
    float DistSqr;

    for (i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            DistSqr = (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) *
                          (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) +
                      (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) *
                          (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) +
                      (Centre.z - gaExplosion[i].m_vecExplosionPosition.z) *
                          (Centre.z - gaExplosion[i].m_vecExplosionPosition.z);

            if (DistSqr < Radius * Radius)
                gaExplosion[i].m_cExplosionActive = false;
        }
    }
}


void CExplosion::Update()
{
    // RV: libGTASA declares unused CRGBA dummyColor (DWARF line 1024); declared, it calls PC's out-of-line
    // CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's code here makes no such call, so PC's source didn't have it. The PS2's
    // (12f950) clears an unused 4-byte aggregate first, as Metrowerks does an aggregate initialiser, byte by byte
    RwRGBA dummyColor = {0, 0, 0, 0};
    for (int32 I = 0; I < MAX_EXPLOSIONS; I++)
    {
        CExplosion *pExplosion = &gaExplosion[I];

        if (!pExplosion->m_cExplosionActive)
            continue;

        if (pExplosion->m_ActivationTime)
        {
            if (CTimer::GetTimeInMilliseconds() > pExplosion->m_ActivationTime)
            {
                pExplosion->m_ActivationTime = 0;
                if (pExplosion->m_fExplosionForce)
                    CWorld::TriggerExplosion(pExplosion->m_vecExplosionPosition, pExplosion->m_fExplosionRadius,
                                             pExplosion->m_fExplosionForce, pExplosion->m_pExplodingEntity,
                                             pExplosion->m_pEntExplosionOwner,
                                             pExplosion->m_eExplosionType == EXP_TYPE_ROCKET ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_MINE ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_OBJECT ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_TANK_GRENADE,
                                             pExplosion->m_DamagePercentage);
            }
            continue;
        }

        float fRad = pExplosion->m_fExplosionPropagationRate * CTimer::GetTimeStep();
        pExplosion->m_fExplosionRadius += fRad;
        CVector Temp = pExplosion->m_vecExplosionPosition;
        int32 nTimeLeft = pExplosion->m_TimeExpires - CTimer::GetTimeInMilliseconds();

        switch (pExplosion->m_eExplosionType)
        {
        case EXP_TYPE_CAR:
        case EXP_TYPE_CAR_QUICK:
        case EXP_TYPE_BOAT:
            if (pExplosion->m_pExplodingEntity && (CGeneral::GetRandomNumber() & 31) == 0)
            {
                CVector RandomOffset(CGeneral::GetRandomNumberInRange(-0.5f, 0.5f),
                                     CGeneral::GetRandomNumberInRange(-0.5f, 0.5f), 0.0f);
                RandomOffset.Normalise();
                RandomOffset *= CGeneral::GetRandomNumberInRange(1.0f, 2.0f);
                RandomOffset += pExplosion->m_pExplodingEntity->GetPosition();
                RandomOffset.z += 2.0f;
                CCreepingFire::TryToStartFireAtCoors(RandomOffset, 0, true, false, FIRE_SPREAD_MAX_DOWN_DIST);
            }
            if (CTimer::m_FrameCounter & 1)
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 15.0f, 1.0f,
                                       0.7f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
            break;
        case EXP_TYPE_GRENADE:
        case EXP_TYPE_ROCKET:
        case EXP_TYPE_ROCKET_WEAK:
        case EXP_TYPE_HELI:
        case EXP_TYPE_MINE:
        case EXP_TYPE_OBJECT:
            if (CTimer::m_FrameCounter & 1)
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 20.0f, 1.0f,
                                       1.0f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
            if (pExplosion->m_eExplosionType == EXP_TYPE_HELI && CGeneral::GetRandomNumberInRange(0, 100) < 5 &&
                pExplosion->m_pExplodingEntity)
                AddExplosion(pExplosion->m_pExplodingEntity, pExplosion->m_pEntExplosionOwner, EXP_TYPE_ROCKET,
                             pExplosion->m_pExplodingEntity->GetPosition(), 0, true, -1.0f, false);
            break;
        case EXP_TYPE_MOLOTOV:
        {
            const CVector center;
            CVector pos = pExplosion->m_vecExplosionPosition;
            CWorld::SetPedsOnFire(pos.x, pos.y, pos.z, 6.0f, pExplosion->m_pEntExplosionOwner);
            CWorld::SetCarsOnFire(pos.x, pos.y, pos.z, 6.0f, pExplosion->m_pEntExplosionOwner);
            CWorld::SetWorldOnFire(pos.x, pos.y, pos.z, 0.1f, pExplosion->m_pEntExplosionOwner);

            // m_cExplosionActive counts the explosion's updates: 1 is its first
            if (pExplosion->m_cExplosionActive < 10 && pExplosion->m_cExplosionActive == 1)
            {
                CColPoint TestColPoint;
                CEntity *TestEntity;
                CVector PartCoors = pExplosion->m_vecExplosionPosition;
                PartCoors.z += 5.0f;
                if (CWorld::ProcessVerticalLine(PartCoors, -1000.0f, TestColPoint, TestEntity, true, false, false,
                                                false, true, false, NULL))
                    pExplosion->m_fGroundZ = TestColPoint.GetPosition().z;
                else
                    pExplosion->m_fGroundZ = pExplosion->m_vecExplosionPosition.z;
            }
            break;
        }
        case EXP_TYPE_TANK_GRENADE:  // listed on the PS2 (its table has 13 entries)
        case EXP_TYPE_SMALL:
        case EXP_TYPE_TINY:
            break;
        }

        if (nTimeLeft > 0)
            pExplosion->m_cExplosionActive++;
        else
            pExplosion->m_cExplosionActive = 0;

        // the PS2's counts frames (a byte) and moves the jets on by 1.8 of their speed a frame (0x12FF00)
        pExplosion->m_fuelTime++;

        // vehicle explosions throw up to three jets of burning fuel for their first 6 frames (AddExplosion picks them)
        if ((pExplosion->m_eExplosionType == EXP_TYPE_CAR || pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK ||
             pExplosion->m_eExplosionType == EXP_TYPE_BOAT || pExplosion->m_eExplosionType == EXP_TYPE_HELI) &&
            pExplosion->m_fuelTime < 6)
        {
            for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
            {
                if (pExplosion->m_fuelOffsetDist[i] > 0.0f)
                {
                    pExplosion->m_fuelOffsetDist[i] += 1.8f * pExplosion->m_fuelSpeed[i];
                    CVector pos = pExplosion->m_vecExplosionPosition;
                    pos += pExplosion->m_fuelDir[i] * pExplosion->m_fuelOffsetDist[i];
                    FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("explosion_fuel_car", &pos, NULL, false);
                    if (pFxSys)
                        pFxSys->PlayAndKill();
                }
            }
        }
    }
}

bool CExplosion::AddExplosion(CEntity *pExplodingEntity, CEntity *pEntExplosionOwner, eExplosionType ExplosionType,
                              CVector vecExplosionPosition, uint32 ActivationDelay, bool8 bMakeSound, float fCamShake,
                              bool8 noDamage)
{
    bool bExplosionFumbled = false;
    bool bFoundGround;
    float WaterZ;
    // RV: libGTASA declares CRGBA dummyColor and explosionColor (DWARF lines 241 and 242); PC's function has neither.
    // The PS2's (12e1e0) sets both up and never reads them: the first cleared a byte at a time, as Update's is
    RwRGBA dummyColor = {0, 0, 0, 0};
    RwRGBA explosionColor = {160, 160, 160, 255};

    if (pEntExplosionOwner == FindPlayerPed())
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 5;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 7.0f;
    }

    // original bug: tests the slot before the bound, so a full table reads gaExplosion[MAX_EXPLOSIONS]
    int32 I = 0;
    while (gaExplosion[I].m_cExplosionActive && I < MAX_EXPLOSIONS)
    {
        I++;
    }

    if (I == MAX_EXPLOSIONS)
        return false;

    CExplosion *pExplosion = &gaExplosion[I];

    pExplosion->m_eExplosionType = ExplosionType;
    pExplosion->m_vecExplosionPosition = vecExplosionPosition;
    pExplosion->m_fExplosionRadius = 1.0f;
    pExplosion->m_fExplosionForce = 0.0f;
    pExplosion->m_fGroundZ = 0.0f;
    pExplosion->m_DamagePercentage = 1.0f;

    TIDYREF(pExplosion->m_pEntExplosionOwner, (CEntity **)&pExplosion->m_pEntExplosionOwner);
    pExplosion->m_pEntExplosionOwner = pEntExplosionOwner;
    if (pEntExplosionOwner)
        REGREF(pEntExplosionOwner, &pExplosion->m_pEntExplosionOwner);

    TIDYREF(pExplosion->m_pExplodingEntity, (CEntity **)&pExplosion->m_pExplodingEntity);
    pExplosion->m_pExplodingEntity = pExplodingEntity;
    if (pExplodingEntity)
        REGREF(pExplodingEntity, &pExplosion->m_pExplodingEntity);

    pExplosion->m_cExplosionActive = 1;
    pExplosion->m_nTriggerExplosionSfx = true;

    pExplosion->m_bMakeSound = bMakeSound;

    pExplosion->m_fuelTime = 0;
    for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
    {
        if (i == 0 || CGeneral::GetRandomTrueFalse())
        {
            pExplosion->m_fuelDir[i].x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].z = CGeneral::GetRandomNumberInRange(0.2f, 1.0f);
            pExplosion->m_fuelOffsetDist[i] = CGeneral::GetRandomNumberInRange(0.5f, 2.0f);
            pExplosion->m_fuelSpeed[i] = CGeneral::GetRandomNumberInRange(0.3f, 0.7f);
        }
        else
            pExplosion->m_fuelOffsetDist[i] = 0.0f;
    }

    if (ActivationDelay)
        pExplosion->m_ActivationTime = CTimer::GetTimeInMilliseconds() + ActivationDelay;
    else
        pExplosion->m_ActivationTime = 0;

    switch (ExplosionType)
    {
    case EXP_TYPE_GRENADE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_GRENADE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_GRENADE_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        // the PS2 works out the camera's distance here and never uses it (sqrt.s at 12e72c and 12eb0c)
        CVector cameraOffset = TheCamera.GetPosition() - pExplosion->m_vecExplosionPosition;
        float distance = cameraOffset.Magnitude();

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            // the PS2's parent is the entity's CMatrix, allocated if it has none (GetMatrix), where PC's is its
            // RwFrame's matrix when it has one
            CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset,
                                              (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_MOLOTOV:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MOLOTOV_RADIUS;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_MOLOTOV_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        float TempZ = CWorld::FindGroundZFor3DCoord(vecExplosionPosition.x, vecExplosionPosition.y,
                                                    vecExplosionPosition.z + 3.0f, &bFoundGround, NULL);
        if (bFoundGround)
            vecExplosionPosition.z = TempZ;

        if (CWaterLevel::GetWaterLevelNoWaves(vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z,
                                              &WaterZ, NULL, NULL) &&
            vecExplosionPosition.z < WaterZ)
            bExplosionFumbled = true;
        else
        {
            FxSystem_c *fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &fxOffset,
                                                  (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition,
                                                         -36.0f);
                fxSysPtr->PlayAndKill();
            }
        }
        break;
    }
    case EXP_TYPE_ROCKET:
    case EXP_TYPE_ROCKET_WEAK:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_ROCKET_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_ROCKET_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        if (ExplosionType == EXP_TYPE_ROCKET_WEAK)
        {
            pExplosion->m_fExplosionForce = EXPLOSION_ROCKET_WEAK_FORCE;
            pExplosion->m_DamagePercentage = EXPLOSION_ROCKET_WEAK_DAMAGE;
        }

        // the PS2 works out the camera's distance here and never uses it (sqrt.s at 12e72c and 12eb0c)
        CVector cameraOffset = TheCamera.GetPosition() - pExplosion->m_vecExplosionPosition;
        float distance = cameraOffset.Magnitude();

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset,
                                              (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_CAR:
    case EXP_TYPE_CAR_QUICK:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_CAR_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_CAR_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_CAR_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;
        pExplosion->m_ParticleTimer = (int32)CTimer::GetTimeInMilliseconds();

        if (pExplosion->m_pExplodingEntity)
        {
            // TODO(#1433): a dead store standing in for the PS2's bodiless vehicle test here (12ec94): only the type's
            // load and mask and the 2 it's compared with are left
            bool bVehicle = false;
            if (pExplosion->m_pExplodingEntity->GetIsTypeVehicle())
                bVehicle = true;
            CCrime::ReportCrime(CRIME_CAUSE_EXPLOSION, pExplosion->m_pExplodingEntity, NULL);
        }

        if (pExplosion->m_pExplodingEntity)
        {
            CVehicle *pVehicle = (CVehicle *)pExplosion->m_pExplodingEntity;
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
            CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);

            FxSystem_c *fxSysPtr;
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_medium", &engineOffset,
                                              (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition,
                                                         0.0f);
                fxSysPtr->PlayAndKill();
            }
        }
        break;
    }
    case EXP_TYPE_BOAT:
    case EXP_TYPE_HELI:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_HELI_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_HELI_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_HELI_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;
        pExplosion->m_ParticleTimer = (int32)CTimer::GetTimeInMilliseconds();

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset,
                                              (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_MINE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        CVector Temp = vecExplosionPosition;
        Temp.z = CWorld::FindGroundZFor3DCoord(Temp.x, Temp.y, Temp.z + 4.0f, NULL, NULL);

        if (pExplosion->m_bMakeSound)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
        break;
    }
    case EXP_TYPE_OBJECT:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        if (pExplosion->m_bMakeSound)
            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
        break;
    }
    case EXP_TYPE_TANK_GRENADE:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset,
                                              (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_SMALL:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_SMALL_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_SMALL_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset,
                                              (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    case EXP_TYPE_TINY:
    {
        if (noDamage)
        {
            pExplosion->m_fExplosionRadius = 0.0f;
            pExplosion->m_fExplosionForce = 0.0f;
        }
        else
        {
            pExplosion->m_fExplosionRadius = EXPLOSION_SMALL_RADIUS;
            pExplosion->m_fExplosionForce = EXPLOSION_SMALL_FORCE;
        }
        pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + EXPLOSION_TIME + ActivationDelay;
        pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

        FxSystem_c *fxSysPtr = NULL;
        if (pExplodingEntity)
        {
            CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &fxOffset,
                                              (RwMatrix *)&pExplodingEntity->GetMatrix(), false);
        }
        else
            fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &vecExplosionPosition, NULL, false);

        if (fxSysPtr)
        {
            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            fxSysPtr->PlayAndKill();
        }
        break;
    }
    default:
        break;
    }

    if (pExplodingEntity)
        g_InterestingEvents.Add(CInterestingEvents::EExplosion, pExplodingEntity);

    if (!bExplosionFumbled)
    {
        Int32 NumFiresToBeCreated = 0;
        switch (ExplosionType)
        {
        case EXP_TYPE_MOLOTOV:
            NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 2) & 3;
            break;
        case EXP_TYPE_OBJECT:
        case EXP_TYPE_ROCKET:
        case EXP_TYPE_ROCKET_WEAK:
            NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 1) & 3;
            break;
        default:
            break;
        }

        if (NumFiresToBeCreated)
        {
            for (int32 i = 0; i < NumFiresToBeCreated; i++)
            {
                CVector pos = pExplosion->m_vecExplosionPosition;
                // libGTASA's row 934 has one column, at the `i` (`i != 0` gives a second one at the `!=`); its copy of
                // the position is on the declaration's row 932, before the test, so not Android's two-armed form
                if (i)
                {
                    pos.x += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                    pos.y += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                }

                pos.z = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 3.0f, &bFoundGround, NULL);

                float dist = CMaths::Abs(pos.z - pExplosion->m_vecExplosionPosition.z);

                if (bFoundGround && dist < 10.0f)
                {
                    float lifetimeScale = CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                    int32 bSpread;
                    if (i == 0)
                        bSpread = false;
                    else
                        bSpread = true;
                    gFireManager.StartFire(pos, FIRE_DEFAULT_SIZE, bSpread, pExplosion->m_pEntExplosionOwner,
                                           7000.0f * lifetimeScale, 3, true);
                }
            }

            if (pEntExplosionOwner && pEntExplosionOwner->GetIsTypePed() &&
                ((CPed *)pEntExplosionOwner)->GetPedType() == PEDTYPE_PLAYER1)
                CStats::IncrementStat(FIRES_STARTED, 1.0f);
        }

    }

    if (!bExplosionFumbled)
    {
        CVector TempCoors = vecExplosionPosition;
        TempCoors.z += 5.0f;
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowHeliTex, &TempCoors, 8.0f, 0.0f, 0.0f, -8.0f, 200, 0,
                                     0, 0, 10.0f, 30000, 1.0f);

        if (pExplosion->m_fExplosionForce && !pExplosion->m_ActivationTime)
            CWorld::TriggerExplosion(vecExplosionPosition, pExplosion->m_fExplosionRadius,
                                     pExplosion->m_fExplosionForce, pExplodingEntity, pEntExplosionOwner,
                                     ExplosionType == EXP_TYPE_ROCKET || ExplosionType == EXP_TYPE_CAR_QUICK ||
                                         ExplosionType == EXP_TYPE_MINE || ExplosionType == EXP_TYPE_OBJECT ||
                                         ExplosionType == EXP_TYPE_TANK_GRENADE,
                                     pExplosion->m_DamagePercentage);

        if (ExplosionType == EXP_TYPE_MOLOTOV)
        {
            if (-1.0f == fCamShake)
                fCamShake = 0.2f;
            TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
        }
        else
        {
            if (-1.0f == fCamShake)
                fCamShake = 0.6f;
            TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
            CPad::GetPad(0)->StartShake_Distance(300, 128, vecExplosionPosition.x, vecExplosionPosition.y,
                                                 vecExplosionPosition.z);
            if (CGameLogic::IsCoopGameGoingOn())
                CPad::GetPad(1)->StartShake_Distance(300, 128, vecExplosionPosition.x, vecExplosionPosition.y,
                                                     vecExplosionPosition.z);
        }

        return true;
    }

    pExplosion->m_cExplosionActive = 0;
    return false;
}
