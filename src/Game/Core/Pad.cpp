#pragma auto_inline on
#include "Pad.h"
#include "Timer.h"
#include "controllerconfig.h"
#include "player.h"
#include "../Animation/CutsceneMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/Task.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../skeleton/skeleton.h"
#include "../win/win.h"
#include "Camera.h"
#include "../Control/gamelogic.h"
#include "../Renderer/Draw.h"

// Android's (Pad.cpp:55)
#define MAX_PADS 2

// The file's .bss (b72cb0-b73440). Under the precompiled header the plain ones come out last touched first:
// TempKeyState (b72cb0), then OldKeyState and NewKeyState, which Pad.h's inlines touch first (NewKeyState first).
// Those with a zero initialiser follow in definition order (m_bMapPadOneToPadTwo at b73400 to bSniperAllowMovement at
// b73403), then the mouse states, whose constructor only stores zeros, in definition order (b73404-b73440), then the
// header constants and Pads. Android defines three of the bools with no initialiser (its Pad.cpp:72-74) and only
// declares the keyboard states (its Pad.h:173-175); bInvertLook4Pad, which neither Android nor libGTASA has, keeps the
// asm import's name (Pad.h, #911). The zero initialisers are accepted as the original's: class K, maintainer
// 2026-11-20 on #3296, a zero initialiser the original's .bss layout requires
CKeyboardState CPad::NewKeyState;
CKeyboardState CPad::OldKeyState;
CKeyboardState CPad::TempKeyState;
bool8 CPad::m_bMapPadOneToPadTwo = false;
bool8 CPad::m_bDebugCamPCOn = false;
bool8 CPad::bInvertLook4Pad = false;
bool8 CPad::bSniperAllowMovement = false;

// Android's (Pad.cpp:75), the file's .data (8cd782)
bool8 CPad::bSniperAimWithRightStick = true;

// Android's (Pad.cpp:78-81)
CMouseControllerState CPad::PCTempMouseControllerState;
CMouseControllerState CPad::NewMouseControllerState;
CMouseControllerState CPad::OldMouseControllerState;
CPad Pads[MAX_PADS];

// win/osw.cpp's IsForeground, isCurrentModeFullscreen, DInput_InitMouseDevice, DInput8_GetMouseState and CapturePad.
// PsGlobal is in win.h: CPad::UpdateMouse reads its mouse device (c8cfa4) directly, not through RsGlobal.ps (was the
// invented extern pMouseDevice)
#include "../win/osw.h"

// The numbers left bare in this file (#4452): the `case`s of the switches on Mode are the pad's four control
// configurations, 0 to 3 (no names known: Android has the literals); the sticks' 50 and 100 are dead zones taken off
// the stick (by half again for the mouse camera), and the DirectInput mouse's buttons are rgbButtons' subscripts.

bool8 CControllerState::CheckForInput()
{
    if (RightStickX || RightStickY || LeftStickX || LeftStickY || DPadUp || DPadDown || DPadLeft || DPadRight ||
           ButtonTriangle || ButtonCross || ButtonCircle || ButtonSquare || Start || Select || LeftShoulder1 ||
           LeftShoulder2 || RightShoulder1 || RightShoulder2 || ShockButtonL || ShockButtonR)
        return true;
    return false;
}

void CKeyboardState::Clear()
{
    int16 i;

    for (i = 0; i < PAD_NUM_FUNCTION_KEYS; i++)
        kFunc[i] = 0;
    for (i = 0; i < PAD_NUM_ASCII_KEYS; i++)
        kAscii[i] = 0;
    kPGDN = 0;
    kPGUP = 0;
    kEND = 0;
    kHOME = 0;
    kDEL = 0;
    kINS = 0;
    kESC = 0;
    kRIGHT = 0;
    kLEFT = 0;
    kDOWN = 0;
    kUP = 0;
    kNUMPAD_NUMLOCK = 0;
    kNUMPAD_PLUS = 0;
    kNUMPAD_MINUS = 0;
    kNUMPAD_TIMES = 0;
    kNUMPAD_DIVIDE = 0;
    kNUMPAD_FOUR = 0;
    kNUMPAD_THREE = 0;
    kNUMPAD_TWO = 0;
    kNUMPAD_ONE = 0;
    kNUMPAD_DOT = 0;
    kNUMPAD_EIGHT = 0;
    kNUMPAD_SEVEN = 0;
    kNUMPAD_SIX = 0;
    kNUMPAD_FIVE = 0;
    kPAUSE_BREAK = 0;
    kSCROLL_LOCK = 0;
    kNUMPAD_ZERO = 0;
    kNUMPAD_NINE = 0;
    kENTER = 0;
    kCAPSLK = 0;
    kTAB = 0;
    kBACKSP = 0;
    kRALT = 0;
    kLALT = 0;
    kRCTRL = 0;
    kLCTRL = 0;
    kRSHIFT = 0;
    k98_SHIFT = 0;
    kLSHIFT = 0;
    kWINDOW_RIGHT_CLICK_KEY = 0;
    kRIGHT_WINDOW_KEY = 0;
    kLEFT_WINDOW_KEY = 0;
}

void CPad::ClearKeyBoardHistory()
{
    NewKeyState.Clear();
    OldKeyState.Clear();
    TempKeyState.Clear();
}

// called, not inlined, by Clear (2477a0): the PS2 defines it after (247800)
#pragma auto_inline off
void CPad::SetInputOccured()
{
    LastTimeTouched = CTimer::GetTimeInMilliseconds();
}
#pragma auto_inline on

UInt32 CPad::InputHowLongAgo()
{
    return CTimer::GetTimeInMilliseconds() - LastTimeTouched;
}

CMouseControllerState::CMouseControllerState()
{
    m_bLeftButton = false;
    m_bRightButton = false;
    m_bMiddleButton = false;
    m_bWheelMovedUp = false;
    m_bWheelMovedDown = false;
    m_fWheelMoved = 0.0f;
    m_AmountMoved.x = 0.0f;
    m_AmountMoved.y = 0.0f;
    m_bMsFirstXButton = false;
    m_bMsSecondXButton = false;
}

void CMouseControllerState::Clear()
{
    m_bLeftButton = false;
    m_bRightButton = false;
    m_bMiddleButton = false;
    m_bWheelMovedUp = false;
    m_bWheelMovedDown = false;
    m_bMsFirstXButton = false;
    m_bMsSecondXButton = false;
}

bool8 CMouseControllerState::CheckForInput()
{
    return m_bLeftButton || m_bRightButton || m_bMiddleButton || m_bWheelMovedUp || m_bWheelMovedDown ||
           m_bMsFirstXButton || m_bMsSecondXButton || m_AmountMoved.x != 0.0f || m_AmountMoved.y != 0.0f;
}

// (the PC's CMousePointerStateHelper::GetMouseSetUp and CPad::UpdateMouse, on DirectInput, are gone: the PS2 has no
// mouse)

CControllerState CPad::ReconcileTwoControllersInput(const CControllerState &From1rstController,
                                                    const CControllerState &From2ndController)
{
    static CControllerState ReconState;

    ReconState.Clear();

    if (From1rstController.LeftShoulder1 || From2ndController.LeftShoulder1)
        ReconState.LeftShoulder1 = PAD_BUTTON_DOWN;
    if (From1rstController.LeftShoulder2 || From2ndController.LeftShoulder2)
        ReconState.LeftShoulder2 = PAD_BUTTON_DOWN;
    if (From1rstController.RightShoulder1 || From2ndController.RightShoulder1)
        ReconState.RightShoulder1 = PAD_BUTTON_DOWN;
    if (From1rstController.RightShoulder2 || From2ndController.RightShoulder2)
        ReconState.RightShoulder2 = PAD_BUTTON_DOWN;
    if (From1rstController.Start || From2ndController.Start)
        ReconState.Start = PAD_BUTTON_DOWN;
    if (From1rstController.Select || From2ndController.Select)
        ReconState.Select = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonSquare || From2ndController.ButtonSquare)
        ReconState.ButtonSquare = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonTriangle || From2ndController.ButtonTriangle)
        ReconState.ButtonTriangle = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonCross || From2ndController.ButtonCross)
        ReconState.ButtonCross = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonCircle || From2ndController.ButtonCircle)
        ReconState.ButtonCircle = PAD_BUTTON_DOWN;
    if (From1rstController.ShockButtonL || From2ndController.ShockButtonL)
        ReconState.ShockButtonL = PAD_BUTTON_DOWN;
    if (From1rstController.ShockButtonR || From2ndController.ShockButtonR)
        ReconState.ShockButtonR = PAD_BUTTON_DOWN;

    if (From1rstController.LeftStickX >= 0 && From2ndController.LeftStickX >= 0)
        ReconState.LeftStickX = MAX(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickX <= 0 && From2ndController.LeftStickX <= 0)
        ReconState.LeftStickX = MIN(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickY >= 0 && From2ndController.LeftStickY >= 0)
        ReconState.LeftStickY = MAX(From1rstController.LeftStickY, From2ndController.LeftStickY);
    if (From1rstController.LeftStickY <= 0 && From2ndController.LeftStickY <= 0)
        ReconState.LeftStickY = MIN(From1rstController.LeftStickY, From2ndController.LeftStickY);

    if ((From1rstController.LeftStickX > 0 && From2ndController.LeftStickX < 0) ||
        (From1rstController.LeftStickX < 0 && From2ndController.LeftStickX > 0))
        ReconState.LeftStickX = 0;
    if ((From1rstController.LeftStickY > 0 && From2ndController.LeftStickY < 0) ||
        (From1rstController.LeftStickY < 0 && From2ndController.LeftStickY > 0))
        ReconState.LeftStickY = 0;

    if (From1rstController.RightStickX >= 0 && From2ndController.RightStickX >= 0)
        ReconState.RightStickX = MAX(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickX <= 0 && From2ndController.RightStickX <= 0)
        ReconState.RightStickX = MIN(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickY >= 0 && From2ndController.RightStickY >= 0)
        ReconState.RightStickY = MAX(From1rstController.RightStickY, From2ndController.RightStickY);
    if (From1rstController.RightStickY <= 0 && From2ndController.RightStickY <= 0)
        ReconState.RightStickY = MIN(From1rstController.RightStickY, From2ndController.RightStickY);

    if ((From1rstController.RightStickX > 0 && From2ndController.RightStickX < 0) ||
        (From1rstController.RightStickX < 0 && From2ndController.RightStickX > 0))
        ReconState.RightStickX = 0;
    if ((From1rstController.RightStickY > 0 && From2ndController.RightStickY < 0) ||
        (From1rstController.RightStickY < 0 && From2ndController.RightStickY > 0))
        ReconState.RightStickY = 0;

    if (From1rstController.DPadUp || From2ndController.DPadUp)
        ReconState.DPadUp = PAD_BUTTON_DOWN;
    if (From1rstController.DPadDown || From2ndController.DPadDown)
        ReconState.DPadDown = PAD_BUTTON_DOWN;
    if (From1rstController.DPadLeft || From2ndController.DPadLeft)
        ReconState.DPadLeft = PAD_BUTTON_DOWN;
    if (From1rstController.DPadRight || From2ndController.DPadRight)
        ReconState.DPadRight = PAD_BUTTON_DOWN;

    if ((ReconState.DPadUp || ReconState.LeftStickY < 0) && (ReconState.DPadDown || ReconState.LeftStickY > 0))
    {
        ReconState.DPadUp = 0;
        ReconState.DPadDown = 0;
        ReconState.LeftStickY = 0;
    }
    if ((ReconState.DPadLeft || ReconState.LeftStickX < 0) && (ReconState.DPadRight || ReconState.LeftStickX > 0))
    {
        ReconState.DPadLeft = 0;
        ReconState.DPadRight = 0;
        ReconState.LeftStickX = 0;
    }

    return ReconState;
}

void CPad::SetDrunkInputDelay(Int32 FrameDelay)
{
    DrunkDrivingBufferUsed = FrameDelay;
}

void CPad::StartShake(Int16 Duration, UInt8 Frequency, UInt32 DelayAfterThisOne)
{
    if (!FrontEndMenuManager.m_PrefsUseVibration)
        return;
    if (CCutsceneMgr::IsCutsceneRunning())
        return;

    if (Frequency == 0)
    {
        ShakeDur = 0;
        ShakeFreq = 0;
        return;
    }

    if (CTimer::GetTimeInMilliseconds() < NoShakeBeforeThis && Frequency <= NoShakeFreq)
        return;

    if (Duration > ShakeDur)
    {
        ShakeDur = Duration;
        ShakeFreq = Frequency;
    }
    NoShakeBeforeThis = CTimer::GetTimeInMilliseconds() + DelayAfterThisOne;
    NoShakeFreq = Frequency;
}

void CPad::StartShake_Distance(Int16 Duration, UInt8 Frequency, float X, float Y, float Z)
{
    float Distance = 0.0f;

    // the body under the test on the PS2, no early return (2478c8, both tests branching to the end)
    if (FrontEndMenuManager.m_PrefsUseVibration && !CCutsceneMgr::IsCutsceneRunning())
    {
        Distance = CMaths::Sqrt((TheCamera.GetPosition().x - X) * (TheCamera.GetPosition().x - X) +
                                (TheCamera.GetPosition().y - Y) * (TheCamera.GetPosition().y - Y) +
                                (TheCamera.GetPosition().z - Z) * (TheCamera.GetPosition().z - Z));

        if (Distance < PAD_SHAKE_MAX_DIST)
        {
            if (Frequency == 0)
            {
                ShakeDur = 0;
                ShakeFreq = 0;
            }
            else if (Duration > ShakeDur)
            {
                ShakeDur = Duration;
                ShakeFreq = Frequency;
            }
        }
    }
}

// PC only, so there's no Android text or DWARF for it. The shake's range as a named constant (one symbol more, as
// 1 to 7 unused locals gave) keeps the squared distance's x term loading its factors in the original's order (fmb,
// 2026-11-24; was FAKEMATCH #2518's unused valued local)
void CPad::StartShake_Train(float X, float Y)
{
    if (!FrontEndMenuManager.m_PrefsUseVibration)
        return;
    if (CCutsceneMgr::IsCutsceneRunning())
        return;
    if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        return;

    float fDistSqr = (TheCamera.GetPosition().x - X) * (TheCamera.GetPosition().x - X) +
                     (TheCamera.GetPosition().y - Y) * (TheCamera.GetPosition().y - Y);

    const float fShakeRange = PAD_SHAKE_MAX_DIST;
    if (fDistSqr < fShakeRange * fShakeRange && ShakeDur < PAD_TRAIN_SHAKE_DURATION)
    {
        ShakeDur = PAD_TRAIN_SHAKE_DURATION;
        ShakeFreq = (UInt8)(fShakeRange - CMaths::Sqrt(fDistSqr) + PAD_TRAIN_SHAKE_MIN_FREQ);
    }
}

// Was FAKEMATCH #2913; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on #3296. fm2
// named both from libGTASA's Pad.o (53fb40 = CPad::ProcessPCSpecificStuff, 541a60 = static
// CPad::UpdatePadsTillStable). Pad.h declares ProcessPCSpecificStuff since #3795 (a payment); taking the names as CPad
// members still needs UpdatePadsTillStable's static declaration there (+1 in every unit: crX's cwpredict on main
// 7d6acca58 has Camera.cpp's 51a740 differ, room -11..+0, and no backed Camera payment fits, blk2) and their
// config/matched rows renamed, as the decorated names change.
// nullsub_330 and ReturnTrue are written as free functions with placeholder and invented names: nothing in
// the exe refers to any of them, so their class, names and parameters are unknown, and only their addresses put them
// here.
void nullsub_330()
{
}

// Ahead of StopShaking and GetPad, as the PS2 has it (0x248ED0): it calls both
void CPad::StopPadsShaking()
{
    GetPad(0)->StopShaking(0);
    GetPad(1)->StopShaking(1);
}

// libpad's (the SDK's libpad.h): the PS2's motors are driven directly, from the actuator bytes below
extern "C" int scePadSetActDirect(int port, int slot, const unsigned char *data);
// the actuator bytes CPad::Update and StopShaking hand scePadSetActDirect (0x66B9C0: small motor, large motor; the
// six libpad reads). Real name unknown
static UInt8 PadActDirect[6];

// The PS2's stops the shake and, once the pad is set up, both motors (0x248F10)
void CPad::StopShaking(Int16 PadNum)
{
    ShakeDur = 0;
    ShakeFreq = 0;
    if (Phase == PAD_PHASE_END)
    {
        PadActDirect[0] = 0;
        PadActDirect[1] = 0;
        scePadSetActDirect(PadNum, 0, PadActDirect);
    }
}

// PC-only accessors with no name or use in any source (was FAKEMATCH #2977; unimprovable, maintainer 2026-11-19)
// IsPhaseEnded and GetAverageWeapon are CPad's (they read its Phase and AverageWeapon / AverageEntries), but
// nothing in the exe calls them and libGTASA has neither, so their names are invented. The first sits between
// StopShaking and GetPad and says whether the pad's set-up has reached its last step; the second, after
// ResetAverageWeapon, is the average weapon's value.
bool CPad::IsPhaseEnded()
{
    return Phase == PAD_PHASE_END ? true : false;
}

// the PS2's (0x247A30): only the two pads' updates, no mouse or keyboard; defined before GetPad and Update,
// which the game calls here (0x248F60, 0x247A70) rather than inlines
void CPad::UpdatePads()
{
    GetPad(0)->Update(0);
    GetPad(1)->Update(1);
}

// libpad's (the SDK's libpad.h), as the PS2's set-up and read use them
extern "C" int scePadGetState(int port, int slot);
extern "C" int scePadInfoMode(int port, int slot, int term, int offs);
extern "C" int scePadSetMainMode(int port, int slot, int offs, int lock);
extern "C" int scePadGetReqState(int port, int slot);
extern "C" int scePadInfoPressMode(int port, int slot);
extern "C" int scePadEnterPressMode(int port, int slot);
extern "C" int scePadInfoAct(int port, int slot, int actno, int term);
extern "C" int scePadSetActAlign(int port, int slot, const unsigned char *data);
extern "C" int scePadRead(int port, int slot, unsigned char *rdata);
#define scePadStateDiscon 0
#define scePadStateFindCTP1 2
#define scePadStateExecCmd 5
#define scePadStateStable 6
#define scePadStateError 7
#define scePadReqStateComplete 0
#define scePadReqStateFailed 1
#define InfoModeCurID 1
#define InfoModeCurExID 2
#define InfoModeIdTable 4

// the pad types InfoModeCurID gives and scePadRead's second byte's high nibble: digital and DualShock (2)
#define PAD_TYPE_DIGITAL 4  // real name unknown
#define PAD_TYPE_DUALSHOCK 7  // real name unknown
// the second byte's low nibble in pressure-sensitive mode: 9 more bytes, a button's pressure each
#define PAD_DATA_PRESSURE 9  // real name unknown

// scePadRead's buttons (the low byte first, active low): the SDK's SCE_PAD* bits of libpad.h
#define PAD_L2 0x0001
#define PAD_R2 0x0002
#define PAD_L1 0x0004
#define PAD_R1 0x0008
#define PAD_TRIANGLE 0x0010
#define PAD_CIRCLE 0x0020
#define PAD_CROSS 0x0040
#define PAD_SQUARE 0x0080
#define PAD_SELECT 0x0100
#define PAD_L3 0x0200
#define PAD_R3 0x0400
#define PAD_START 0x0800
#define PAD_UP 0x1000
#define PAD_RIGHT 0x2000
#define PAD_DOWN 0x4000
#define PAD_LEFT 0x8000

// the actuator alignment the set-up gives scePadSetActAlign (0x66B9C8: the small motor on byte 0, the large on 1).
// Real name unknown
static UInt8 PadActAlign[6];

// Name invented: a stick's 0-255 reading less the dead zone round its centre (42 each way), scaled back to -127..127
static inline void ApplyStickDeadZone(int16 &Stick)
{
    Int16 Offset = Stick - 128;

    if (Offset < 43 && Offset >= -42)
        Stick = 0;
    else if (Offset > 0)
        Stick = MAX(0, Offset - 42) * 127 / 85;
    else
        Stick = MIN(0, Offset + 42) * 127 / 85;
}

// The PS2's (0x247A70): the pad's set-up (Phase: the DualShock 2's analogue mode locked on, its pressure-sensitive
// mode and its motors), then the frame's read and the motors
void CPad::Update(Int16 PadNum)
{
    Int16 State;
    Int16 ID, ExID;
    UInt8 Data[32];
    UInt16 Buttons;

    OldState = NewState;

    State = scePadGetState(PadNum, 0);

    switch (Phase)
    {
    case PAD_PHASE_START:
        if (State == scePadStateStable || State == scePadStateFindCTP1)
        {
            ID = scePadInfoMode(PadNum, 0, InfoModeCurID, 0);
            if (ID == 0)
                break;
            ExID = scePadInfoMode(PadNum, 0, InfoModeCurExID, 0);
            if (ExID > 0)
                ID = ExID;
            switch (ID)
            {
            case PAD_TYPE_DIGITAL:
            case PAD_TYPE_DUALSHOCK:
                Phase = PAD_PHASE_GET_INFO;
                break;
            default:
                Phase = PAD_PHASE_END;
                break;
            }
        }
        break;
    case PAD_PHASE_GET_INFO:
        if (scePadInfoMode(PadNum, 0, InfoModeIdTable, -1) == 0)
        {
            Phase = PAD_PHASE_END;
            break;
        }
        Phase = PAD_PHASE_LOCK_ANALOGUE_BUTTON;
    case PAD_PHASE_LOCK_ANALOGUE_BUTTON:
        if (scePadSetMainMode(PadNum, 0, 1, 3) == 1)
            Phase = PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK;
        break;
    case PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK:
        if (scePadGetReqState(PadNum, 0) == scePadReqStateFailed)
            Phase = PAD_PHASE_LOCK_ANALOGUE_BUTTON;
        if (scePadGetReqState(PadNum, 0) == scePadReqStateComplete)
            Phase = PAD_PHASE_LOCK_ANALOGUE_BUTTON_2ND_PASS;
        break;
    case PAD_PHASE_LOCK_ANALOGUE_BUTTON_2ND_PASS:
        if (scePadSetMainMode(PadNum, 0, 1, 3) == 1)
            Phase = PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK_2ND_PASS;
        break;
    case PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK_2ND_PASS:
        if (scePadGetReqState(PadNum, 0) == scePadReqStateFailed)
            Phase = PAD_PHASE_LOCK_ANALOGUE_BUTTON;
        if (scePadGetReqState(PadNum, 0) == scePadReqStateComplete)
            Phase = PAD_PHASE_FIND_DUALSHOCK_2;
        break;
    case PAD_PHASE_FIND_DUALSHOCK_2:
        if (scePadInfoPressMode(PadNum, 0) == 1)
            Phase = PAD_PHASE_SET_PRESSURE_SENSITIVE;
        else
            Phase = PAD_PHASE_SET_VIBRATION;
        break;
    case PAD_PHASE_SET_PRESSURE_SENSITIVE:
        if (scePadEnterPressMode(PadNum, 0) == 1)
            Phase = PAD_PHASE_SET_PRESSURE_SENSITIVE_CHECK;
        break;
    case PAD_PHASE_SET_PRESSURE_SENSITIVE_CHECK:
        if (scePadGetReqState(PadNum, 0) == scePadReqStateFailed)
            Phase = PAD_PHASE_SET_PRESSURE_SENSITIVE;
        if (scePadGetReqState(PadNum, 0) == scePadReqStateComplete)
            Phase = PAD_PHASE_SET_VIBRATION;
        break;
    case PAD_PHASE_SET_VIBRATION:
        if (scePadInfoAct(PadNum, 0, -1, 0) == 0)
            Phase = PAD_PHASE_END;
        PadActAlign[0] = 0;
        PadActAlign[1] = 1;
        PadActAlign[2] = 0xFF;
        PadActAlign[3] = 0xFF;
        PadActAlign[4] = 0xFF;
        PadActAlign[5] = 0xFF;
        if (scePadSetActAlign(PadNum, 0, PadActAlign))
            Phase = PAD_PHASE_GET_FINAL_STATE;
        break;
    case PAD_PHASE_GET_FINAL_STATE:
        if (scePadGetState(PadNum, 0) != scePadStateExecCmd)
            Phase = PAD_PHASE_END;
        break;
    case PAD_PHASE_END:
    default:
        if (State == scePadStateError)
            break;
        if (State != scePadStateStable && State != scePadStateFindCTP1)
            break;

        if (ShakeDur)
        {
            ShakeDur = MAX(0, ShakeDur - (Int32)CTimer::GetTimeElapsedInMilliseconds());
            if (ShakeDur == 0)
            {
                PadActDirect[0] = 0;
                PadActDirect[1] = 0;
                scePadSetActDirect(PadNum, 0, PadActDirect);
            }
            else
            {
                PadActDirect[1] = ShakeFreq * (255 - CDraw::FadeValue) / 255;
                PadActDirect[0] = 0;
                scePadSetActDirect(PadNum, 0, PadActDirect);
            }
        }

        if (scePadRead(PadNum, 0, Data) == 0)
        {
            NewState.Clear();
            break;
        }

        if (Data[0] == 0)
        {
            Buttons = 0xFFFF ^ ((Data[2] << 8) | Data[3]);

            switch (Data[1] >> 4)
            {
            case PAD_TYPE_DIGITAL:
                NewState.Clear();
                if (PadNum == 0)
                {
                    bPadLost[PadNum] = true;
                    Phase = PAD_PHASE_START;
                }
                else if (PadNum == 1)
                {
                    if (CGameLogic::IsCoopGameGoingOn() || CGameLogic::IsScriptCoopGameGoingOn())
                        bPadLost[PadNum] = true;
                    Phase = PAD_PHASE_START;
                }
                break;
            case PAD_TYPE_DUALSHOCK:
                if (PadNum == 0)
                {
                    if (bPadLost[PadNum])
                    {
                        bPadLost[PadNum] = false;
                        Phase = PAD_PHASE_START;
                    }
                }
                else if (PadNum == 1)
                {
                    if (bPadLost[PadNum])
                    {
                        bPadLost[PadNum] = false;
                        Phase = PAD_PHASE_START;
                    }
                }

                if ((Data[1] & 0xF) != PAD_DATA_PRESSURE)
                {
                    if (Buttons & PAD_UP)
                        NewState.DPadUp = 255;
                    else
                        NewState.DPadUp = 0;
                    if (Buttons & PAD_DOWN)
                        NewState.DPadDown = 255;
                    else
                        NewState.DPadDown = 0;
                    if (Buttons & PAD_LEFT)
                        NewState.DPadLeft = 255;
                    else
                        NewState.DPadLeft = 0;
                    if (Buttons & PAD_RIGHT)
                        NewState.DPadRight = 255;
                    else
                        NewState.DPadRight = 0;
                    if (Buttons & PAD_TRIANGLE)
                        NewState.ButtonTriangle = 255;
                    else
                        NewState.ButtonTriangle = 0;
                    if (Buttons & PAD_CROSS)
                        NewState.ButtonCross = 255;
                    else
                        NewState.ButtonCross = 0;
                    if (Buttons & PAD_SQUARE)
                        NewState.ButtonSquare = 255;
                    else
                        NewState.ButtonSquare = 0;
                    if (Buttons & PAD_CIRCLE)
                        NewState.ButtonCircle = 255;
                    else
                        NewState.ButtonCircle = 0;
                    if (Buttons & PAD_START)
                        NewState.Start = 255;
                    else
                        NewState.Start = 0;
                    if (Buttons & PAD_SELECT)
                        NewState.Select = 255;
                    else
                        NewState.Select = 0;
                    if (Buttons & PAD_L1)
                        NewState.LeftShoulder1 = 255;
                    else
                        NewState.LeftShoulder1 = 0;
                    if (Buttons & PAD_L2)
                        NewState.LeftShoulder2 = 255;
                    else
                        NewState.LeftShoulder2 = 0;
                    if (Buttons & PAD_R1)
                        NewState.RightShoulder1 = 255;
                    else
                        NewState.RightShoulder1 = 0;
                    if (Buttons & PAD_R2)
                        NewState.RightShoulder2 = 255;
                    else
                        NewState.RightShoulder2 = 0;
                    if (Buttons & PAD_L3)
                        NewState.ShockButtonL = 255;
                    else
                        NewState.ShockButtonL = 0;
                    if (Buttons & PAD_R3)
                        NewState.ShockButtonR = 255;
                    else
                        NewState.ShockButtonR = 0;

                    NewState.RightStickX = Data[4];
                    NewState.RightStickY = Data[5];
                    NewState.LeftStickX = Data[6];
                    NewState.LeftStickY = Data[7];
                    ApplyStickDeadZone(NewState.RightStickX);
                    ApplyStickDeadZone(NewState.RightStickY);
                    ApplyStickDeadZone(NewState.LeftStickX);
                    ApplyStickDeadZone(NewState.LeftStickY);
                }
                else
                {
                    NewState.DPadUp = Data[10];
                    NewState.DPadUp = NewState.DPadUp * 4 > 255 ? 255 : NewState.DPadUp * 4;
                    NewState.DPadDown = Data[11];
                    NewState.DPadDown = NewState.DPadDown * 4 > 255 ? 255 : NewState.DPadDown * 4;
                    NewState.DPadLeft = Data[9];
                    NewState.DPadLeft = NewState.DPadLeft * 4 > 255 ? 255 : NewState.DPadLeft * 4;
                    NewState.DPadRight = Data[8];
                    NewState.DPadRight = NewState.DPadRight * 4 > 255 ? 255 : NewState.DPadRight * 4;
                    NewState.ButtonTriangle = Data[12];
                    NewState.ButtonTriangle = NewState.ButtonTriangle * 4 > 255 ? 255 : NewState.ButtonTriangle * 4;
                    NewState.ButtonCross = Data[14];
                    NewState.ButtonCross = NewState.ButtonCross * 4 > 255 ? 255 : NewState.ButtonCross * 4;
                    NewState.ButtonSquare = Data[15];
                    NewState.ButtonSquare = NewState.ButtonSquare * 4 > 255 ? 255 : NewState.ButtonSquare * 4;
                    NewState.ButtonCircle = Data[13];
                    NewState.ButtonCircle = NewState.ButtonCircle * 4 > 255 ? 255 : NewState.ButtonCircle * 4;
                    if (Buttons & PAD_START)
                        NewState.Start = 255;
                    else
                        NewState.Start = 0;
                    if (Buttons & PAD_SELECT)
                        NewState.Select = 255;
                    else
                        NewState.Select = 0;
                    NewState.LeftShoulder1 = Data[16];
                    NewState.LeftShoulder2 = Data[18];
                    NewState.RightShoulder1 = Data[17];
                    NewState.RightShoulder2 = Data[19];
                    if (Buttons & PAD_L3)
                        NewState.ShockButtonL = 255;
                    else
                        NewState.ShockButtonL = 0;
                    if (Buttons & PAD_R3)
                        NewState.ShockButtonR = 255;
                    else
                        NewState.ShockButtonR = 0;

                    NewState.RightStickX = Data[4];
                    NewState.RightStickY = Data[5];
                    NewState.LeftStickX = Data[6];
                    NewState.LeftStickY = Data[7];
                    ApplyStickDeadZone(NewState.RightStickX);
                    ApplyStickDeadZone(NewState.RightStickY);
                    ApplyStickDeadZone(NewState.LeftStickX);
                    ApplyStickDeadZone(NewState.LeftStickY);
                }
                break;
            default:
                if (PadNum == 0)
                {
                    if (bPadLost[PadNum])
                    {
                        bPadLost[PadNum] = false;
                        Phase = PAD_PHASE_START;
                    }
                }
                else if (PadNum == 1)
                {
                    if (bPadLost[PadNum])
                    {
                        bPadLost[PadNum] = false;
                        Phase = PAD_PHASE_START;
                    }
                }
                break;
            }

            if (NewState.CheckForInput())
                LastTimeTouched = CTimer::GetTimeInMilliseconds();
        }
        else
        {
            // a bad read: the frame's horn and nothing pressed
            if (++field_116 >= PAD_HORN_HISTORY_SIZE)
                field_116 = 0;
            field_111[field_116] = GetHorn();
            NewState.Clear();
            return;
        }
        break;
    }

    if (PadNum == 0)
    {
        if (State == scePadStateDiscon)
        {
            bPadNotConnected[PadNum] = true;
            Phase = PAD_PHASE_START;
        }
        else
            bPadNotConnected[PadNum] = false;
    }
    else if (PadNum == 1)
    {
        if (State == scePadStateDiscon)
        {
            if (CGameLogic::IsCoopGameGoingOn() || CGameLogic::IsScriptCoopGameGoingOn())
                bPadNotConnected[PadNum] = true;
            Phase = PAD_PHASE_START;
        }
        else
            bPadNotConnected[PadNum] = false;
    }

    if (!FrontEndMenuManager.m_field5c && (bPadNotConnected[PadNum] || bPadLost[PadNum]))
        FrontEndMenuManager.m_fieldps2_f8 = true;

    if (++field_116 >= PAD_HORN_HISTORY_SIZE)
        field_116 = 0;

    field_111[field_116] = GetHorn();

    for (Int32 C = PAD_DRUNK_BUFFER_SIZE - 2; C >= 0; C--)
        SteeringLeftRightBuffer[C + 1] = SteeringLeftRightBuffer[C];

    if (JustOutOfFrontEnd)
        JustOutOfFrontEnd--;
}

// The PS2's (0x248E50) also restarts the set-up of a pad lost meanwhile
void CPad::FixPadsAfterSave()
{
    UpdatePads();

    if (bPadLost[0])
    {
        GetPad(0)->Phase = PAD_PHASE_START;
        bPadLost[0] = false;
    }
    if (bPadLost[1])
    {
        GetPad(1)->Phase = PAD_PHASE_START;
        bPadLost[1] = false;
    }
}

CPad *CPad::GetPad(int32 nPadNumber)
{
    return &Pads[nPadNumber];
}

int16 CPad::GetSteeringLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    // two copies on the PS2, modes 0 and 2 and modes 1 and 3 (it compares 3, 1, 2, 0: 248fa8), as GetSteeringUpDown
    switch (Mode)
    {
    case 0:
    case 2:
        SteeringLeftRightBuffer[0] = NewState.LeftStickX;
        return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
    case 1:
    case 3:
        SteeringLeftRightBuffer[0] = NewState.LeftStickX;
        return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
    }
    return 0;
}

int16 CPad::GetSteeringUpDown()
{
    if (DisablePlayerControls)
        return 0;

    // two returns on the PS2, modes 0 and 2 and modes 1 and 3 (it compares 3, 1, 2, 0)
    switch (Mode)
    {
    case 0:
    case 2:
        return NewState.LeftStickY;
    case 1:
    case 3:
        return NewState.LeftStickY;
    }
    return 0;
}

Int16 CPad::GetCarGunUpDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightStickY;
    case 3:
        return (NewState.DPadUp - NewState.DPadDown) / 2;
    }
    return 0;
}

Int16 CPad::GetCarGunLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightStickX;
    case 3:
        return (NewState.DPadRight - NewState.DPadLeft) / 2;
    }
    return 0;
}

int16 CPad::GetPedWalkLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    // two returns on the PS2, modes 0 and 2 and modes 1 and 3 (it compares 3, 1, 2, 0)
    switch (Mode)
    {
    case 0:
    case 2:
        return NewState.LeftStickX;
    case 1:
    case 3:
        return NewState.LeftStickX;
    }
    return 0;
}

Int16 CPad::GetAnalogueLeftRight()
{
    switch (Mode)
    {
    case 0:
    case 2:
    {
        Int16 Stick = NewState.LeftStickX;
        Int16 DPad = (NewState.DPadRight - NewState.DPadLeft) / 2;
        if (ABS(Stick) > ABS(DPad))
            return Stick;
        return DPad;
    }
    case 1:
    case 3:
        return NewState.LeftStickX;
    }
    return 0;
}

int16 CPad::GetPedWalkUpDown()
{
    if (DisablePlayerControls)
        return 0;

    // two returns on the PS2, modes 0 and 2 and modes 1 and 3 (it compares 3, 1, 2, 0)
    switch (Mode)
    {
    case 0:
    case 2:
        return NewState.LeftStickY;
    case 1:
    case 3:
        return NewState.LeftStickY;
    }
    return 0;
}

Int16 CPad::GetAnalogueUpDown()
{
    switch (Mode)
    {
    case 0:
    case 2:
    {
        Int16 Stick = NewState.LeftStickY;
        Int16 DPad = (NewState.DPadDown - NewState.DPadUp) / 2;
        if (ABS(Stick) > ABS(DPad))
            return Stick;
        return DPad;
    }
    case 1:
    case 3:
        return NewState.LeftStickY;
    }
    return 0;
}

// this and GetLookRight, CycleCameraModeUpJustDown, Next/LastStationJustUp, CycleWeaponLeftJustDown,
// ShiftTargetLeftJustDown, JumpJustDown and GetDisplayVitalStats call Pad.h's JustDown/JustUp inlines, not their bodies
// written out: the original's copies of LeftShoulder1Down to ButtonSquareJustDown are in Pad.cpp's run (53edb0-53ef20),
// and nothing in the exe calls them. Two ifs, not one ||: with || cl puts the shared return false between the tests
// and the last return, where the original has it at the end
bool CPad::GetLookLeft()
{
    if (DisablePlayerControls)
        return false;

    if (LeftShoulder2JustDown())
        return false;
    if (RightShoulder2JustUp())
        return false;

    return NewState.LeftShoulder2 && !NewState.RightShoulder2;
}

bool CPad::GetLookRight()
{
    if (DisablePlayerControls)
        return false;

    if (RightShoulder2JustDown())
        return false;
    if (LeftShoulder2JustUp())
        return false;

    return NewState.RightShoulder2 && !NewState.LeftShoulder2;
}

Int16 CPad::GetLookLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    return (NewState.RightShoulder2 - NewState.LeftShoulder2) / 2;
}

bool CPad::GetLookBehindForCar()
{
    if (DisablePlayerControls)
        return false;

    // the shoulder held, or just released (249578: the second test is LeftShoulder2JustUp's)
    bool bLeft = NewState.LeftShoulder2 || LeftShoulder2JustUp();
    bool bRight = NewState.RightShoulder2 || RightShoulder2JustUp();
    return bLeft && bRight;
}

Bool8 CPad::GetLookBehindForPed()
{
    if (DisablePlayerControls)
        return false;

    return NewState.ShockButtonR != 0;
}

Bool8 CPad::GetHorn()
{
    if (DisablePlayerControls)
        return false;

    // the modes in order on the PS2 (it compares 3, 2, 1, 0: 249650)
    switch (Mode)
    {
    case 0:
        return NewState.ShockButtonL != 0;
    case 1:
        return NewState.LeftShoulder1 != 0;
    case 2:
        return NewState.RightShoulder1 != 0;
    case 3:
        return NewState.ShockButtonL != 0;
    }
    return false;
}

bool CPad::HornJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
        return ShockButtonLJustDown();
    case 1:
        return LeftShoulder1JustDown();
    case 2:
        return RightShoulder1JustDown();
    case 3:
        return ShockButtonLJustDown();
    }
    return false;
}

Bool8 CPad::GetHydraulicJump()
{
    if (DisablePlayerControls)
        return false;

    return NewState.ShockButtonR != 0;
}

Int16 CPad::GetCarGunFired()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        if (NewState.ButtonCircle)
            return 1;
        if (!bDisablePlayerFireWeaponWithL1 && NewState.LeftShoulder1)
            return 2;
        break;
    case 3:
        if (NewState.RightShoulder1)
            return 1;
        break;
    }
    return 0;
}

Int16 CPad::CarGunJustDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        // the JustDown inlines: the PS2 works out each as a bool (2498f0)
        if (ButtonCircleJustDown())
            return 1;
        if (!bDisablePlayerFireWeaponWithL1 && LeftShoulder1JustDown())
            return 2;
        break;
    case 3:
        if (RightShoulder1JustDown())
            return 1;
        break;
    }
    return 0;
}

Int16 CPad::GetHandBrake()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 1:
        return NewState.RightShoulder1;
    case 2:
        return NewState.ButtonTriangle;
    case 3:
        return NewState.LeftShoulder1;
    }
    return 0;
}

// The PS2 shares mode 2's return with mode 0's (its compares run 3, 1, 2, 0: 0x249A38) and clamps with MAX (0x249A84)
Int16 CPad::GetBrake()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 2:
        return NewState.ButtonSquare;
    case 1:
        return NewState.ButtonSquare;
    case 3:
        return MAX(0, NewState.RightStickY * 2);
    }
    return 0;
}

Bool8 CPad::GetExitVehicle()
{
    if (DisablePlayerControls)
        return false;
    // the PS2's: not the frame the front end is left
    if (JustOutOfFrontEnd)
        return false;
    if (bDisablePlayerEnterCar)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.ButtonTriangle != 0;
    case 2:
        return NewState.LeftShoulder1 != 0;
    }
    return false;
}

bool CPad::ExitVehicleJustDown()
{
    // the PS2's also waits for JustOutOfFrontEnd (249b80)
    if (DisablePlayerControls)
        return false;
    if (JustOutOfFrontEnd)
        return false;
    if (bDisablePlayerEnterCar)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.ButtonTriangle && !OldState.ButtonTriangle;
    case 2:
        return LeftShoulder1JustDown();
    }
    return false;
}

Int32 CPad::GetWeapon(CPlayerPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    if (bDisablePlayerFireWeapon)
        return 0;

    // Accepted as the original's: class P1, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2194). This computation is
    // PC-only: Android's and libGTASA's GetWeapon(CPed *, bool bShoulderPossible) is the touch revision, which takes
    // the flag from its caller, and its DWARF has no local or inlined test for it (solo18). The if chain is plain C;
    // WeaponJustDown's single test gives this function's bytes too, but ResetAverageWeapon inlines GetWeapon(NULL) only
    // with the chain: each `||` of a test on the constant argument costs the inliner 4 (early 79 with the single test,
    // 71 so, against inlT 74), and every other form measured (#2194) stays at 75 or more or changes GetWeapon
    bool bShoulderPossible = false;
    if (pPed)
    {
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            bShoulderPossible = true;
        else if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
                 pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            bShoulderPossible = true;
        else if (pPed->m_pAttachToEntity)
            bShoulderPossible = true;
    }

    if (bDisablePlayerFireWeaponWithL1)
        bShoulderPossible = false;

    Int32 Fire = 0;

    switch (Mode)
    {
    case 0:
    case 1:
        Fire = NewState.ButtonCircle;
        if (bShoulderPossible)
            Fire += NewState.LeftShoulder1;
        break;
    case 2:
        Fire = NewState.ButtonCross;
        break;
    case 3:
        Fire = NewState.RightShoulder1;
        break;
    }

    return Fire;
}

bool CPad::WeaponJustDown(CPlayerPed *pPed)
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerFireWeapon)
        return false;

    bool bShoulderPossible = false;
    if (pPed)
    {
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            bShoulderPossible = true;
        else if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
                 pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            bShoulderPossible = true;
        else if (pPed->m_pAttachToEntity)
            bShoulderPossible = true;
    }

    if (bDisablePlayerFireWeaponWithL1)
        bShoulderPossible = false;

    switch (Mode)
    {
    case 0:
    case 1:
        return ButtonCircleJustDown() || (bShoulderPossible && LeftShoulder1JustDown());
    case 2:
        return ButtonCrossJustDown();
    case 3:
        return RightShoulder1JustDown();
    }

    return false;
}

Int8 CPad::GetMeleeAttack(bool bAllAttacks)
{
    if (DisablePlayerControls)
        return PAD_MELEE_ATTACK_NONE;

    if (NewState.ButtonCircle)
        return PAD_MELEE_ATTACK_CIRCLE;

    if (bAllAttacks)
    {
        if (NewState.ButtonCross)
            return PAD_MELEE_ATTACK_CROSS;
        if (NewState.ButtonSquare)
            return PAD_MELEE_ATTACK_SQUARE;
        if (NewState.ButtonTriangle)
            return PAD_MELEE_ATTACK_TRIANGLE;
    }
    return PAD_MELEE_ATTACK_NONE;
}

// The original calls ButtonTriangleJustDown (53ef40) for the last test, and inlines the others
Int8 CPad::MeleeAttackJustDown(bool bAllAttacks)
{
    if (DisablePlayerControls)
        return PAD_MELEE_ATTACK_NONE;

    if (ButtonCircleJustDown())
        return PAD_MELEE_ATTACK_CIRCLE;

    if (bAllAttacks)
    {
        if (ButtonCrossJustDown())
            return PAD_MELEE_ATTACK_CROSS;
        if (NewState.ButtonSquare)
            return PAD_MELEE_ATTACK_SQUARE;
        if (ButtonTriangleJustDown())
            return PAD_MELEE_ATTACK_TRIANGLE;
    }
    return PAD_MELEE_ATTACK_NONE;
}

Int16 CPad::GetAccelerate()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
    case 0:
    case 2:
        return NewState.ButtonCross;
    case 1:
        return NewState.ButtonCross;
    case 3:
        return MAX(0, -NewState.RightStickY * 2);
    }
    return 0;
}

bool CPad::GetAccelerateJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 2:
        return NewState.ButtonCross && !OldState.ButtonCross;
    case 1:
        return ButtonCrossJustDown();
    case 3:
        return RightStickJustMoved();
    }
    return false;
}

// this, CycleCameraModeDownJustDown and the conversation and group-control JustDowns call Pad.h's DPad*JustDown, not
// their bodies written out: the original's copies of DPadUp/Down/LeftJustDown are in Pad.cpp's run (53ee60-53eee0),
// and no object before it has them (#3751)
bool CPad::CycleCameraModeUpJustDown()
{
    switch (Mode)
    {
    case 0:
    case 2:
    case 3:
        return SelectJustDown();
    case 1:
        return DPadUpJustDown();
    }
    return false;
}

bool CPad::CycleCameraModeDownJustDown()
{
    // the PS2 compares 1, 3, 2, 0 (CycleCameraModeJustDown's inlined copy, 0x24A418): from the last case up
    switch (Mode)
    {
    case 0:
    case 2:
    case 3:
        return false;
    case 1:
        return DPadDownJustDown();
    }
    return false;
}

bool CPad::CycleCameraModeJustDown()
{
    return CycleCameraModeUpJustDown() || CycleCameraModeDownJustDown();
}

bool CPad::NextStationJustUp()
{
    if (DisablePlayerControls)
        return false;

    return DPadUpJustUp();
}

bool CPad::LastStationJustUp()
{
    if (DisablePlayerControls)
        return false;

    return DPadDownJustUp();
}

bool CPad::CycleWeaponLeftJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerCycleWeapon)
        return false;

    return LeftShoulder2JustDown();
}

bool CPad::CycleWeaponRightJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerCycleWeapon)
        return false;

    return NewState.RightShoulder2 && !OldState.RightShoulder2;
}

Bool8 CPad::GetTarget()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightShoulder1 != 0;
    case 3:
        return NewState.LeftShoulder1 != 0;
    }
    return false;
}

bool CPad::TargetJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 2:
        return NewState.RightShoulder1 && !OldState.RightShoulder1;
    case 3:
        return NewState.LeftShoulder1 && !OldState.LeftShoulder1;
    }
    return false;
}

Bool8 CPad::GetDuck()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerDuck)
        return false;

    return NewState.ShockButtonL != 0;
}

bool CPad::DuckJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerDuck)
        return false;

    return NewState.ShockButtonL && !OldState.ShockButtonL;
}

Bool8 CPad::GetJump()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerJump)
        return false;

    return NewState.ButtonSquare != 0;
}

bool CPad::JumpJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerJump)
        return false;

    return ButtonSquareJustDown();
}

Bool8 CPad::GetSprint()
{
    if (DisablePlayerControls)
        return false;

    // one return for modes 0, 1 and 3 on the PS2 (it compares 2, 3, 1, 0: 24a830)
    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.ButtonCross != 0;
    case 2:
        return NewState.ButtonCircle != 0;
    }
    return false;
}

bool CPad::SprintJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.ButtonCross && !OldState.ButtonCross;
    case 2:
        return NewState.ButtonCircle && !OldState.ButtonCircle;
    }
    return false;
}

bool CPad::ShiftTargetLeftJustDown()
{
    if (DisablePlayerControls)
        return false;

    return LeftShoulder2JustDown();
}

bool CPad::ShiftTargetRightJustDown()
{
    if (DisablePlayerControls)
        return false;

    return NewState.RightShoulder2 && !OldState.RightShoulder2;
}

Int16 CPad::GetDisplayVitalStats(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    if (bDisablePlayerDisplayVitalStats)
        return 0;

    // the PS2's: a test of its own for each task, and a switch on the mode tested 2, 3, 1, 0 (24aa58)
    bool bHasGun = false;
    if (pPed)
    {
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            bHasGun = true;
        else if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
                 pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            bHasGun = true;
    }

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
    case 2:
        if (!bHasGun)
            return LeftShoulder1Down();
        break;
    }

    return 0;
}

bool CPad::GetAnaloguePadUp()
{
    static Int16 oldfStickY = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickY;
    if (Stick < -PAD_ANALOGUE_PAD_PRESS && oldfStickY >= -PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickY = Stick;
        return true;
    }
    oldfStickY = Stick;
    return false;
}

bool CPad::GetAnaloguePadDown()
{
    static Int16 oldfStickY = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickY;
    if (Stick > PAD_ANALOGUE_PAD_PRESS && oldfStickY <= PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickY = Stick;
        return true;
    }
    oldfStickY = Stick;
    return false;
}

bool CPad::GetAnaloguePadLeft()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick < -PAD_ANALOGUE_PAD_PRESS && oldfStickX >= -PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::GetAnaloguePadRight()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick > PAD_ANALOGUE_PAD_PRESS && oldfStickX <= PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::GetAnaloguePadLeftJustUp()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick == 0 && oldfStickX < 0)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::GetAnaloguePadRightJustUp()
{
    static Int16 oldfStickX = 0;

    Int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick == 0 && oldfStickX > 0)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::CollectPickupJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
        return NewState.LeftShoulder1 && !OldState.LeftShoulder1;
    case 2:
        return NewState.ButtonTriangle && !OldState.ButtonTriangle;
    case 3:
        return NewState.ButtonCircle && !OldState.ButtonCircle;
    }
    return false;
}

Bool8 CPad::GetForceCameraBehindPlayer()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
        return NewState.LeftShoulder1 != 0;
    case 2:
        return NewState.ButtonTriangle != 0;
    case 3:
        return NewState.ButtonCircle != 0;
    }
    return false;
}

Bool8 CPad::SniperZoomIn()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.LeftShoulder2 || NewState.ButtonSquare;
    case 2:
        return NewState.ButtonTriangle != 0;
    }
    return false;
}

Bool8 CPad::SniperZoomOut()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
    case 0:
    case 1:
    case 3:
        return NewState.RightShoulder2 || NewState.ButtonCross;
    case 2:
        return NewState.ButtonSquare != 0;
    }
    return false;
}

// not in Android's source: from this binary
Int16 CPad::SniperModeLookLeftRight(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 Stick, OtherStick;
    if (bSniperAimWithRightStick)
    {
        Stick = NewState.RightStickX;
        OtherStick = NewState.LeftStickX;
    }
    else
    {
        Stick = NewState.LeftStickX;
        OtherStick = NewState.RightStickX;
    }

    // the PS2's has no mouse, and takes the stick as it is (no dead zone)
    if (bSniperAllowMovement)
    {
        if (pPed && pPed->m_pAttachToEntity)
        {
            if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                Stick = OtherStick;
        }
    }
    else
    {
        if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
            Stick = OtherStick;
    }

    return Stick;
}

Int16 CPad::SniperModeLookUpDown(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 Stick, OtherStick;
    if (bSniperAimWithRightStick)
    {
        Stick = NewState.RightStickY;
        OtherStick = NewState.LeftStickY;
    }
    else
    {
        Stick = NewState.LeftStickY;
        OtherStick = NewState.RightStickY;
    }

    // the PS2's has no mouse, and takes the stick as it is (no dead zone)
    if (bSniperAllowMovement)
    {
        if (pPed && pPed->m_pAttachToEntity)
        {
            if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                Stick = OtherStick;
        }
    }
    else
    {
        if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
            Stick = OtherStick;
    }

    if (bInvertLook4Pad)
        Stick = -Stick;

    return Stick;
}

// not in Android's source: from this binary. The stick the ped walks with while aiming in first person, the one
// SniperModeLookLeftRight doesn't look with, when he may move and isn't attached to anything (the PS2 has no mouse
// test here or in AimWeaponLeftRight/UpDown: 24b0b8, 24b478)
Int16 CPad::SniperModeMoveLeftRight(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    Int16 Stick = 0;
    if (bSniperAllowMovement)
    {
        if (pPed && pPed->m_pAttachToEntity)
            Stick = 0;
        else if (bSniperAimWithRightStick)
            Stick = NewState.LeftStickX;
        else
            Stick = NewState.RightStickX;
    }
    return Stick;
}

// as SniperModeMoveLeftRight, for SniperModeLookUpDown's axis
Int16 CPad::SniperModeMoveUpDown(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;
    Int16 Stick = 0;
    if (bSniperAllowMovement)
    {
        if (pPed && pPed->m_pAttachToEntity)
            Stick = 0;
        else if (bSniperAimWithRightStick)
            Stick = NewState.LeftStickY;
        else
            Stick = NewState.RightStickY;
    }
    return Stick;
}

Int16 CPad::LookAroundLeftRight()
{
    float StickX = Pads[0].GetRightStickX();

    if (ABS(StickX) > 100.0f && !GetLookBehindForPed())
    {
        // the PS2's adds -50 and divides by 2 (0x24B180)
        if (StickX > 0.0f)
            return (Int16)(StickX - 100.0f + 50.0f);
        return (Int16)(StickX + 100.0f + -50.0f);
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() && ABS(StickX) > 50.0f)
    {
        if (StickX > 0.0f)
            return (Int16)((StickX - 50.0f) / 2.0f);
        return (Int16)((StickX + 50.0f) / 2.0f);
    }

    return 0;
}

Int16 CPad::LookAroundUpDown()
{
    Int16 StickY = Pads[0].GetRightStickY();

    if (bInvertLook4Pad)
        StickY = -StickY;

    if (ABS(StickY) > 100 && !GetLookBehindForPed())
    {
        if (StickY > 0)
            return StickY - 50;
        return StickY + 50;
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() && ABS(StickY) > 50)
    {
        if (StickY > 0)
            return (Int16)((StickY - 50) / 2.0f);  // a division on the PS2 (0x24B320)
        return (Int16)((StickY + 50) / 2.0f);
    }

    return 0;
}

Int16 CPad::AimWeaponLeftRight(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 RightStick = NewState.RightStickX;
    Int16 LeftStick = NewState.LeftStickX;

    if (pPed &&
        (pPed->m_pAttachToEntity ||
         (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)))
    {
        float fLeft = CMaths::Abs((float)LeftStick);
        float fRight = CMaths::Abs((float)RightStick);
        if (fLeft > fRight)
            RightStick = LeftStick;
    }

    return RightStick;
}

Int16 CPad::AimWeaponUpDown(CPed *pPed)
{
    if (DisablePlayerControls)
        return 0;

    Int16 RightStick = NewState.RightStickY;
    Int16 LeftStick = NewState.LeftStickY;

    if (pPed &&
        (pPed->m_pAttachToEntity ||
         (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)))
    {
        float fLeft = CMaths::Abs((float)LeftStick);
        float fRight = CMaths::Abs((float)RightStick);
        if (fLeft > fRight)
            RightStick = LeftStick;
    }

    if (bInvertLook4Pad)
        RightStick = -RightStick;

    return RightStick;
}

bool8 CPad::GetConversationYes()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadRight != 0;
}

bool8 CPad::GetConversationNo()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadLeft != 0;
}

bool8 CPad::GetGroupControlForward()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadUp != 0;
}

bool8 CPad::GetGroupControlBack()
{
    if (DisablePlayerControls)
        return false;

    return NewState.DPadDown != 0;
}

bool CPad::ConversationYesJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadRightJustDown();
}

bool CPad::ConversationNoJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadLeftJustDown();
}

bool CPad::GroupControlForwardJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadUpJustDown();
}

bool CPad::GroupControlBackJustDown()
{
    if (DisablePlayerControls)
        return false;

    return DPadDownJustDown();
}

// not in Android's source: from this binary, the bytes of GetWeapon(NULL) inlined, which GetWeapon's if chain gives
void CPad::ResetAverageWeapon()
{
    AverageWeapon = GetWeapon(NULL);
    AverageEntries = 1;
}

Int32 CPad::GetAverageWeapon()
{
    return AverageWeapon / AverageEntries;
}

void LittleTest()
{
    static UInt32 Cunt;
    Cunt++;
}

// Android's is empty: PC's types into pString from the keyboard, and gives NULL once Enter, up or down is pressed
char *CPad::EditString(char *pString, Int32 MaxStringLength)
{
    Int32 Length = (Int32)strlen(pString);
    // the letters and digits (26 and 10 from 'A', 'a' and '0')
    for (Int32 C = 0; C < 26; C++)
    {
        if (NewKeyState.kAscii['A' + C] && !OldKeyState.kAscii['A' + C] && Length < MaxStringLength - 1)
        {
            pString[Length] = 'A' + C;
            pString[++Length] = '\0';
        }
        if (NewKeyState.kAscii['a' + C] && !OldKeyState.kAscii['a' + C] && Length < MaxStringLength - 1)
        {
            pString[Length] = 'a' + C;
            pString[++Length] = '\0';
        }
    }
    for (Int32 C = 0; C < 10; C++)
    {
        if (NewKeyState.kAscii['0' + C] && !OldKeyState.kAscii['0' + C] && Length < MaxStringLength - 1)
        {
            pString[Length] = '0' + C;
            pString[++Length] = '\0';
        }
    }
    if (NewKeyState.kAscii[' '] && !OldKeyState.kAscii[' '] && Length < MaxStringLength - 1)
    {
        pString[Length] = ' ';
        pString[++Length] = '\0';
    }
    if ((NewKeyState.kDEL && !OldKeyState.kDEL) || (NewKeyState.kBACKSP && !OldKeyState.kBACKSP))
    {
        if (Length > 0)
            pString[Length - 1] = '\0';
    }
    if ((NewKeyState.kENTER && !OldKeyState.kENTER) || (NewKeyState.kUP && !OldKeyState.kUP) ||
        (NewKeyState.kDOWN && !OldKeyState.kDOWN))
        return NULL;
    return pString;
}

RwInt32 *CPad::EditCodesForControls(RwInt32 *pRwKeyCode, Int32 MaxCodeLength)
{
    Int32 Key;
    *pRwKeyCode = rsNULL;

    for (Key = 0; Key < 255; Key++)
    {
        // RV: libGTASA inlines GetKeyJustDown here (inlined call at line 4469; Android's
        // `GetPad(0)->GetKeyJustDown(Key)`), but GetKeyJustDown(char) truncates the int counter (cl gives a movzx per
        // key), where PC indexes the key states with the int itself (Android's form: 0x5ee bytes against 0x5d0)
        if (NewKeyState.kAscii[Key] && !OldKeyState.kAscii[Key])
            *pRwKeyCode = Key;
    }

    int FunctionKeyCheck;
    for (FunctionKeyCheck = 0; FunctionKeyCheck < PAD_NUM_FUNCTION_KEYS; FunctionKeyCheck++)
    {
        // the test written out as the ascii keys' is above, where Android's calls GetPad(0)->GetFunctionKeyJustDown:
        // the original has no copy of that inline (#3901)
        if (NewKeyState.kFunc[FunctionKeyCheck] && !OldKeyState.kFunc[FunctionKeyCheck])
            *pRwKeyCode = rsF1 + FunctionKeyCheck;
    }

    if (NewKeyState.kESC && !OldKeyState.kESC)
        *pRwKeyCode = rsESC;
    if (NewKeyState.kINS && !OldKeyState.kINS)
        *pRwKeyCode = rsINS;
    if (NewKeyState.kDEL && !OldKeyState.kDEL)
        *pRwKeyCode = rsDEL;
    if (NewKeyState.kHOME && !OldKeyState.kHOME)
        *pRwKeyCode = rsHOME;
    if (NewKeyState.kEND && !OldKeyState.kEND)
        *pRwKeyCode = rsEND;
    if (NewKeyState.kPGUP && !OldKeyState.kPGUP)
        *pRwKeyCode = rsPGUP;
    if (NewKeyState.kPGDN && !OldKeyState.kPGDN)
        *pRwKeyCode = rsPGDN;
    if (NewKeyState.kUP && !OldKeyState.kUP)
        *pRwKeyCode = rsUP;
    if (NewKeyState.kDOWN && !OldKeyState.kDOWN)
        *pRwKeyCode = rsDOWN;
    if (NewKeyState.kLEFT && !OldKeyState.kLEFT)
        *pRwKeyCode = rsLEFT;
    if (NewKeyState.kRIGHT && !OldKeyState.kRIGHT)
        *pRwKeyCode = rsRIGHT;
    if (NewKeyState.kSCROLL_LOCK && !OldKeyState.kSCROLL_LOCK)
        *pRwKeyCode = rsSCROLL_LOCK;
    if (NewKeyState.kPAUSE_BREAK && !OldKeyState.kPAUSE_BREAK)
        *pRwKeyCode = rsPAUSE_BREAK;
    if (NewKeyState.kNUMPAD_NUMLOCK && !OldKeyState.kNUMPAD_NUMLOCK)
        *pRwKeyCode = rsNUMLOCK;
    if (NewKeyState.kNUMPAD_DIVIDE && !OldKeyState.kNUMPAD_DIVIDE)
        *pRwKeyCode = rsNUMPAD_FRW_SLASH;
    if (NewKeyState.kNUMPAD_TIMES && !OldKeyState.kNUMPAD_TIMES)
        *pRwKeyCode = rsNUMPAD_STAR;
    if (NewKeyState.kNUMPAD_MINUS && !OldKeyState.kNUMPAD_MINUS)
        *pRwKeyCode = rsNUMPAD_MINUS;
    if (NewKeyState.kNUMPAD_PLUS && !OldKeyState.kNUMPAD_PLUS)
        *pRwKeyCode = rsNUMPAD_PLUS_SIGN;
    if (NewKeyState.kNUMPAD_ENTER && !OldKeyState.kNUMPAD_ENTER)
        *pRwKeyCode = rsNUMPAD_ENTER;
    if (NewKeyState.kNUMPAD_DOT && !OldKeyState.kNUMPAD_DOT)
        *pRwKeyCode = rsNUMPAD_DOT;
    if (NewKeyState.kNUMPAD_ONE && !OldKeyState.kNUMPAD_ONE)
        *pRwKeyCode = rsNUMPAD_ONE;
    if (NewKeyState.kNUMPAD_TWO && !OldKeyState.kNUMPAD_TWO)
        *pRwKeyCode = rsNUMPAD_TWO;
    if (NewKeyState.kNUMPAD_THREE && !OldKeyState.kNUMPAD_THREE)
        *pRwKeyCode = rsNUMPAD_THREE;
    if (NewKeyState.kNUMPAD_FOUR && !OldKeyState.kNUMPAD_FOUR)
        *pRwKeyCode = rsNUMPAD_FOUR;
    if (NewKeyState.kNUMPAD_FIVE && !OldKeyState.kNUMPAD_FIVE)
        *pRwKeyCode = rsNUMPAD_FIVE;
    if (NewKeyState.kNUMPAD_SIX && !OldKeyState.kNUMPAD_SIX)
        *pRwKeyCode = rsNUMPAD_SIX;
    if (NewKeyState.kNUMPAD_SEVEN && !OldKeyState.kNUMPAD_SEVEN)
        *pRwKeyCode = rsNUMPAD_SEVEN;
    if (NewKeyState.kNUMPAD_EIGHT && !OldKeyState.kNUMPAD_EIGHT)
        *pRwKeyCode = rsNUMPAD_EIGHT;
    if (NewKeyState.kNUMPAD_NINE && !OldKeyState.kNUMPAD_NINE)
        *pRwKeyCode = rsNUMPAD_NINE;
    if (NewKeyState.kNUMPAD_ZERO && !OldKeyState.kNUMPAD_ZERO)
        *pRwKeyCode = rsNUMPAD_ZERO;
    if (NewKeyState.kBACKSP && !OldKeyState.kBACKSP)
        *pRwKeyCode = rsBACKSP;
    if (NewKeyState.kTAB && !OldKeyState.kTAB)
        *pRwKeyCode = rsTAB;
    if (NewKeyState.kCAPSLK && !OldKeyState.kCAPSLK)
        *pRwKeyCode = rsCAPSLK;
    if (NewKeyState.kENTER && !OldKeyState.kENTER)
        *pRwKeyCode = rsENTER;
    if (NewKeyState.kLSHIFT && !OldKeyState.kLSHIFT)
        *pRwKeyCode = rsLSHIFT;
    if (NewKeyState.k98_SHIFT && !OldKeyState.k98_SHIFT)
        *pRwKeyCode = rsSHIFT;
    if (NewKeyState.kRSHIFT && !OldKeyState.kRSHIFT)
        *pRwKeyCode = rsRSHIFT;
    if (NewKeyState.kLCTRL && !OldKeyState.kLCTRL)
        *pRwKeyCode = rsLCTRL;
    if (NewKeyState.kRCTRL && !OldKeyState.kRCTRL)
        *pRwKeyCode = rsRCTRL;
    if (NewKeyState.kLALT && !OldKeyState.kLALT)
        *pRwKeyCode = rsLALT;
    if (NewKeyState.kRALT && !OldKeyState.kRALT)
        *pRwKeyCode = rsRALT;
    if (NewKeyState.kLEFT_WINDOW_KEY && !OldKeyState.kLEFT_WINDOW_KEY)
        *pRwKeyCode = rsLEFT_WINDOW_KEY;
    if (NewKeyState.kRIGHT_WINDOW_KEY && !OldKeyState.kRIGHT_WINDOW_KEY)
        *pRwKeyCode = rsRIGHT_WINDOW_KEY;
    if (NewKeyState.kWINDOW_RIGHT_CLICK_KEY && !OldKeyState.kWINDOW_RIGHT_CLICK_KEY)
        *pRwKeyCode = rsRIGHT_CLICK_MENU;

    return pRwKeyCode;
}

bool ReturnTrue() // real name unknown: named from what it does; nothing calls it (was sub_541A60)
{
    return true;
}

void CPad::Clear(bool bOkToClearTheDisableFlag, bool bReinit)
{
    // the PS2's clears its two controller states only (2476a0)
    NewState.Clear();
    OldState.Clear();

    if (bReinit)
        Phase = PAD_PHASE_START;

    ShakeFreq = 0;
    ShakeDur = 0;

    for (Int32 C = 0; C < PAD_DRUNK_BUFFER_SIZE; C++)
        SteeringLeftRightBuffer[C] = 0;
    DrunkDrivingBufferUsed = 0;

    // the PS2's test keeps only DisablePlayerControls, and clears the rest after it (24778c)
    if (bOkToClearTheDisableFlag)
        DisablePlayerControls = 0;

    JustOutOfFrontEnd = 0;
    bApplyBrakes = false;
    bDisablePlayerEnterCar = false;
    bDisablePlayerDuck = false;
    bDisablePlayerFireWeapon = false;
    bDisablePlayerFireWeaponWithL1 = false;
    bDisablePlayerCycleWeapon = false;
    bDisablePlayerJump = false;
    bDisablePlayerDisplayVitalStats = false;

    for (Int32 C = 0; C < PAD_HORN_HISTORY_SIZE; C++)
        field_111[C] = 0;
    field_116 = 0;

    // the PS2's calls SetInputOccured here (2477a0) and clears LastTimeTouched after it
    SetInputOccured();
    AverageWeapon = 0;
    AverageEntries = 0;
    LastTimeTouched = 0;
    NoShakeBeforeThis = 0;
    NoShakeFreq = 0;
}

void CPad::ClearMouseHistory()
{
    PCTempMouseControllerState.Clear();
    NewMouseControllerState.Clear();
    OldMouseControllerState.Clear();
}

// not in Android's source: from this binary
CPad::CPad()
{
    Clear(true, true);
}

// libpad's (the SDK's libpad.h)
extern "C" int scePadInit(int mode);
extern "C" int scePadPortOpen(int port, int slot, void *addr);

// Name invented (0x700A40): each port's libpad DMA buffer (scePadDmaBufferMax quadwords), 64-byte aligned. Not static:
// the asm defines it for now (see eecdstream_osw.cpp's)
UInt8 PadDmaBuffers[MAX_PADS][256] __attribute__((aligned(64)));

// The PS2's (0x2474D0) starts libpad and opens both ports first
void CPad::Initialise()
{
    scePadInit(0);
    scePadPortOpen(0, 0, PadDmaBuffers[0]);
    scePadPortOpen(1, 0, PadDmaBuffers[1]);

    for (Int32 C = 0; C < MAX_PADS; C++)
    {
        Pads[C].Clear(true, true);
        Pads[C].Mode = 0;
        bPadNotConnected[C] = false;
        bPadLost[C] = false;
    }

    SetMapPadOneToPadTwo(false);
    SetDebugCamPC(false);
}
