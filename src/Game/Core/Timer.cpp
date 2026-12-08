// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "Timer.h"
#include <windows.h>
#include "../Renderer/specialfx.h"
#include "../Maths/Maths.h"
#include "../skeleton/skeleton.h"

// The numbers left bare in this file (#4452) are the milliseconds a second (the performance counter's ticks a
// millisecond, the frame rate), as Android has them

struct TimerDefinition
{
    uint64 (*GetTime)();
    uint32 millisecondRatio;
};

bool8 CTimer::bSkipProcessThisFrame;
bool8 CTimer::bSlowMotionActive;
uint32 CTimer::m_snTimeInMilliseconds;
uint32 CTimer::m_snTimeInMillisecondsNonClipped;
uint32 CTimer::m_snTimeInMillisecondsPauseMode;
uint32 CTimer::m_snPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPPPPreviousTimeInMilliseconds;
uint32 CTimer::m_snPreviousTimeInMillisecondsNonClipped;
float CTimer::ms_fTimeScale;
float CTimer::ms_fSlowMotionScale;
float CTimer::ms_fTimeStep;
float CTimer::ms_fTimeStepNonClipped;
float CTimer::ms_fOldTimeStep;
float CTimer::game_FPS;
UInt32 CTimer::m_FrameCounter;
bool CTimer::m_UserPause;
bool CTimer::m_CodePause;
static uint32 gSuspendDepth;
static bool gTimerRunning;
static uint64 oldTimerValue;
static uint64 suspendTimerValue;
TimerDefinition timerDef;

uint64 GetPerformanceTime()
{
    LARGE_INTEGER counter;

    QueryPerformanceCounter(&counter);
    return counter.QuadPart;
}

uint64 GetMillisecondTime()
{
    return RsTimer();
}

void SetupPerformanceCounters()
{
}

void CTimer::Initialise()
{
    LARGE_INTEGER frequency;
    uint64 (*GetTime)();

    m_UserPause = false;
    m_CodePause = false;
    bSlowMotionActive = false;
    bSkipProcessThisFrame = false;
    m_snTimeInMillisecondsNonClipped = 1;
    m_snTimeInMillisecondsPauseMode = 1;
    m_snPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds =
        m_snPPPPreviousTimeInMilliseconds = 0;
    m_snPreviousTimeInMillisecondsNonClipped = 0;
    ms_fTimeStep = ms_fTimeScale = 1.0f;
    ms_fOldTimeStep = 1.0f;
    ms_fSlowMotionScale = -1.0f;
    m_snTimeInMilliseconds = 0;
    m_FrameCounter = 0;
    gSuspendDepth = 0;
    gTimerRunning = false;
    game_FPS = 0.0f;

    if (QueryPerformanceFrequency(&frequency))
    {
        GetTime = GetPerformanceTime;
        timerDef.millisecondRatio = frequency.LowPart / 1000;
    }
    else
    {
        GetTime = GetMillisecondTime;
        timerDef.millisecondRatio = 1;
    }

    timerDef.GetTime = GetTime;
    oldTimerValue = GetTime();
}

void CTimer::Shutdown()
{
    gTimerRunning = false;
}

void CTimer::Update()
{
    if (!timerDef.GetTime)
        return;

    gTimerRunning = true;
    game_FPS = 1000.0f / (m_snTimeInMillisecondsNonClipped - m_snPreviousTimeInMillisecondsNonClipped);

    m_snPPPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds;
    m_snPPPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds;
    m_snPPreviousTimeInMilliseconds = m_snPreviousTimeInMilliseconds;
    m_snPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    m_snPreviousTimeInMillisecondsNonClipped = m_snTimeInMillisecondsNonClipped;

    uint64 time = timerDef.GetTime();


    float timeElapsed;

    timeElapsed = (time - oldTimerValue);

    if (!m_UserPause && !m_CodePause)
        timeElapsed *= ms_fTimeScale;

    oldTimerValue = time;
    m_snTimeInMillisecondsPauseMode += (timeElapsed / timerDef.millisecondRatio);

    if (m_UserPause || m_CodePause)
        timeElapsed = 0.0f;

    UpdateVariables(timeElapsed);

    m_FrameCounter++;
}

// (solo38, 2026-11-14) Matches now Maths.h has CMaths::Min/Max as the original's if and else: the if form leaves
// Min's result one merged value, so cl doesn't thread the 3.0f arm past SetTimeStep's test as it did with the ternary,
// where this was a draft 34 bytes off. No `(float)` on millisecondsElapsed's line (solo40's column diff: the original
// has 7 characters fewer ahead of the divide), but the brackets stay: without them the divide comes after the
// conversion (6 bytes).
// (solo11, 2026-11-14) Written as the original's DWARF and line table have it: one local, millisecondsElapsed (370),
// no clipped local (the clamp is part of 377's `+=`, its conversion at the right-hand side's first column), and
// `SetTimeStep(CMaths::Min(...))` on 394 (Min and SetTimeStep are its two inlined calls). The clamp as MIN(300, x) gives
// the original's `jbe` (MIN(x, 300) gives `jb`), so no local is needed for it.
void CTimer::UpdateVariables(float timeElapsed)
{
    float millisecondsElapsed = (timeElapsed / timerDef.millisecondRatio);

    m_snTimeInMillisecondsNonClipped += millisecondsElapsed;
    ms_fTimeStepNonClipped = millisecondsElapsed / TIMER_MS_PER_STEP;

    m_snTimeInMilliseconds += MIN(TIMER_MAX_FRAME_MS, (uint32)millisecondsElapsed);

    if (ms_fTimeStepNonClipped < TIMER_MIN_TIME_STEP && !m_UserPause && !m_CodePause && !CSpecialFX::bSnapShotActive)
        ms_fTimeStepNonClipped = TIMER_MIN_TIME_STEP;

    ms_fOldTimeStep = ms_fTimeStep;
    SetTimeStep(CMaths::Min(ms_fTimeStepNonClipped, TIMER_MAX_TIME_STEP));
}

void CTimer::Suspend()
{
    if (gTimerRunning)
    {
        gSuspendDepth++;
        if (gSuspendDepth <= 1)
            suspendTimerValue = timerDef.GetTime();
    }
}

void CTimer::Resume()
{
    if (!gTimerRunning)
        return;

    gSuspendDepth--;
    if (gSuspendDepth != 0)
        return;

    // (rvs) libGTASA's rows: the decrement on its own line (414:15), the depth test's return at the closing brace
    // (421:1), `time` (DWARF 419, a uint64) set at 419:16/25 and `+= time - suspendTimerValue` at 420:16/24/26, all at
    // depth 1. An r15c splice of this text into Android's file gives those columns (the first test's one to the right:
    // `if(`) and libGTASA's bytes. Was an RV note (rvn), whose trial declared `time` a UInt32; as the DWARF's uint64 it
    // gives PC's bytes
    uint64 time = timerDef.GetTime();
    oldTimerValue += time - suspendTimerValue;
}

uint32 CTimer::GetCyclesPerMillisecond()
{
    return timerDef.millisecondRatio;
}

uint32 CTimer::GetCyclesPerFrame()
{
    return timerDef.millisecondRatio * TIMER_MS_PER_STEP;
}

uint32 CTimer::GetCurrentTimeInCycles()
{
    return (uint32)(GetPerformanceTime() - oldTimerValue);
}

void CTimer::Stop()
{
    m_snPreviousTimeInMilliseconds = m_snPPreviousTimeInMilliseconds = m_snPPPreviousTimeInMilliseconds =
        m_snPPPPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    gTimerRunning = false;
    m_snPreviousTimeInMillisecondsNonClipped = m_snTimeInMillisecondsNonClipped;
}

bool CTimer::GetIsSlowMotionActive()
{
    if (ms_fTimeScale < 1.0f)
        return true;
    return false;
}

void CTimer::StartUserPause()
{
    m_UserPause = true;
}

void CTimer::EndUserPause()
{
    m_UserPause = false;
}
