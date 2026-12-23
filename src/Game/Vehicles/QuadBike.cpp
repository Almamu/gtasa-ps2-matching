// Camera.h ahead of handlingMgr.h (QuadBike.h's): the original's .rdata has MAX_HORIZ_MOUSE_ACCEL ahead of 3.6f and 50.0f
// (871ab0), and its initialisers have MIN_HORIZONTAL_ACCEL's first (853ae0)
// (and .bss has MIN_HORIZONTAL_ACCEL in its place among the header constants, c1cb00-c1cb18)
#include "../Core/Camera.h"
#include "QuadBike.h"
#include "handlingMgr.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Control/cheat.h"
#include "../Control/record.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskTypes.h"

#include "Bike.h"

// The numbers left bare in this file (PC #4452) are tuning: the quad's air resistance, the wheelie and stoppie balance,
// the lean rates and the speed caps are Android's literals too; the stick's dead zone for mouse steering and the
// mouse's clamp in the air are PC's own

CQuadBike::CQuadBike(int nModelIndex, UInt8 CreatedBy)
    : CAutomobile(nModelIndex, CreatedBy, false)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    RideAnimData.m_animGroup = ANIM_QUAD_PED;

    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    pBikeHandling = mod_HandlingManager.GetBikePointer(nHandlingIndex);

    m_vehicleType = VEHICLE_TYPE_QUADBIKE;

    m_fSwingArmLength = 0.0f;  // the PS2 clears it too (0x3D7AF0)
    m_fForkYOffset = 0.0f;
    m_fForkZOffset = 0.0f;
    m_fSteerAngleTan = 0.0f;

    SetupSuspensionLines();

    m_fSteerAngle = 0.0f;
    bWheelieForCamera = false;
}

CQuadBike::~CQuadBike()
{
}

void CQuadBike::SetupSuspensionLines()
{
    m_fSwingArmLength = 1.0f;

    CAutomobile::SetupSuspensionLines();
}

void CQuadBike::ResetSuspension()
{
    CAutomobile::ResetSuspension();
}

CVector vecQuadResistance(0.995f, 0.995f, 1.0f);

bool bDoQuadDamping = true;

// these sit just before CQuadBike's vtable, and nothing says what they were called
static const float QUAD_RESISTANCE_INAIR_X = 0.995f;
static const float QUAD_SPEED_DAMP_X = 0.5f;
static const float QUAD_SPEED_DAMP_Y = 1.0f;
static const float QUAD_SPEED_DAMPEXTRA_Y = 1.0f;

#pragma push
#pragma inline_depth(8)  // Inline the vector arithmetic in the turn forces.
void CQuadBike::ProcessControl()
{
    if (GetStatus() == STATUS_PLAYER && bDoQuadDamping)
    {
        float fSpeedMultX = QUAD_SPEED_DAMP_X;
        float fSpeedMultY = QUAD_SPEED_DAMP_Y;
        CVector TurnResistance = vecQuadResistance;
        CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

        if (m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f && m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f)
        {
            fSpeedMultX = QUAD_RESISTANCE_INAIR_X;

            if ((m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f || m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f) && GetMatrix().GetForward().z > 0.0f)
            {
                TurnResistance.x -=
                    MIN(0.07f, 0.25f * CMaths::Abs(pBikeHandling->fWheelieBalancePoint - GetMatrix().GetForward().z));
            }
            else
            {
                TurnResistance.x = QUAD_RESISTANCE_INAIR_X;
                fSpeedMultY = QUAD_SPEED_DAMPEXTRA_Y;
            }
        }
        else if (m_aWheelCounts[REAR_LEFT_WHEEL] == 1.0f && m_aWheelCounts[REAR_RIGHT_WHEEL] == 1.0f)
        {
            fSpeedMultX = QUAD_RESISTANCE_INAIR_X;

            if (GetMatrix().GetForward().z < 0.0f)
            {
                TurnResistance.x *=
                    MIN(0.1f, 0.3f * CMaths::Abs(pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z)) +
                    0.9f;
            }
        }

        TurnResistance.x *= 1.0f / (1.0f + fSpeedMultX * m_vecTurnSpeedTemp.x * m_vecTurnSpeedTemp.x);
        TurnResistance.y *= 1.0f / (1.0f + fSpeedMultY * m_vecTurnSpeedTemp.y * m_vecTurnSpeedTemp.y);

        TurnResistance.x = CMaths::Pow(TurnResistance.x, CTimer::GetTimeStep());
        TurnResistance.y = CMaths::Pow(TurnResistance.y, CTimer::GetTimeStep());

        float fTempTurnForceX = m_vecTurnSpeedTemp.x * TurnResistance.x - m_vecTurnSpeedTemp.x;
        float fTempTurnForceY = m_vecTurnSpeedTemp.y * TurnResistance.y - m_vecTurnSpeedTemp.y;

        TurnResistance = -1.0f * GetMatrix().GetUp() * fTempTurnForceY * m_fTurnMass;
        CVector TurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);

        TurnResistance = GetMatrix().GetUp() * fTempTurnForceX * m_fTurnMass;
        TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);
    }

    CAutomobile::ProcessControl();

    // The PS2 checks the postponed flag here (0x003D80F0), as in CMonsterTruck::ProcessControl.
    if (GetWasPostponed())
        return;
}

// Air steering tuning in PS2 .sdata at 0x00667EB4 and 0x00667EB8.
static float QUAD_INAIR_ROTF = 0.0015f;

static float QUAD_INAIR_ROTLIM = 0.03f;

// PC's: the mouse turns the quad in the air when it's on for the camera (Android tests for a keyboard), each dot product
// is taken once, and the lean angle subtracts the steering's share where Android divides by the negated lock. The lean
// forces test for no wheels on the ground first, cap the speed with MIN and the constant first, and take the time step
// in the call as Bike.cpp does (with Android's `fLeanForce *= CTimer::GetTimeStep();` the second one's fchs and fstp
// are scheduled after the integer moves around them)
bool CQuadBike::ProcessAI(uint32 &nProcContFlags)
{
    if (GetStatus() != STATUS_PLAYER)
    {
        return CAutomobile::ProcessAI(nProcContFlags);
    }

    CColModel *pColModel = &GetColModel();

    AutoPilot.SlowingDownForCar = false;
    AutoPilot.SlowingDownForPed = false;

    if (AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
    {
        return false;
    }

    m_vecCOM = pHandling->CentreOfMass;

    if (pDriver && pDriver->IsPlayer())
    {
        PruneReferences();

        if (pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN) ||
            pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
            pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
            pDriver->GetPedState() == PED_ARRESTED)
        {
            SetIsHandbrakeOn(true);
            SetBrakePedal(1.0f);
            SetGasPedal(0.0f);
        }
        else
        {
            CPad *pPad = NULL;

            if (pDriver && pDriver->IsPlayer())
            {
                ProcessControlInputs(((CPlayerPed *)pDriver)->m_nPedType);
                pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
            }

            float fLeanForce = 0.0f;
            float fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetRight());

            // TODO(#325): Both speed limits use the shared assembly for the retail accumulator and square root.
            if (RideAnimData.m_fLeanFwd < 0.0f && fRotSpeed < pBikeHandling->fLeanBakCOMMult)
            {
                if (nNoOfContactWheels == 0)
                {
                    fLeanForce = QUAD_INAIR_ROTF * (RideAnimData.m_fLeanFwd * m_fTurnMass);
                }
                else if (GetBrakePedal() == 0.0f && !GetIsHandbrakeOn())
                {
                    fLeanForce = pBikeHandling->fLeanBakForceMult * (RideAnimData.m_fLeanFwd * m_fTurnMass) *
                                 MIN(0.1f, m_vecMoveSpeed.Magnitude());
                }

                ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                               m_vecCOM + GetMatrix().GetForward());
            }
            else if (RideAnimData.m_fLeanFwd > 0.0f && fRotSpeed > -pBikeHandling->fLeanFwdCOMMult)
            {
                if (nNoOfContactWheels == 0)
                {
                    fLeanForce = QUAD_INAIR_ROTF * (RideAnimData.m_fLeanFwd * m_fTurnMass);
                }
                else if (GetBrakePedal() > 0.0f)
                {
                    fLeanForce = pBikeHandling->fLeanFwdForceMult * (RideAnimData.m_fLeanFwd * m_fTurnMass) *
                                 MIN(0.1f, m_vecMoveSpeed.Magnitude());
                }

                ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                               m_vecCOM + GetMatrix().GetForward());
            }

            if (m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f && m_aWheelRatios[REAR_LEFT_WHEEL] == 1.0f &&
                m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f && m_aWheelRatios[REAR_RIGHT_WHEEL] == 1.0f && pPad)
            {
                if (GetIsHandbrakeOn())
                {
                    fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetUp());

                    if ((fRotSpeed < QUAD_INAIR_ROTLIM && pPad->GetSteeringLeftRight() < 0.0f) ||
                        (fRotSpeed > -QUAD_INAIR_ROTLIM && pPad->GetSteeringLeftRight() > 0.0f))
                    {
                        ApplyTurnForce(m_fTurnMass * (QUAD_INAIR_ROTF * ((pPad->GetSteeringLeftRight() / PAD_STICK_RANGE) *
                                                                     CTimer::GetTimeStep())) * GetMatrix().GetRight(),
                                       m_vecCOM + GetMatrix().GetForward());
                    }
                }
                else
                {
                    fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());

                    if ((fRotSpeed < QUAD_INAIR_ROTLIM && pPad->GetSteeringLeftRight() < 0.0f) ||
                        (fRotSpeed > -QUAD_INAIR_ROTLIM && pPad->GetSteeringLeftRight() > 0.0f))
                    {
                        ApplyTurnForce(m_fTurnMass * (QUAD_INAIR_ROTF * ((pPad->GetSteeringLeftRight() / PAD_STICK_RANGE) *
                                                                     CTimer::GetTimeStep())) * GetMatrix().GetRight(),
                                       m_vecCOM + GetMatrix().GetUp());
                    }
                }
            }

            float fLeanRateOfChange = CMaths::Pow(pBikeHandling->fDesLeanReturnFrac, CTimer::GetTimeStep());
            RideAnimData.m_fLeanAngle = fLeanRateOfChange * RideAnimData.m_fLeanAngle -
                                        (1.0f - fLeanRateOfChange) * (pBikeHandling->fFullAnimAngle * m_fSteerAngle /
                                                                      (PI * pHandling->fSteeringLock / 180.0f));

            DoDriveByShootings();

            if (CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT))
            {
                DoHoverSuspensionRatios();
            }
        }
    }

    return false;
}

// PC's mouse steering: these sit just before CQuadBike's vtable, and nothing says what they were called
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was flt_871ad8)
static const float QUAD_MOUSE_STEER_MULT = -0.0035f;
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was flt_871adc)
static const float QUAD_MOUSE_STEER_RETURN_LIMIT = 0.35f;
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was flt_871ae0)
static const float QUAD_MOUSE_STEER_RETURN_RATE = 0.98f;

// the mouse is read through CPad::GetAmountMouseMoved(), as in CBike's (PC #1207): reading NewMouseControllerState
// directly loads the lean's product the other way round
void CQuadBike::ProcessControlInputs(uint8 CtrlNum)
{
    CAutomobile::ProcessControlInputs(CtrlNum);

    // no mouse steering on the PS2 (CCamera::m_bUseMouse3rdPerson is read by three functions there, none a vehicle's); it divides by 128 (div.s at 0x3d89d4)
    RideAnimData.m_fLeanFwd +=
        (-CPad::GetPad(CtrlNum)->GetSteeringUpDown() / PAD_STICK_RANGE - RideAnimData.m_fLeanFwd) * 0.2f *
        CTimer::GetTimeStep();


    RideAnimData.m_fLeanFwd = MIN(MAX(RideAnimData.m_fLeanFwd, -1.0f), 1.0f);

    if (CPad::GetPad(CtrlNum)->DisablePlayerControls)
    {
        RideAnimData.m_fLeanFwd = 0.0f;
    }
}

#pragma pop
void CQuadBike::ProcessSuspension()
{
    CAutomobile::ProcessSuspension();
}

void CQuadBike::ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim)
{
    if (!m_nFlags.bOffscreen)
    {
        CBike::ProcessRiderAnims(pPed, this, &RideAnimData, pBikeHandling, 0);
    }
}

float QUAD_HBSTEER_ANIM_MULT = -0.4f;

void CQuadBike::PreRender()
{
    CAutomobile::PreRender();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    float fDiffWheelZ;
    float fAngY;
    CMatrix matrix;
    CVector posn, wheelPosn;  // wheelPosn below posn in the frame on the PS2 (3d8b18)

    pModelInfo->GetWheelPosn(REAR_LEFT_WHEEL, wheelPosn, false);
    SetTransmissionRotation(m_aCarNodes[QUAD_REAR_AXLE], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL], m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], wheelPosn,
                            false);

    pModelInfo->GetWheelPosn(FRONT_LEFT_WHEEL, wheelPosn, false);

    if (m_aCarNodes[QUAD_SUSPENSION_LF])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[QUAD_SUSPENSION_LF]), false);
        posn = matrix.GetTranslate();

        fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] - wheelPosn.z;

        fAngY = CMaths::ATan2(fDiffWheelZ, CMaths::Abs(wheelPosn.x));

        matrix.SetRotateY(fAngY);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[QUAD_SUSPENSION_RF])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[QUAD_SUSPENSION_RF]), false);
        posn = matrix.GetTranslate();

        fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL] - wheelPosn.z;

        fAngY = CMaths::ATan2(fDiffWheelZ, CMaths::Abs(wheelPosn.x));

        matrix.SetRotateY(-fAngY);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[QUAD_HANDLEBARS])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[QUAD_HANDLEBARS]), false);
        posn = matrix.GetTranslate();

        matrix.SetRotateZ(QUAD_HBSTEER_ANIM_MULT * RideAnimData.m_fAnimLeanLeft);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
}

void CQuadBike::Fix()
{
    Damage.ResetDamageStatus();

    Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);

    m_nVehicleFlags.bIsDamaged = false;

    RpClumpForAllAtomics((RpClump *)m_pRwObject, CVehicleModelInfo::HideAllComponentsAtomicCB,
                         (void *)VEHICLE_ATOMIC_DAMAGED);

    Damage.SetWheelStatus(FRONT_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_RIGHT_WHEEL, DT_WHEEL_INTACT);
}

void CQuadBike::SetupDamageAfterLoad()
{
    if (m_aCarNodes[QUAD_BODY_F])
    {
        SetBumperDamage(FRONT_BUMPER, false);
    }

    if (m_aCarNodes[QUAD_BODY_R])
    {
        SetDoorDamage(BONNET, false);
    }
}
