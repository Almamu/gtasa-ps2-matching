// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (c1cac0-c1cad8)
#include "../Core/Camera.h"
#include "MonsterTruck.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../RwStuff/MemoryMgr.h"
#include "handlingMgr.h"
#include "../Core/ModelIds.h"

#include "../Collision/Collision.h"

float CMonsterTruck::DUMPER_COL_ANGLEMULT = 0.0002f;
float fWheelExtensionRate = 0.1f;

// The numbers left bare in this file (PC #4452) are Android's literals too: the tyres' disks at 0.6f of the wheel's
// radius, the ride height's 4.0f (Automobile.cpp's form), the 0.35f ground normal a wheel springs off, and the wheel's
// push on a vehicle under it, a quarter of it sideways. Named since:
// the transmissions' wheels (DamageMgr.h's eWheels, as Automobile.cpp has them)

CMonsterTruck::CMonsterTruck(int nModelIndex, UInt8 CreatedBy)
    : CAutomobile(nModelIndex, CreatedBy, false)
{
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aBigTyreCompression[i] = 1.0f;
    }

    SetupSuspensionLines();

    m_vehicleType = VEHICLE_TYPE_MONSTERTRUCK;
    m_nAutomobileFlags.bIsMonsterTruck = true;
}

CMonsterTruck::~CMonsterTruck()
{
}

void CMonsterTruck::SetupSuspensionLines()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = pModelInfo->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();
    int16 i;

    m_fWheelRadius = pModelInfo->GetWheelScale(true) * 0.5f;

    if (pColData->m_pDiskArray == NULL)
    {
        pColData->m_useDisksNotLines = true;
        pColData->m_nNoOfDisks = MAX_WHEELS;
        pColData->m_pDiskArray = (CColDisk *)CMemoryMgr::Malloc(MAX_WHEELS * sizeof(CColDisk), 0);
    }
    else if (!pColData->m_useDisksNotLines)
    {
        CMemoryMgr::Free(pColData->m_pDiskArray);

        pColData->m_useDisksNotLines = true;
        pColData->m_nNoOfDisks = MAX_WHEELS;
        pColData->m_pDiskArray = (CColDisk *)CMemoryMgr::Malloc(MAX_WHEELS * sizeof(CColDisk), 0);
    }

    CVector vecDiskDepth(0.0f, 0.0f, 0.0f);

    for (i = 0; i < MAX_WHEELS; i++)
    {
        CVector posn;

        pModelInfo->GetWheelPosn(i, posn, false);

        if (i < 2)
            vecDiskDepth.x = -1.0f;
        else
            vecDiskDepth.x = 1.0f;

        pColData->m_pDiskArray[i].Set(m_fWheelRadius, posn, vecDiskDepth, m_fWheelRadius * 0.6f, SURFACE_TYPE_WHEELBASE,
                                      COLPOINT_PIECETYPE_FRONTLEFTWHEEL, COL_LIGHTING_FULL);

        switch (i)
        {
        case REAR_LEFT_WHEEL:
            pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_REARLEFTWHEEL;
            break;
        case FRONT_RIGHT_WHEEL:
            pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_FRONTRIGHTWHEEL;
            break;
        case REAR_RIGHT_WHEEL:
            pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_REARRIGHTWHEEL;
            break;
        }

        m_fSuspensionLength[i] = posn.z + pHandling->fSuspensionUpperLimit;
        m_fLineLength[i] = posn.z + pHandling->fSuspensionLowerLimit;
    }

    // as CAutomobile::SetupSuspensionLines works it out: the start negated (3c9384) and fLength reused below
    float fStart = m_fSuspensionLength[0];
    float fLength = m_fSuspensionLength[0] - m_fLineLength[0];
    fLength *= 1.0f - 1.0f / (4.0f * pHandling->fSuspensionForce);
    m_fHeightAboveRoad = -fStart + fLength + m_fWheelRadius;

    m_fRearHeightAboveRoad = m_fHeightAboveRoad;

    for (i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelSuspensionHeights[i] = -m_fHeightAboveRoad + 0.5f * pModelInfo->m_wheelScale;
        m_aWheelRatios[i] = 1.0f;
    }

    // the PS2 reads m_fLineLength[i] with the loop's i (4) here, which is m_fHeightAboveRoad (3c940c)
    if (m_fLineLength[i] - m_fWheelRadius < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = m_fLineLength[i] - m_fWheelRadius;

    fLength = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());
    if (colModel.GetBoundSphere().m_fRadius < fLength)
        colModel.GetBoundSphere().m_fRadius = fLength;
}

void CMonsterTruck::ResetSuspension()
{
    CAutomobile::ResetSuspension();

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelSuspensionHeights[i] = m_fLineLength[i];
        m_aBigTyreCompression[i] = 1.0f;
    }
}

void CMonsterTruck::ProcessControl()
{
    int32 i;

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            m_aWheelRatios[i] = m_fSuspensionLength[i] - m_aWheelSuspensionHeights[i];
            m_aWheelRatios[i] /= m_fSuspensionLength[i] - m_fLineLength[i];

            static bool MONSTER_TRUCK_CAP_RATIOS = true;
            if (m_aWheelRatios[i] < 0.0f && MONSTER_TRUCK_CAP_RATIOS)
                m_aWheelRatios[i] = 0.0f;
        }
        else
        {
            m_aWheelRatios[i] = 1.0f;
        }
    }

    CAutomobile::ProcessControl();

    if (GetWasPostponed())
        return;

    if (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0f || m_vecTurnSpeed.x != 0.0f ||
        m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f)
    {
        ExtendSuspension();
    }
}

void CMonsterTruck::ProcessControlCollisionCheck(bool bDoMovement)
{
    ExtendSuspension();

    CAutomobile::ProcessControlCollisionCheck(bDoMovement);

    for (int i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            m_aWheelRatios[i] = m_fSuspensionLength[i] - m_aWheelSuspensionHeights[i];
            m_aWheelRatios[i] /= m_fSuspensionLength[i] - m_fLineLength[i];
        }
        else
        {
            m_aWheelRatios[i] = 1.0f;
        }
    }
}

void CMonsterTruck::ExtendSuspension()
{
    for (int i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelSuspensionHeights[i] -= fWheelExtensionRate * m_fWheelRadius * CTimer::GetTimeStep();  // the rate first on the PS2

        if (m_aWheelSuspensionHeights[i] < m_fLineLength[i])
            m_aWheelSuspensionHeights[i] = m_fLineLength[i];
        else if (m_aWheelSuspensionHeights[i] > m_fSuspensionLength[i])
            m_aWheelSuspensionHeights[i] = m_fSuspensionLength[i];

        m_aWheelRatios[i] = 1.0f;
    }
}


void CMonsterTruck::ProcessSuspension()
{
    int32 i;
    float aWheelSpringForces[MAX_WHEELS];
    CVector aWheelSpeeds[MAX_WHEELS];
    CVector aWheelDirections[MAX_WHEELS];
    CVector aWheelOffsets[MAX_WHEELS];

    // The PS2 computes forward speed at 0x003C97E4 before processing the wheels.
    // TODO(#364): The shared Abs helper preserves this calculation even though the result is unused.
    const float fSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    for (i = 0; i < MAX_WHEELS; i++)
    {
        aWheelDirections[i] = -1.0f * GetMatrix().GetUp();

        if (m_aWheelRatios[i] < 1.0f)
            aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
        else
            aWheelOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            float fSusBias = pHandling->fSuspensionBias;

            if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                fSusBias = 1.0f - fSusBias;

            ApplySpringCollisionAlt(pHandling->fSuspensionForce, aWheelDirections[i], aWheelOffsets[i],
                                    m_aWheelRatios[i], fSusBias, m_aWheelColPoints[i].GetNormal(),
                                    aWheelSpringForces[i]);
        }
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);

        if (m_aGroundPhysicalPtrs[i])
        {
            aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
        }

        // Automobile.h's static const, which this unit keeps a copy of (8717d4); Android has it at every wheel-ratio
        // test and store, but the others here are cl's shared 1.0f, so they stay literals
        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[i].GetNormal().z > 0.35f)
        {
            aWheelDirections[i] = -m_aWheelColPoints[i].GetNormal();
        }
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            ApplySpringDampening(pHandling->fSuspensionDamping, aWheelSpringForces[i], aWheelDirections[i],
                                 aWheelOffsets[i], aWheelSpeeds[i]);
        }
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f && m_aGroundPhysicalPtrs[i] && m_aGroundPhysicalPtrs[i]->GetIsTypeVehicle())
        {
            static float MONSTER_TRUCK_WHEEL_DAMAGE_MULT = 0.05f;
            static float MONSTER_TRUCK_WHEEL_FORCE_MULT = -0.05f;

            if (m_aWheelRatios[i] < 0.5f)
            {
                float fDamage = m_fMass * (MONSTER_TRUCK_WHEEL_DAMAGE_MULT * (1.0f - m_aWheelRatios[i]));
                ((CVehicle *)m_aGroundPhysicalPtrs[i])
                    ->VehicleDamage(fDamage, m_aWheelColPoints[i].GetPieceTypeB(), this,
                                    &m_aWheelColPoints[i].GetPosition(), &m_aWheelColPoints[i].GetNormal(),
                                    WEAPONTYPE_RAMMEDBYCAR);
            }

            if (m_aWheelColPoints[i].GetNormal().z > 0.5f)
            {
                CVector vecForce = m_aWheelColPoints[i].GetNormal();
                vecForce.x *= 0.25f;
                vecForce.y *= 0.25f;

                m_aGroundPhysicalPtrs[i]->ApplyForce(
                    vecForce * MONSTER_TRUCK_WHEEL_FORCE_MULT * (1.0f - m_aWheelRatios[i]) *
                        m_aGroundPhysicalPtrs[i]->m_fMass,
                    m_aWheelColPoints[i].GetPosition() - m_aGroundPhysicalPtrs[i]->GetPosition(), true);
            }
        }

        m_aGroundPhysicalPtrs[i] = NULL;
    }
}

void CMonsterTruck::PreRender()
{
    for (int i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelSuspensionHeights[i] > m_fSuspensionLength[i])
            m_aWheelSuspensionHeights[i] = m_fSuspensionLength[i];
    }

    CAutomobile::PreRender();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    CMatrix matrix;
    CVector wheelPosn, posn;

    pModelInfo->GetWheelPosn(0, wheelPosn, false);
    SetTransmissionRotation(m_aCarNodes[TRUCK_TRANSMISSION_F], m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL],
                            m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL], wheelPosn, true);

    pModelInfo->GetWheelPosn(1, wheelPosn, false);
    SetTransmissionRotation(m_aCarNodes[TRUCK_TRANSMISSION_R], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL],
                            m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], wheelPosn, false);

    if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[TRUCK_MISC_A])
    {
        SetComponentRotation(m_aCarNodes[TRUCK_MISC_A], ROT_AXIS_X, DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics,
                             true);
    }
}

int32 CMonsterTruck::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    if (GetStatus() != STATUS_SIMPLE)
    {
        m_nVehicleFlags.bVehicleColProcessed = true;
    }

    {
        int32 i;
        CColModel &colModel = GetColModel();
        CCollisionData *pColData = colModel.GetCollisionData();
        int32 nNoOfCollisions = 0; // libGTASA's location list starts at 0
        int32 nNoOfWheelCollisions = 0;
        float aTempWheelRatios[MAX_WHEELS];

        for (i = 0; i < MAX_WHEELS; i++)
            aTempWheelRatios[i] = m_aWheelSuspensionHeights[i];

        // the PS2 tests bHalfSpeedCollision first, as CAutomobile's does
        if (m_nPhysicalFlags.bHalfSpeedCollision || m_nPhysicalFlags.bSkipLineCol || pEntity->GetIsTypePed())
        {
            pColData->m_nNoOfDisks = 0;
        }

        nNoOfCollisions =
            CCollision::ProcessColModels(GetMatrix(), colModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                         aColPoints, m_aWheelColPoints, aTempWheelRatios, false);

        if (pColData->m_nNoOfDisks == 0)
        {
            pColData->m_nNoOfDisks = MAX_WHEELS;
        }
        else
        {
            for (i = 0; i < MAX_WHEELS; i++)
            {
                if (aTempWheelRatios[i] > m_aWheelSuspensionHeights[i] &&
                    (GetUsesCollision() || nNoOfCollisions == 0))
                {
                    nNoOfWheelCollisions++;

                    m_aWheelRatios[i] = 0.0f;
                    m_aWheelSuspensionHeights[i] = aTempWheelRatios[i];
                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical *)pEntity;
                        REGREF(pEntity, (CEntity **)&m_aGroundPhysicalPtrs[i]);

                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();

                        if (pEntity->GetIsTypeVehicle())
                            m_storedCollisionLighting[i] = ((CVehicle *)pEntity)->m_storedCollisionLighting[i];
                    }

                    m_LastMaterialToHaveBeenStandingOn = m_aWheelColPoints[i].GetSurfaceTypeB();

                    if (pEntity->GetIsTypeBuilding())
                    {
                        pEntityWeAreOnForVisibilityCheck = pEntity;
                        m_nFlags.bTunnel = pEntity->m_nFlags.bTunnel;
                        m_nFlags.bTunnelTransition = pEntity->m_nFlags.bTunnelTransition;
                    }
                }
            }
        }

        if (nNoOfCollisions > 0 || nNoOfWheelCollisions > 0)
        {
            AddCollisionRecord(pEntity);

            if (!pEntity->GetIsTypeBuilding())
            {
                ((CPhysical *)pEntity)->AddCollisionRecord(this);
            }

            if (nNoOfCollisions > 0)
            {
                if (pEntity->GetIsTypeBuilding() ||
                    (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass))
                {
                    SetHasHitWall(true);
                }
            }
        }

        return nNoOfCollisions;
    }
}
