#include "loadingscreen.h"
#include "hud_colour.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup, before AudioEngine.h's handlingMgr.h constants (84f210)
#include "../Core/Camera.h"
#include "../Audio/AudioEngine.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../Renderer/font.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"

#include "../RwStuff/MemoryMgr.h"
#include "../Audio/PC/GameAudioEvents.h"

#include <stdio.h>
#include <stdlib.h>

// libkernl's (eekernel.h)
struct ThreadParam
{
    int status;
    void (*entry)(void *);
    void *stack;
    int stackSize;
    void *gpReg;
    int initPriority;
    int currentPriority;
    uint32 attr;
    uint32 option;
    int waitType;
    int waitId;
    int wakeupCount;
};
struct SemaParam
{
    int currentCount;
    int maxCount;
    int initCount;
    int numWaitThreads;
    uint32 attr;
    uint32 option;
};
#define INTC_VBLANK_S 2
extern "C" int CreateThread(struct ThreadParam *);
extern "C" int DeleteThread(int);
extern "C" int StartThread(int, void *arg);
extern "C" void ExitThread(void);
extern "C" int ChangeThreadPriority(int, int);
extern "C" int GetThreadId(void);
extern "C" int ReferThreadStatus(int, struct ThreadParam *);
extern "C" int CreateSema(struct SemaParam *);
extern "C" int DeleteSema(int);
extern "C" int SignalSema(int);
extern "C" int iSignalSema(int);
extern "C" int WaitSema(int);
extern "C" int AddIntcHandler(int, int (*)(int), int);
extern "C" int RemoveIntcHandler(int, int);
extern "C" int _gp;
// the RenderWare driver's: sets the function its DMA waits call (0x34F9E0; real name unknown)
extern "C" void func_0034F9E0(void (*)(int, int));
// RpWorld's: the camera's world (0x38B2D8; real name unknown)
extern "C" void *func_0038B2D8(RwCamera *);

// The numbers left bare in this file (#4452) are Android's literals too: percentages out of 100.0f, alpha out of 255
// (the fades and the loading tune's volume follow it), seconds as RsTimer's milliseconds / 1000.0f, the white
// rectangle's 5 pixels past each screen edge, and the message and texture name buffers' sizes; loadingscreen.h names
// the screen's own values (LOADING_*, NUM_*_SPLASHES)

CSprite2d CLoadingScreen::m_aSplashes[NUM_LOADING_SPLASHES];
float CLoadingScreen::m_timeSinceLastScreen;
bool CLoadingScreen::m_bReadyToDelete;
volatile bool CLoadingScreen::m_bSignalDelete;
float CLoadingScreen::m_TimeBarAppeared;
float CLoadingScreen::m_TimeStartedLoading;
float CLoadingScreen::m_PercentLoaded;
float CLoadingScreen::m_PauseTime;
float CLoadingScreen::m_ClockTimeOnPause;
float CLoadingScreen::m_StartFadeTime;
uint8 CLoadingScreen::m_FadeAlpha;
bool CLoadingScreen::m_bFadeOutCurrSplashToBlack;
bool CLoadingScreen::m_bFadeInNextSplashFromBlack;
bool CLoadingScreen::m_bLegalScreen;
bool CLoadingScreen::m_bFading;
volatile bool CLoadingScreen::m_bForceShutdown;
// The labels have m_bPaused and m_bWantToPause the other way round. Android's declaration order and what Continue does
// with the two say it's these.
volatile bool CLoadingScreen::m_bPaused;
volatile bool CLoadingScreen::m_bWantToPause;
volatile bool CLoadingScreen::m_bActive;
char CLoadingScreen::m_LoadingGxtMsg1[80];
char CLoadingScreen::m_LoadingGxtMsg2[80];
char CLoadingScreen::m_PopUpMessage[16];
int32 CLoadingScreen::m_currDisplayedSplash = -1;
int CLoadingScreen::m_numChunksLoaded = -1;
int CLoadingScreen::m_chunkBarAppeared = -1;
uint8 *CLoadingScreen::m_pThreadStack;
int32 CLoadingScreen::m_MainThreadId = -1;
int32 CLoadingScreen::m_ThreadId = -1;
int32 CLoadingScreen::m_VBlankHandlerId = -1;
int32 CLoadingScreen::m_VBlankSema = -1;
int32 CLoadingScreen::m_PauseSema = -1;
int32 CLoadingScreen::m_FinishedSema = -1;
float CLoadingScreen::m_BarHiddenTime;

// The PS2's stops the loading screen's thread and frees what Init made for it (0x5926D0)
void CLoadingScreen::Shutdown(bool bForce)
{
    if (m_bActive)
    {
        m_bActive = false;
        m_bSignalDelete = true;
        m_bForceShutdown = bForce;
        WaitSema(m_FinishedSema);
        DeleteThread(m_ThreadId);
        m_ThreadId = -1;
        RemoveIntcHandler(INTC_VBLANK_S, m_VBlankHandlerId);
        func_0034F9E0(NULL);
        CMemoryMgr::ReleaseScratchPad();
        DeleteSema(m_VBlankSema);
        m_VBlankSema = -1;
        DeleteSema(m_FinishedSema);
        m_FinishedSema = -1;
        CMemoryMgr::FreeAlign(m_pThreadStack);
        m_pThreadStack = NULL;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_STOP, 0.0f, 1.0f);
        AudioEngine.InitialisePostLoading();

        for (int32 i = 0; i < NUM_LOADING_SPLASHES; i++)
        {
            if (m_aSplashes[i].mpTexture)
                m_aSplashes[i].Delete();
        }
    }
}

// libGTASA's DWARF defines NewChunkLoaded at :324, between Shutdown (:202) and RenderSplash (:371), and Android's file
// has it there too. It calls GetClockTime, DoPCScreenChange and DisplayPCScreen ahead of their definitions, so cl holds
// it to the end of the file's functions, the original's 590d00. Its IL ahead of RenderSplash also lets RenderSplash
// come out right after Shutdown (58ff60) instead of waiting on the precompiled CRect constructor
void CLoadingScreen::NewChunkLoaded()
{
    if (!m_bActive)
        return;

    m_numChunksLoaded++;

    if (m_chunkBarAppeared != -1)
        m_PercentLoaded = (m_numChunksLoaded - m_chunkBarAppeared) * 100.0f / (LOADING_NUM_CHUNKS - m_chunkBarAppeared);

    float time = GetClockTime(true);
    float timeSince = time - m_timeSinceLastScreen;

    if (m_numChunksLoaded == LOADING_NUM_CHUNKS)
    {
        DoPCScreenChange(true);
        return;
    }

    if ((m_currDisplayedSplash == 0 && timeSince >= LOADING_FIRST_SPLASH_TIME) || (m_currDisplayedSplash != 0 && timeSince >= LOADING_SPLASH_TIME))
    {
        DoPCScreenChange(false);
        m_timeSinceLastScreen = time;

        if (m_chunkBarAppeared == -1)
            m_chunkBarAppeared = m_numChunksLoaded;
    }
    else
    {
        DisplayPCScreen();
    }
}

// The PS2's draws the splashes on the screen, no further, and fades the current one in (0x5928A0)
void CLoadingScreen::RenderSplash()
{
    CSprite2d::InitPerFrame();

    CRect ScreenRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT);
    CRGBA ScreenColor(255, 255, 255, 255);

    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    if (!m_bFading)
    {
        if (m_bReadyToDelete)
            return;
        m_aSplashes[m_currDisplayedSplash].Draw(ScreenRect, ScreenColor);
        return;
    }

    if (m_bFadeOutCurrSplashToBlack)
        ScreenColor.alpha = 255 - m_FadeAlpha;
    else
        ScreenColor.alpha = m_FadeAlpha;
    m_aSplashes[m_currDisplayedSplash].Draw(ScreenRect, ScreenColor);

    if (m_bFadeInNextSplashFromBlack || m_bFadeOutCurrSplashToBlack)
    {
        ScreenColor.blue = 0;
        ScreenColor.green = 0;
        ScreenColor.red = 0;
        if (m_bFadeInNextSplashFromBlack)
            ScreenColor.alpha = 255 - m_FadeAlpha;
        else
            ScreenColor.alpha = m_FadeAlpha;
        CSprite2d::DrawRect(ScreenRect, ScreenColor);
    }
    else
    {
        ScreenColor.alpha = 255 - m_FadeAlpha;
        m_aSplashes[m_currDisplayedSplash - 1].Draw(ScreenRect, ScreenColor);
    }
}

// The PS2's (0x592C20) has no PC splashes to pick (nvidia, eax, the PC title): its first is loadscuk, and it frees the
// txd once the textures are set
void CLoadingScreen::LoadSplashes()
{
    uint8 splashOrder[NUM_LOADSCS_SPLASHES];
    uint8 choices[NUM_LOADSCS_SPLASHES];
    int32 i, j;
    int32 lastChoice = NUM_LOADSCS_SPLASHES;  // set first on the PS2 (0x592C38)
    int32 choice;
    char texName[20];
    int32 txdId;

    CFileMgr::SetDir("MODELS\\TXD\\");

    txdId = CTxdStore::AddTxdSlot("loadsuk");  // the PS2's txd (0x668DB0, 0x64A570)
    CTxdStore::LoadTxd(txdId, "loadsuk.txd");

    CTxdStore::AddRef(txdId);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(txdId);

    for (i = 0; i < NUM_LOADSCS_SPLASHES; i++)
        choices[i] = i;

    // (the PC seeds rand from QueryPerformanceCounter here: no PS2 counterpart found, the PS2 loading screen differs)

    // the count of choices left, where PC's has the last one's index (0x592D1C)
    for (i = 0; i < NUM_LOADSCS_SPLASHES; lastChoice--, i++)
    {
        if (i == 0)
            choice = 0;
        else
            choice = CGeneral::GetRandomNumberInRange(0, lastChoice);

        splashOrder[i] = choices[choice];
        for (j = choice; j < lastChoice - 1; j++)
            choices[j] = choices[j + 1];
    }

    splashOrder[NUM_LOADSCS_SPLASHES - 1] = choices[0];

    for (i = 0; i < NUM_LOADING_SPLASHES; i++)
    {
        if (i == 0)
            sprintf(texName, "loadscuk");
        else
            sprintf(texName, "loadsc%d", splashOrder[i]);

        m_aSplashes[i].SetTexture(texName);
    }

    CTxdStore::PopCurrentTxd();
    CTxdStore::RemoveTxd(txdId);
    CTxdStore::RemoveTxdSlot(txdId);

    CFileMgr::SetDir("");
}

void CLoadingScreen::DisplayMessage(const char *pMsg)
{
    strcpy(m_PopUpMessage, pMsg);
}

void CLoadingScreen::SetLoadingBarMsg(const char *pMsg, const char *pMsg2)
{
    if (pMsg)
        AsciiToGxtChar(pMsg, m_LoadingGxtMsg1);
    else
        m_LoadingGxtMsg1[0] = 0;

    if (pMsg2)
        AsciiToGxtChar(pMsg2, m_LoadingGxtMsg2);
    else
        m_LoadingGxtMsg2[0] = 0;
}

extern "C" uint64 GetTimerSystemTime(void);

float CLoadingScreen::GetClockTime(bool bRealTime)
{
    // the parentheses load bRealTime after the fmul, as the original does. They're the original's: libGTASA's 1063 has
    // the call at 16 and the divide at 25, one character after `\tfloat time = ` and none before the `/`, and 1069's
    // subtraction at 15 and the load at 17 are `\t\treturn time - m_PauseTime;` (Android's `-=` puts them 3 apart).
    // Two returns: libGTASA's epilogue is on the closing brace (1070:1), the test on 1066 and the subtraction at depth 2
    // on 1069, which this if/else gives under r15c line for line
    // the PS2 reads the system time and divides by its ticks a millisecond itself (0x59330C, 147456)
    float time = (GetTimerSystemTime() / 147456.0f / 1000.0f);

    if (bRealTime)
        return time;
    else
        return time - m_PauseTime;
}

// the loading screen's thread's DMA waits: it lets the main thread have the scratchpad until the next vblank (0x593490)
void LoadingThreadDMAWait(int, int)
{
    if (CLoadingScreen::m_ThreadId == GetThreadId())
    {
        CMemoryMgr::ReleaseScratchPad();
        WaitSema(CLoadingScreen::m_VBlankSema);
        CMemoryMgr::LockScratchPad();
    }
}

// the loading screen's thread (0x593370)
void LoadingScreenThread(void *)
{
    func_0034F9E0(LoadingThreadDMAWait);
    for (;;)
    {
        // the camera's begin update as RenderWare's own does it, inlined (0x5933B0)
        RwCamera *pCamera = Scene.camera;
        RWSRCGLOBAL(curCamera) = pCamera;
        RWSRCGLOBAL(curWorld) = func_0038B2D8(pCamera);
        RWSRCGLOBAL(renderFrame)++;
        pCamera = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERABEGINUPDATE])(NULL, pCamera, 0) ? pCamera : NULL;
        if (pCamera)
        {
            DefinedState2d();
            CLoadingScreen::Update();
            CLoadingScreen::RenderSplash();
            CLoadingScreen::RenderLoadingBar();
            (RwCameraEndUpdate)(Scene.camera);
            RsCameraShowRaster(Scene.camera);
        }
        if (CLoadingScreen::m_bWantToPause)
        {
            CLoadingScreen::m_bPaused = true;
            CMemoryMgr::ReleaseScratchPad();
            WaitSema(CLoadingScreen::m_PauseSema);
            CMemoryMgr::LockScratchPad();
        }
        if (CLoadingScreen::m_bForceShutdown || (CLoadingScreen::m_bReadyToDelete && !CLoadingScreen::m_bFading))
        {
            SignalSema(CLoadingScreen::m_FinishedSema);
            ExitThread();
        }
    }
}

// the vblank handler (0x5934E0), ending in eekernel.h's ExitHandler(): sync.l, ei
int LoadingScreenVBlankHandler(int)
{
    iSignalSema(CLoadingScreen::m_VBlankSema);
    asm volatile("sync.l\n ei"); // ExitHandler()
    return 0;
}

// The PS2's starts the loading screen's thread, a priority under the main thread's (0x592530)
#ifdef GTA_PS2
void CLoadingScreen::Init(bool bLegalScreen)
#else
void CLoadingScreen::Init(bool bLegalScreen, bool dont_reload)
#endif
{
    if (!m_bActive)
    {
        ThreadParam param;
        ThreadParam status;
        SemaParam sema;

        m_MainThreadId = GetThreadId();
        m_pThreadStack = (uint8 *)CMemoryMgr::MallocAlign(0x1000, 16, 0);
        // the stack's end marks
        m_pThreadStack[0xFFE] = 0xAB;
        m_pThreadStack[0xFFF] = 0xCD;
        ReferThreadStatus(m_MainThreadId, &status);
        ChangeThreadPriority(m_MainThreadId, status.currentPriority + 1);
        param.entry = LoadingScreenThread;
        param.stack = m_pThreadStack;
        param.stackSize = 0x1000;
        param.initPriority = status.currentPriority;
        param.gpReg = &_gp;
        m_ThreadId = CreateThread(&param);
        m_bSignalDelete = false;
        m_bReadyToDelete = false;
        sema.initCount = 0;
        sema.maxCount = 255;
        m_VBlankSema = CreateSema(&sema);
        sema.maxCount = 1;
        m_FinishedSema = CreateSema(&sema);
        sema.maxCount = 1;
        m_PauseSema = CreateSema(&sema);
        m_LoadingGxtMsg1[0] = 0;
        m_LoadingGxtMsg2[0] = 0;
        m_PopUpMessage[0] = 0;
        CMemoryMgr::LockScratchPad();
        m_bForceShutdown = false;
        m_bLegalScreen = false;
        LoadSplashes();
        if (bLegalScreen)
        {
            m_currDisplayedSplash = -1;
            m_TimeStartedLoading = GetClockTime(false);
            m_PauseTime = 0.0f;
        }
        DisplayNextSplash();
        m_bFadeInNextSplashFromBlack = true;
        m_bActive = true;
        m_bLegalScreen = bLegalScreen;
        m_VBlankHandlerId = AddIntcHandler(INTC_VBLANK_S, LoadingScreenVBlankHandler, 0);
        StartThread(m_ThreadId, NULL);
    }
}

// The PS2's waits for the loading screen's thread to stop (0x5927D0)
void CLoadingScreen::Pause()
{
    if (m_bActive && !m_bWantToPause && !m_bPaused)
    {
        m_bWantToPause = true;
        while (!m_bPaused)
            ;
        m_ClockTimeOnPause = GetClockTime(true);
    }
}

void CLoadingScreen::Continue()
{
    if (!m_bActive)
        return;

    m_bWantToPause = false;

    if (m_bPaused)
    {
        m_bPaused = false;
        m_PauseTime += GetClockTime(true) - m_ClockTimeOnPause;
        SignalSema(m_PauseSema);  // the PS2 lets the loading screen's thread go on (0x592870)
    }
}

// The PS2's hides the bar while the next splash fades in from black, and for LOADING_BAR_HIDE_TIME after (0x592A40)
void CLoadingScreen::RenderLoadingBar()
{
    CRGBA BarColor;

    BarColor.red = HudColour.GetRGBA(HUD_COLOUR_WHITE).red;
    BarColor.green = HudColour.GetRGBA(HUD_COLOUR_WHITE).green;
    BarColor.blue = HudColour.GetRGBA(HUD_COLOUR_WHITE).blue;

    if (!m_bLegalScreen)
    {
        if (m_bReadyToDelete)
            BarColor.alpha = 0;
        else if (m_bFadeInNextSplashFromBlack)
        {
            BarColor.alpha = 0;
            m_BarHiddenTime = -1.0f;
        }
        else
        {
            if (m_BarHiddenTime == -1.0f)
                m_BarHiddenTime = GetClockTime(false);
            BarColor.alpha = 0;
            if (m_BarHiddenTime > 0.0f)
            {
                if (GetClockTime(false) - m_BarHiddenTime > LOADING_BAR_HIDE_TIME)
                    m_BarHiddenTime = 0.0f;
            }
            else
                BarColor.alpha = 255;
        }
    }
    else
        BarColor.alpha = 0;

    if (BarColor.alpha > 0 && !m_bLegalScreen)
    {
        CSprite2d::DrawBarChart(LOADING_BAR_PS2_X, LOADING_BAR_PS2_Y, LOADING_BAR_PS2_WIDTH, LOADING_BAR_PS2_HEIGHT,
                                m_PercentLoaded, 0, false, true, BarColor, CRGBA(0, 0, 0, 0));

        if (m_TimeBarAppeared == 0.0f)
            m_TimeBarAppeared = GetClockTime(false);
    }
}

// The PS2's only starts the fade: the loading screen's thread draws (0x592E20). Inlined into Update (0x592FC8)
#pragma auto_inline on
void CLoadingScreen::DisplayNextSplash()
{
    if (m_currDisplayedSplash != NUM_LOADING_SPLASHES - 1)
    {
        if (!m_bFading)
        {
            StartFading();
            if (m_bLegalScreen)
                m_bFadeOutCurrSplashToBlack = true;
            else
                m_currDisplayedSplash++;
        }
    }
}
#pragma auto_inline reset

void CLoadingScreen::StartFading()
{
    m_bFading = true;
    m_FadeAlpha = 0;
    m_StartFadeTime = GetClockTime(false);
}

void CLoadingScreen::DisplayPCScreen()
{
    if (RwCameraBeginUpdate(Scene.camera))
    {
        DefinedState2d();

        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

        RenderSplash();

        if (m_currDisplayedSplash > 0 && (!m_bFading || m_currDisplayedSplash != 1))
            RenderLoadingBar();

        RwCameraEndUpdate(Scene.camera);
        RsCameraShowRaster(Scene.camera);
    }
}

void CLoadingScreen::Update()
{
    float fLoadingTuneFadeVolume;
    // a variable: the PS2 multiplies the splash by it, the splash first (0x593000)
    float fStep = 100.0f / (NUM_LOADING_SPLASHES - 1);

    if (m_TimeBarAppeared > 0.0f)
    {
        float clockTime = GetClockTime(false);
        m_PercentLoaded =
            (clockTime - m_TimeBarAppeared) * 100.0f / (LOADING_ESTIMATED_TIME - (m_TimeBarAppeared - m_TimeStartedLoading));
        if (m_PercentLoaded > 100.0f)
            m_PercentLoaded = 100.0f;
    }

    if (!m_bReadyToDelete)
    {
        if (m_bLegalScreen)
        {
            if (GetClockTime(false) - m_TimeStartedLoading > LOADING_PS2_LEGAL_SPLASH_TIME)
                DisplayNextSplash();
        }
        else if (m_PercentLoaded > m_currDisplayedSplash * fStep)
        {
            DisplayNextSplash();
        }

        if (m_bSignalDelete && !m_bFading && m_PercentLoaded >= 100.0f)
        {
            m_bReadyToDelete = true;
            m_bFadeOutCurrSplashToBlack = true;
            StartFading();
        }
    }

    if (m_bFading)
    {
        float timePassed = GetClockTime(false) - m_StartFadeTime;
        float fadeTime = LOADING_FADE_TIME;
        if (m_currDisplayedSplash >= 0 && (m_bLegalScreen || m_bFadeInNextSplashFromBlack))
            fadeTime *= LOADING_FAST_FADE_SCALE;  // the PS2 scales the slow fade's time (0x593080)

        if (timePassed > fadeTime)
        {
            m_bFading = false;
            m_FadeAlpha = 255;

            if (m_bLegalScreen && m_bFadeOutCurrSplashToBlack)
            {
                m_bFadeOutCurrSplashToBlack = false;
                m_bFadeInNextSplashFromBlack = true;
                m_bLegalScreen = false;
                DisplayNextSplash();
            }
            else
            {
                m_bFadeInNextSplashFromBlack = false;
                m_bFadeOutCurrSplashToBlack = false;
            }
        }
        else
        {
            m_FadeAlpha = timePassed / fadeTime * 255.0f;
        }
    }
    else
    {
        m_FadeAlpha = 255;
    }

    if (!m_bLegalScreen)
    {
        if (m_bFadeInNextSplashFromBlack)
            fLoadingTuneFadeVolume = m_FadeAlpha / 255.0f;
        else if (m_bFadeOutCurrSplashToBlack)
            fLoadingTuneFadeVolume = (255.0f - m_FadeAlpha) / 255.0f;
        else
            fLoadingTuneFadeVolume = 1.0f;

        AudioEngine.ServiceLoadingTune(fLoadingTuneFadeVolume);
    }
}

void CLoadingScreen::DoPCTitleFadeIn()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < LOADING_FADE_FRAMES; i++)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;
        DisplayPCScreen();
    }

    m_FadeAlpha = 255;
    DisplayPCScreen();

    m_bFading = false;
}

void CLoadingScreen::DoPCTitleFadeOut()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < LOADING_TITLE_HOLD_FRAMES; i++)
    {
        m_FadeAlpha = 255;
        DisplayPCScreen();
    }

    for (i = LOADING_FADE_FRAMES; i > 0; i--)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;
        DisplayPCScreen();
    }

    m_bFadeInNextSplashFromBlack = true;
}

void CLoadingScreen::DoPCScreenChange(Bool bLastOne)
{
    UInt32 i;

    m_bFading = true;

    if (bLastOne)
        m_bFadeOutCurrSplashToBlack = true;
    else
        m_currDisplayedSplash++;

    for (i = 0; i < LOADING_CHANGE_BLACK_FRAMES; i++)
    {
        m_FadeAlpha = 0;
        DisplayPCScreen();
    }

    for (i = 0; i < LOADING_FADE_FRAMES; i++)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;

        if (bLastOne || m_bFadeInNextSplashFromBlack)
        {
            float fLoadingTuneFadeVolume;

            if (m_bFadeOutCurrSplashToBlack)
                fLoadingTuneFadeVolume = (255.0f - m_FadeAlpha) / 255.0f;
            else
                fLoadingTuneFadeVolume = 1.0f;

            AudioEngine.ServiceLoadingTune(fLoadingTuneFadeVolume);
        }

        DisplayPCScreen();
    }

    m_FadeAlpha = 255;
    DisplayPCScreen();

    m_bFadeInNextSplashFromBlack = false;
    m_bFading = false;

    if (bLastOne)
        Shutdown(false);
}
