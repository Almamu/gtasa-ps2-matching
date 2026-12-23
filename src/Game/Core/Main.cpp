#include <stdio.h>
#include <string.h>
#include <rwcore.h>
#include <rpworld.h>
#include "Camera.h"
#include "Game.h"
#include "LoadMonitor.h"
#include "Pad.h"
#include "TimeCycle.h"
#include "Timer.h"
#include "World.h"
#include "player.h"
#include "../Audio/AudioEngine.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Draw.h"
#include "../Renderer/color.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/sprite2d.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
#include "../Control/replay.h"
#include "../Control/cheat.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Renderer/specialfx.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "Renderer.h"
#include "../RwStuff/TxdStore.h"
#include "../Renderer/weather.h"

#include "../Renderer/2DEffect.h"
#include "../Renderer/birds.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Renderer/clouds.h"
#include "../Collision/CollisionPlugin.h"
#include "../Renderer/Coronas.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Control/darkel.h"
#include "Debug.h"
#include "../Renderer/font.h"
#include "../Control/garages.h"
#include "../Renderer/glass.h"
#include "../Vehicles/Heli.h"
#include "../FrontEnd/hud.h"
#include "../Text/messages.h"
#include "../Renderer/fluff.h"
#include "../Control/onsctime.h"
#include "../Control/pickups.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/RealTimeShadow.h"
#include "ropes.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/skidmarks.h"
#include "../Control/script.h"
// credits.h after script.h: CHeli's and CTheScripts' search-light counts (53d590/a0), then CCredits::Render (53d5b0)
#include "../Renderer/credits.h"
#include "user.h"
#include "../Control/record.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Renderer/watercannon.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/WeaponEffects.h"
#include "../Objects/BreakObject.h"
#include "../Effects/fx.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/PipelinePlugin.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "../RwStuff/PS2DefaultMaterialPipeline.h"
#include <rpskin.h>
#include <rtanim.h>
#include <rphanim.h>
#include <rpmatfx.h>
#include <rpuvanim.h>
#include <rpanisot.h>
#include <rtbmp.h>

class CWeapon_ { public: };
class CWorldPeds { public: };

// (the PC's d3d9.h, for Terminate3D's gamma ramp, is gone: Direct3D only)

// savedGamma, the gamma ramp that was in use before the game changed it, and bGammaSaved, whether it has
#include "../win/osw.h"

#include "../RwStuff/NodeNamePlugin.h"
#include "../Animation/RpAnimBlend.h"
#include "Init_overlay.h"
#include "../win/event.h"
#include "../RwStuff/RwCam.h"
#include "../win/protCheck.h"
#include "../Renderer/StencilShadows.h"

// Main.cpp's own values. Real names unknown: Android has the literals (PC's Idle and scope borders aren't Android's).
// RenderScene's black borders around the sniper's and the rocket launcher's first-person scopes, in 640x448 units from
// the screen's centre: the clear area's half width, the sniper's half height, and the rocket's top and bottom
#define SCOPE_CLEAR_HALF_WIDTH 210.0f  // real name unknown
#define SNIPER_SCOPE_CLEAR_HALF_HEIGHT 210.0f  // real name unknown
#define ROCKET_SCOPE_CLEAR_TOP 180.0f  // real name unknown
#define ROCKET_SCOPE_CLEAR_BOTTOM 170.0f  // real name unknown
// DoFade: the fade in after a load's wait
#define LOAD_FADE_IN_TIME 3.0f  // real name unknown
// Idle: the least time (ms) between two frames
#define MIN_FRAME_TIME 14  // real name unknown
// The numbers left bare here (PC #4452) are Android's literals too: PI / 360.0f takes half the field of view in
// radians, 1.0f / 16777216.0f is the 24-bit z buffer's unit, the 255s are full alpha and white fog, the horizon band is
// 4.0f wide, the shadows' 0.25f, the motion blur's 150, version 78 and the buffers' sizes

// Android's order (Main.cpp:112-125); under the precompiled header cl writes them last defined first, which is where
// the original has them (b72c28-b72c88)
// real name unknown: nothing reads it, and Android has nothing there; named from its place ahead of SkipAllMPEGs (was
// unk_b72c78)
uint8 MainUnusedBss[16];
RwBool SkipAllMPEGs;
extern "C" bool8 g_bUsingAnimViewer;
RwBool gStartupMoviesPlayed;
float gHorZ;
CRGBA gColourTop;
CRGBA gColourBottom;
uint16 version_number;
// real name unknown: two bytes of 1 nothing reads, with no Android or libGTASA counterpart; named from their place,
// first in Main.cpp's .data, ahead of NewTileRendererCB's statics (was 8cd4d0). They follow LoadMonitor.cpp's copy of
// the movie tool's table, so they're Main.cpp's or LoadMonitor.cpp's; nothing says which
uint8 MainUnusedData[2] = {1, 1};
#include "../SaveLoad/GenericGameStorage.h"
#include "../SaveLoad/MemoryCard.h"
#include "CodeOverlay.h"
#include "FileMgr.h"

bool DoRWStuffStartOfFrame_Horizon(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                                   Int16 BottomBlue, Int16 alpha);


#include "localisation.h"
#include "../RwStuff/MemoryMgr.h"
#include <eekernel.h>

// libscf.h language values returned by sceScfGetLanguage.
enum
{
    SCE_FRENCH_LANGUAGE = 2,
    SCE_SPANISH_LANGUAGE = 3,
    SCE_GERMAN_LANGUAGE = 4,
    SCE_ITALIAN_LANGUAGE = 5,
};
extern "C" int sceScfGetLanguage();
extern "C" int sceSifInitIopHeap();
void ResetIop();
void LoadIopModules();
void LoadGameIopModules();
void CreateIdleThread();
void PreparePowerOff();
void EmptyMainFunction2();
int32 InitialiseMemoryCard();
void InitialisePlatform();
void Render2dStuff();
void Render2dStuffAfterFade();
void RenderEffects();
void RenderScene();
void drawMenu();


// Names inferred from the constructor table, startup movie code and main game loop.
void InitialiseGlobalObjects();
void PlayStartupMovies();
void RunGame();
extern bool gMemoryCardCheckedAtStartup;
bool8 g_bUsingAnimViewer;

// 0x66B99C (name invented): vertical blanks counted by VBlankCounterHandler; nothing reads it
int32 VBlankCount;

// 0x2456F0 (name invented): the vertical blank start interrupt handler GameInit (Init_overlay.cpp) installs
int VBlankCounterHandler(int cause)
{
    VBlankCount++;
    ExitHandler();
    return 0;
}

// The PS2 checks memory cards before startup movies only when card initialisation requests it.
int main()
{
    InitialiseGlobalObjects();
    InitialisePlatform();
    if (!RsEventHandler(rsINITIALIZE, NULL))
        return 0;

    if (InitialiseMemoryCard())
    {
        LoadCodeOverlay("init.pm", _overlay_load);
        GameInit();
        DelayThread(2000000);
        CGame::InitialiseEssentialsAfterRW();
        FrontEndMenuManager.CheckMemoryCardAtStartUp();
        gMemoryCardCheckedAtStartup = true;
        PlayStartupMovies();
        LoadCodeOverlay("init.pm", _overlay_load);
    }
    else
    {
        PlayStartupMovies();
        LoadCodeOverlay("init.pm", _overlay_load);
        GameInit();
        DelayThread(2000000);
        CGame::InitialiseEssentialsAfterRW();
    }

    CLoadingScreen::Init(true);
    CGame::InitialiseCoreDataAfterRW();
    RunGame();
    return 0;
}

void EmptyMainFunction3() // real name unknown: an empty function nothing calls (was sub_53D5E0)
{
}

// 0x245820: initialize the console and choose the game's initial language (name inferred).
void InitialisePlatform()
{
    CLocalisation::Initialise();
    CMemoryMgr::Init();
    CFileMgr::InitCdSystem();
    ResetIop();
    sceSifInitIopHeap();
    CFileMgr::InitCd();
    LoadIopModules();
    LoadGameIopModules();
    CreateIdleThread();
    PreparePowerOff();
    CPad::Initialise();
    CPad::GetPad(0)->Mode = 0;

    FrontEndMenuManager.m_SystemLanguage = LANGUAGE_ENGLISH;
    int language = sceScfGetLanguage();
    CLocalisation::SetNormalGame();

    switch (language)
    {
    case SCE_GERMAN_LANGUAGE:
        FrontEndMenuManager.m_PrefsLanguage = LANGUAGE_GERMAN;
        FrontEndMenuManager.m_SystemLanguage = LANGUAGE_GERMAN;
        FrontEndMenuManager.m_PrefsShowSubtitles = true;
        break;
    case SCE_FRENCH_LANGUAGE:
        FrontEndMenuManager.m_PrefsLanguage = LANGUAGE_FRENCH;
        FrontEndMenuManager.m_SystemLanguage = LANGUAGE_FRENCH;
        CLocalisation::SetFrenchGame();
        FrontEndMenuManager.m_PrefsShowSubtitles = true;
        break;
    case SCE_SPANISH_LANGUAGE:
        FrontEndMenuManager.m_PrefsLanguage = LANGUAGE_SPANISH;
        FrontEndMenuManager.m_SystemLanguage = LANGUAGE_SPANISH;
        FrontEndMenuManager.m_PrefsShowSubtitles = true;
        break;
    case SCE_ITALIAN_LANGUAGE:
        FrontEndMenuManager.m_PrefsLanguage = LANGUAGE_ITALIAN;
        FrontEndMenuManager.m_SystemLanguage = LANGUAGE_ITALIAN;
        FrontEndMenuManager.m_PrefsShowSubtitles = true;
        break;
    default:
        FrontEndMenuManager.m_PrefsLanguage = LANGUAGE_ENGLISH;
        FrontEndMenuManager.m_SystemLanguage = LANGUAGE_ENGLISH;
        FrontEndMenuManager.m_PrefsShowSubtitles = false;
        break;
    }
}

// The startup movie player changes the graphics mode while its PS2 overlay is loaded.
#include <sky2.h>
// MPEG.PM's (src/Game/mpeg/movie_player_overlay.cpp)
extern "C" void initializeMoviePlayer();
extern "C" void shutdownMoviePlayer();
extern "C" void playMovie(const char *filename, bool canSkip, int skipAfterBytes);

RwRGBA gFrameClearColour;

void PlayStartupMovies()
{
    if (gMemoryCardCheckedAtStartup)
        RpSkySuspend();

    LoadCodeOverlay("mpeg.pm", _overlay_load);
    initializeMoviePlayer();

    if (!gStartupMoviesPlayed)
    {
        float unskippableMegabytes = 2.75f;
        playMovie("movies\\vcpal.pss", false, static_cast<int>(unskippableMegabytes * 1000000.0f));
    }

    if (!gStartupMoviesPlayed)
    {
        gStartupMoviesPlayed = true;
        playMovie("movies\\open1pal.pss", true, 0);
    }

    shutdownMoviePlayer();
    ForgetCodeOverlay();

    if (gMemoryCardCheckedAtStartup)
        RpSkyResume();
}

// 0x245A50 (real name unknown): loads the memory card's code overlay and initialises the card
int32 InitialiseMemoryCard()
{
    LoadCodeOverlay("mc.pm", _overlay_load);
    TheMemoryCard.Init();
    return 0;
}

// The PS2's IOP set-up, which its start-up (0x245820) runs: libkernl's and libsif's (eekernel.h, sifrpc.h, sifdev.h)
extern "C" void sceSifInitRpc(unsigned int mode);
extern "C" int sceSifRebootIop(const char *img);
extern "C" int sceSifSyncIop(void);
extern "C" void sceSifLoadFileReset(void);
extern "C" int sceFsReset(void);
extern "C" int sceSifLoadModule(const char *filename, int args, const char *argp);

// the disc's folder of IOP modules and replacement IOP image. Names invented
#define IOP_MODULE_DIR "SYSTEM\\"
// a module from the disc, asked for again until it loads. Name invented
#define LOAD_IOP_MODULE(name)                                                                                        \
    {                                                                                                                \
        const char *pModuleName = name;                                                                              \
        char path[256];                                                                                              \
                                                                                                                     \
        strcpy(path, "cdrom0:\\");                                                                                    \
        strcat(path, IOP_MODULE_DIR);                                                                                \
        strcat(path, pModuleName);                                                                                   \
        printf("Loading %s\n", path);                                                                               \
        while (sceSifLoadModule(path, 0, NULL) < 0)                                                                  \
            printf("Can't Load Module %s\n", path);                                                                 \
    }

// 0x245A90 (real name unknown): reboots the IOP with the disc's IOP image
void ResetIop()
{
    char path[256];

    sprintf(path, "cdrom0:\\%s%s;1", IOP_MODULE_DIR, "IOPRP300.IMG");
    sceSifInitRpc(0);
    while (!sceSifRebootIop(path))
        ;
    while (!sceSifSyncIop())
        ;
    sceSifInitRpc(0);
    sceSifLoadFileReset();
    sceFsReset();
    CFileMgr::InitCdSystem();
}

// 0x245B30 (real name unknown): the SDK's modules: pads, sound and the memory card
void LoadIopModules()
{
    LOAD_IOP_MODULE("SIO2MAN.IRX");
    LOAD_IOP_MODULE("PADMAN.IRX");
    LOAD_IOP_MODULE("LIBSD.IRX");
    LOAD_IOP_MODULE("SDRDRV.IRX");
    LOAD_IOP_MODULE("MCMAN.IRX");
    LOAD_IOP_MODULE("MCSERV.IRX");
}

// 0x245E50 (real name unknown): the game's own modules, CdStream's and the audio's
void LoadGameIopModules()
{
    LOAD_IOP_MODULE("CDSTREAM.IRX");
    LOAD_IOP_MODULE("IOPAUDIO.IRX");
}

void IdleThread(void *pData)
{
    while (true)
        ;
}

// the idle thread's stack (0x7001F0; name invented)
static uint8 IdleThreadStack[0x800];

// The PS2's starts the idle thread at the lowest priority (0x245F90)
void CreateIdleThread()
{
    struct ThreadParam param;

    param.entry = IdleThread;
    param.stack = IdleThreadStack;
    param.stackSize = sizeof(IdleThreadStack);
    param.initPriority = 127;
    param.gpReg = &_gp;
    StartThread(CreateThread(&param), NULL);
}

// after the idle thread's stack, as the original's .bss has it (7009f0)
char version_name[64];

RwBool RwGrabScreen(RwCamera *camera, RwChar *filename)
{
    char temp[255];
    RwImage *pImage = RsGrabScreen(camera);
    RwBool rt = TRUE;

    if (pImage)
    {
        strcpy(temp, filename);

        if (!RtBMPImageWrite(pImage, temp))
            rt = FALSE;

        RwImageDestroy(pImage);

        return rt;
    }
    return FALSE;
}

// Android returns ms_bTakePhoto as it is; the original normalises it (test al, al / setne al), as this form does
bool TakeJPegPhoto(RwCamera *pCamera)
{
    if (CWeapon::ms_bTakePhoto)
        return true;
    return false;
}

bool DoRWStuffStartOfFrame(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                           Int16 BottomBlue, Int16 alpha)
{
    CDraw::CalculateAspectRatio();
    CRGBA ColourTop;
    CRGBA ColourBottom;

    CFont::SetAlphaFade(255.0f);

    ColourTop.red = TopRed;
    ColourTop.green = TopGreen;
    ColourTop.blue = TopBlue;
    ColourTop.alpha = alpha;
    ColourBottom.red = BottomRed;
    ColourBottom.green = BottomGreen;
    ColourBottom.blue = BottomBlue;
    ColourBottom.alpha = alpha;

    float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));

    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());

    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    RwCameraClear(Scene.camera, (RwRGBA *)&ColourTop, rwCAMERACLEARZ);

    if (!RsCameraBeginUpdate(Scene.camera))
        return false;

    CSprite2d::InitPerFrame();

    if (alpha != 0)
    {
        // the PS2's HUD screen, not the screen's size (246100: 640 and 448)
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_HUD_WIDTH, DEFAULT_HUD_HEIGHT), ColourBottom, ColourBottom,
                            ColourTop, ColourTop);
    }

    return true;
}

extern "C" RwBool RpPDSPluginAttach(RwInt32 maximumPipelines);
extern "C" RwBool RpADCPluginAttach();

// The RenderWare world, immediate-mode, and skin pipeline definitions use these PDS entries (PS2PDSRegistry.cpp's)
extern PS2DefaultMaterialPipelineDefinition gPDSGenericMatPipeDefinition;
extern PS2AtomicPipelineDefinition gPDSGenericAtomicPipeDefinition;
extern PS2AtomicPipelineDefinition gPDSGenericSectorPipeDefinition;
extern PS2DefaultMaterialPipelineDefinition gPDSIm3DMatPipeDefinition;
extern PS2DefaultMaterialPipelineDefinition gPDSIm3DMatPipe2Definition;
extern PS2AtomicPipelineDefinition gPDSIm3DObjPipeDefinition;
extern PS2AtomicPipelineDefinition gPDSIm3DObjPipe2Definition;
extern PS2DefaultMaterialPipelineDefinition gPDSSkinMatPipeDefinition;
extern PS2AtomicPipelineDefinition gPDSSkinAtomicPipeDefinition;

static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;
static const RwUInt32 PS2_OBJECT_PIPELINE_DEFINITION = 2;


// The PS2 post-effects passes around the opaque geometry (names invented).
extern void RenderPreWorldFilter();
extern void RenderPostWorldFilter();

// libGTASA's DWARF declares MultiPlayerMapDatFiles (4739, no location), as Android's text does. With no parameters
// its DIE's place can't tell a removed static from a local (PC #3549). This exe has no table of map .dat names that an
// initialised static would leave (an uninitialised one cl drops too), so it's written as Android's unused local
void InitialiseGame()
{
    char *MultiPlayerMapDatFiles[8];

    version_number = 78;

    // Main.obj's copy of InitialiseFog (53d480) shows some code in Main.cpp called it, but an empty inline's call
    // leaves no bytes, so nothing shows where: this call may not be the original's, only one that gives its copy
    CDraw::InitialiseFog();

    CGame::Initialise("DATA\\GTA.DAT");

    AudioEngine.Restart();

    if (FrontEndMenuManager.WantsToLoad)
    {
        FrontEndMenuManager.m_WantsToRestartGame = true;
    }
}

void DoFade()
{
    if (TIMER_PAUSED)
        return;

    if (JustLoadedDontFadeInYet == true)
    {
        TimeStartedCountingForFade = CTimer::GetTimeInMilliseconds();
        JustLoadedDontFadeInYet = false;
    }

    if (StillToFadeOut == true)
    {
        if (CTimer::GetTimeInMilliseconds() - TimeStartedCountingForFade > TimeToStayFadedBeforeFadeOut)
        {
            StillToFadeOut = false;
            TheCamera.Fade(LOAD_FADE_IN_TIME, CCamera::FADE_IN);
            TheCamera.ProcessFade();
            TheCamera.ProcessMusicFade();
        }
        else
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(0.0f, CCamera::FADE_OUT);
            TheCamera.ProcessFade();
        }
    }

    // tested as a truth value, the alpha clamped with MAX, on the PS2 (246220, 2462d4)
    if (CDraw::FadeValue)
    {
        CRGBA FadeColour;
        Int32 FadeVal32 = CDraw::FadeValue;
        CRect ScreenRect;

        if (TheCamera.m_FadeTargetIsSplashScreen)
            FadeVal32 = 0;

        if (FadeVal32 == 0)
        {
            FadeColour.alpha = 0;
            FadeColour.blue = 0;
            FadeColour.green = 0;
            FadeColour.red = 0;
        }
        else
        {
            FadeColour.red = CDraw::FadeRed * FadeVal32 / FadeVal32;
            FadeColour.green = CDraw::FadeGreen * FadeVal32 / FadeVal32;
            FadeColour.blue = CDraw::FadeBlue * FadeVal32 / FadeVal32;
            FadeColour.alpha = MAX(0, FadeVal32);
        }

        // the PS2's whole screen, no margin (2462e8)
        ScreenRect.left = 0.0f;
        ScreenRect.right = SCREEN_WIDTH;
        ScreenRect.top = 0.0f;
        ScreenRect.bottom = SCREEN_HEIGHT;

        CSprite2d::DrawRect(ScreenRect, FadeColour);
    }
}

// ViewWindow's product is bracketed whole: without, cl loads the aspect ratio ahead of the fld and pushes it before the
// fptan (7 bytes). With it, Android's and the DWARF's form (the tangent in ViewWindow's initialiser, inlined at 1169)
// matches: cl folds the one-use float into CameraSize's argument past CalculateAspectRatio (fm-b5, PC #2808). libGTASA
// has one column on the line (1169:51, the multiply), which a bracket shifts like any other character
bool DoRWStuffStartOfFrame_Horizon(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                                   Int16 BottomBlue, Int16 alpha)
{
    // Accepted as the original's: UB, a bracket libGTASA's columns can't see
    // (maintainer, 2026-11-20, PC #3296; was FAKEMATCH PC #2808).
    // The whole-product bracket. libGTASA's one column on 1169 is the multiply at 51; with the
    // original's tab, Android's unbracketed text puts it at 49 and this bracket at 50, so nothing backs it. Without it
    // (or with `(CDraw::GetFOV()) *`, which would put the multiply at 51) it's 7 bytes off at +18
    float ViewWindow = CMaths::Tan((CDraw::GetFOV() * (PI / 360.0f)));

    CDraw::CalculateAspectRatio();

    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());

    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    // RV: libGTASA declares CRGBA clearColor (DWARF line 1188, the sky-top colour mobile clears with); declared, it
    // calls PC's out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's function makes no such call (it clears with
    // gColourTop), so PC's source didn't have it
    RwCameraClear(Scene.camera, (RwRGBA *)&gColourTop, rwCAMERACLEARZ | rwCAMERACLEARSTENCIL);

    if (!RsCameraBeginUpdate(Scene.camera))
        return false;

    DefinedState();
    TheCamera.UpdateViewMatrix();

    CClouds::RenderSkyPolys();

    return true;
}

void PrintMetrics()
{
}

void DoRWStuffEndOfFrame()
{
    CDebug::DebugDisplayTextBuffer();

    FlushObrsPrintfs();

    (RwCameraEndUpdate)(Scene.camera);  // the function on the PS2 (246350)

    RsCameraShowRaster(Scene.camera);
}

static inline void RegisterBuiltinMaterialPipeline(const void *definition, RwUInt32 pipelineId)
{
    PS2PipelineRegistration registration;
    registration.pDefinition = definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = pipelineId;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
}

static inline void RegisterBuiltinObjectPipeline(const void *definition, RwUInt32 pipelineId,
                                                 RwUInt32 materialPipelineId)
{
    PS2PipelineRegistration registration;
    registration.pDefinition = definition;
    registration.pipelineId = pipelineId;
    registration.definitionType = PS2_OBJECT_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    registration.materialPipelineId = materialPipelineId;
    RegisterPS2Pipeline(&registration);
}

RwBool PluginAttach()
{
    if (!RpPDSPluginAttach(41))
        return FALSE;

    if (!RpWorldPluginAttach())
        return FALSE;

    RegisterBuiltinMaterialPipeline(&gPDSGenericMatPipeDefinition, 0x1001);
    RegisterBuiltinObjectPipeline(&gPDSGenericAtomicPipeDefinition, 0x1002, 0x1001);
    RegisterBuiltinObjectPipeline(&gPDSGenericSectorPipeDefinition, 0x1003, 0x1001);

    RegisterBuiltinMaterialPipeline(&gPDSIm3DMatPipeDefinition, 0x4);
    RegisterBuiltinMaterialPipeline(&gPDSIm3DMatPipe2Definition, 0x5);
    RegisterBuiltinObjectPipeline(&gPDSIm3DObjPipeDefinition, 0x6, 0x4);
    RegisterBuiltinObjectPipeline(&gPDSIm3DObjPipe2Definition, 0x7, 0x5);

    if (!RpSkinPluginAttach())
        return FALSE;

    RegisterBuiltinMaterialPipeline(&gPDSSkinMatPipeDefinition, 0x11001);
    RegisterBuiltinObjectPipeline(&gPDSSkinAtomicPipeDefinition, 0x11002, 0x11001);

    if (!RtAnimInitialize())
        return FALSE;

    if (!RpHAnimPluginAttach())
        return FALSE;

    if (!NodeNamePluginAttach())
        return FALSE;

    if (!CVisibilityPlugins::PluginAttach())
        return FALSE;

    if (!RpAnimBlendPluginAttach())
        return FALSE;

    if (!CTxdStore::PluginAttach())
        return FALSE;

    if (!RpMatFXPluginAttach())
        return FALSE;

    if (!RpUVAnimPluginAttach())
        return FALSE;

    if (!CCustomBuildingRenderer::PluginAttach())
        return FALSE;

    if (!RpADCPluginAttach())
        return FALSE;

    if (!CCarFXRenderer::RegisterPlugins())
        return FALSE;

    if (!BreakablePluginAttach())
        return FALSE;

    if (!CCollisionPlugin::PluginAttach())
        return FALSE;

    if (!C2dEffect::PluginAttach())
        return FALSE;

    return TRUE;
}

void Terminate3D(void *param)
{
    CGame::ShutdownRenderWare();

    // (the PC's restoring of the saved Direct3D gamma ramp is gone: Direct3D only)

    RsRwTerminate();
}

RwCamera *NewTileRendererCB(RwCamera *camera, RwInt32 x, RwInt32 y, void *data)
{
    RwCamera *SaveCamera = Scene.camera;
    Scene.camera = camera;
    CDraw::CalculateAspectRatio();

    RpWorld *CamTileWorld = RpWorldAddCamera(Scene.world, Scene.camera);

    UInt8 alpha;
    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    RwCameraClear(Scene.camera, (RwRGBA *)&gColourTop, rwCAMERACLEARZ | rwCAMERACLEARSTENCIL);

    RsCameraBeginUpdate(Scene.camera);

    gHorZ = CSprite::CalcHorizonCoors();

    if (gHorZ < 0.0f)
    {
        gColourTop.red = CTimeCycle::GetFogRed();
        gColourTop.green = CTimeCycle::GetFogGreen();
        gColourTop.blue = CTimeCycle::GetFogBlue();
        gColourTop.alpha = 255;
        gColourBottom.red = CTimeCycle::GetFogRed();
        gColourBottom.green = CTimeCycle::GetFogGreen();
        gColourBottom.blue = CTimeCycle::GetFogBlue();
        gColourBottom.alpha = 255;

        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), gColourBottom,
                            gColourBottom, gColourTop, gColourTop);
    }
    else if (gHorZ > RsGlobal.screenHeight)
    {
        gColourTop.red = CTimeCycle::GetSkyTopRed();
        gColourTop.green = CTimeCycle::GetSkyTopGreen();
        gColourTop.blue = CTimeCycle::GetSkyTopBlue();
gColourTop.alpha = 255;
        gColourBottom.red = CTimeCycle::GetSkyBottomRed();
        gColourBottom.green = CTimeCycle::GetSkyBottomGreen();
        gColourBottom.blue = CTimeCycle::GetSkyBottomBlue();
gColourBottom.alpha = 255;

        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, gHorZ), gColourBottom, gColourBottom, gColourTop,
                            gColourTop);
    }
    else
    {
        if (y == 1)
        {
            gColourTop.red = CTimeCycle::GetSkyTopRed();
            gColourTop.green = CTimeCycle::GetSkyTopGreen();
            gColourTop.blue = CTimeCycle::GetSkyTopBlue();
gColourTop.alpha = 255;
            gColourBottom.red = CTimeCycle::GetSkyBottomRed();
            gColourBottom.green = CTimeCycle::GetSkyBottomGreen();
            gColourBottom.blue = CTimeCycle::GetSkyBottomBlue();
gColourBottom.alpha = 255;

            CSprite2d::DrawRect(CRect(0.0f, -RsGlobal.screenHeight, RsGlobal.screenWidth,
                                      gHorZ + 4.0f < RsGlobal.screenWidth ? gHorZ + 4.0f : RsGlobal.screenWidth),
                                gColourBottom, gColourBottom, gColourTop, gColourTop);
        }
        else
        {
            gColourTop.red = CTimeCycle::GetSkyTopRed();
            gColourTop.green = CTimeCycle::GetSkyTopGreen();
            gColourTop.blue = CTimeCycle::GetSkyTopBlue();
gColourTop.alpha = 255;
            gColourBottom.red = CTimeCycle::GetSkyBottomRed();
            gColourBottom.green = CTimeCycle::GetSkyBottomGreen();
            gColourBottom.blue = CTimeCycle::GetSkyBottomBlue();
gColourBottom.alpha = 255;

            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth,
                                      gHorZ + 4.0f < RsGlobal.screenWidth ? gHorZ + 4.0f : RsGlobal.screenWidth),
                                gColourBottom, gColourBottom, gColourTop, gColourTop);
        }

        gColourTop.red = CTimeCycle::GetFogRed();
        gColourTop.green = CTimeCycle::GetFogGreen();
        gColourTop.blue = CTimeCycle::GetFogBlue();
        gColourBottom.red = CTimeCycle::GetFogRed();
        gColourBottom.green = CTimeCycle::GetFogGreen();
        gColourBottom.blue = CTimeCycle::GetFogBlue();
    }

    DefinedState();

    RwCameraSetFarClipPlane(Scene.camera, CTimeCycle::GetFarClip());
    Scene.camera->fogPlane = CTimeCycle::GetFogStart();

    CMovingThings::Render_BeforeClouds();

    CClouds::Render();

    CRenderer::RenderRoads();

    CCoronas::RenderReflections();

    DefinedState();

    RwCameraSetFarClipPlane(Scene.camera, CTimeCycle::GetFarClip());
    Scene.camera->fogPlane = CTimeCycle::GetFogStart();

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);
    RwRenderStateSet(rwRENDERSTATEFOGCOLOR, (void *)RWRGBALONG(CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(),
                                                               CTimeCycle::GetFogBlue(), 255));

    CRenderer::RenderEverythingBarRoads();

    DefinedState();

    CWaterLevel::RenderWater();

    // the function's statics in libGTASA's DWARF: gDegreeShadowZBufferFix (1993; was gBufferFixAmount, which is
    // RenderScene's) and smallestZUnit (1994), unused by mobile's code; PC reads them at 8cd4d8 and 8cd4d4
    static float gDegreeShadowZBufferFix = 2.0f;
    static float smallestZUnit = 1.0f / 16777216.0f;
    {
        float shadowZ = smallestZUnit * gDegreeShadowZBufferFix;
        float clipNearOld = RwCameraGetNearClipPlane(Scene.camera);
        float clipFarOld = RwCameraGetFarClipPlane(Scene.camera);
        float z = TheCamera.Cams[TheCamera.ActiveCam].Front.z;
        z = z > 0.0f ? 0.0f : -z;
        float n = (shadowZ + (shadowZ * 0.25f - shadowZ) * z) * (clipFarOld - clipNearOld);

        RwCameraSetNearClipPlane(Scene.camera, clipNearOld + n);
        RwCameraSetFarClipPlane(Scene.camera, clipFarOld + n);

        CShadows::UpdateStaticShadows();
        if (!CMirrors::bRenderingReflection)
            CShadows::RenderStaticShadows();
        if (!CMirrors::bRenderingReflection)
            CShadows::RenderStoredShadows();

        RwCameraSetNearClipPlane(Scene.camera, clipNearOld);
        RwCameraSetFarClipPlane(Scene.camera, clipFarOld);
    }

    CBirds::Render();
    CGlass::Render();
    CWaterCannons::Render();
    CSpecialFX::Render();
    CRopes::Render();
    CVehicleRecording::Render();

    if (CHeli::GetNumberOfHeliSearchLights() || CTheScripts::GetNumberOfSearchLights())
    {
        CHeli::Pre_SearchLightCone();
        CHeli::RenderAllHeliSearchLights();
        CTheScripts::RenderAllSearchLights();
        CHeli::Post_SearchLightCone();
    }

    CSkidmarks::Render();

    CWeaponEffects::Render();
    CPointLights::RenderFogEffect();
    CMovingThings::Render();

    g_fx.Render(TheCamera.m_pRwCamera, false);

    RwCameraEndUpdate(Scene.camera);

    RpWorldRemoveCamera(Scene.world, Scene.camera);

    Scene.camera = SaveCamera;

    return camera;
}

char *GetLevelSplashScreen(int32 level)
{
    static char *splashScreens[4] = {NULL, "splash1", "splash2", "splash3"};

    return splashScreens[level];
}

static inline void SetLoadingMessage(const char *pMsg, const char *pMsg2)
{
    if (pMsg)
        CLoadingScreen::SetLoadingBarMsg(pMsg, pMsg2);
}

void LoadingScreen(const char *pMsg, const char *pMsg2, const char *pSplashName)
{
    SetLoadingMessage(pMsg, pMsg2);
}

void FrontendIdle()
{
    CDraw::CalculateAspectRatio();
    CTimer::Update();
    CSprite2d::SetRecipNearClip();
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    CPad::UpdatePads();

    if (FrontEndMenuManager.m_bActivateMenuNextFrame)
        FrontEndMenuManager.m_bMenuActive = true;

    FrontEndMenuManager.Process();

    if (RsGlobal.quit)
        return;

    AudioEngine.Service();

    float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));
    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());
    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
    RwCameraClear(Scene.camera, (RwRGBA *)&gColourTop, rwCAMERACLEARZ);
    if (!RsCameraBeginUpdate(Scene.camera))
        return;

    DefinedState();

    drawMenu();

    SecuromStateDisplay();

    DoFade();
    Render2dStuffAfterFade();
    RenderFontBuffer();
    DoRWStuffEndOfFrame();
}

void Idle(void *param)
{
    static uint32 lastTickTime;
    uint32 timeNow = CTimer::GetCurrentTimeInMilleseconds();

    while (CTimer::GetCurrentTimeInMilleseconds() - lastTickTime < MIN_FRAME_TIME)
        ;
    lastTickTime = CTimer::GetCurrentTimeInMilleseconds();

    CTimer::Update();

    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();

    CPointLights::InitForFrame();

    CGame::Process();

    AudioEngine.Service();

    SetLightsWithTimeOfDayColour(Scene.world);

    if (param == NULL)
        return;

    if (!FrontEndMenuManager.m_bMenuActive && TheCamera.GetScreenFadeStatus() != DARK_SCREEN)
    {
        RwV2d pos;
        pos.x = RsGlobal.screenWidth * 0.5f;
        pos.y = RsGlobal.screenHeight * 0.5f;
        RsMouseSetPos(&pos);

        CRenderer::ConstructRenderList();

        CRenderer::PreRender();
        CWorld::ProcessPedsAfterPreRender();

        g_realTimeShadowMan.Update();

        CMirrors::BeforeMainRender();

        if (CWeather::LightningFlash)
        {
            CTimeCycle::SetFogRed(255);
            CTimeCycle::SetFogGreen(255);
            CTimeCycle::SetFogBlue(255);
            if (!DoRWStuffStartOfFrame_Horizon(255, 255, 255, 255, 255, 255, 255))
                return;
        }
        else
        {
            if (!DoRWStuffStartOfFrame_Horizon(
                    CTimeCycle::m_CurrentColours.m_nSkyTopRed, CTimeCycle::m_CurrentColours.m_nSkyTopGreen,
                    CTimeCycle::m_CurrentColours.m_nSkyTopBlue, CTimeCycle::m_CurrentColours.m_nSkyBottomRed,
                    CTimeCycle::m_CurrentColours.m_nSkyBottomGreen, CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255))
                return;
        }

        DefinedState();

        RwCameraSetFarClipPlane(Scene.camera, CTimeCycle::GetFarClip());
        Scene.camera->fogPlane = CTimeCycle::GetFogStart();

        CMirrors::RenderMirrorBuffer();

        RenderScene();


        RenderEffects();

        if ((TheCamera.GetBlurType() == 0 || TheCamera.GetBlurType() == 2) && TheCamera.m_ScreenReductionPercentage > 0.0f)
            TheCamera.SetMotionBlurAlpha(150);

        TheCamera.RenderMotionBlur();

        Render2dStuff();
    }
    else
    {
        CDraw::CalculateAspectRatio();
        CameraSize(Scene.camera, NULL, CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f)), CDraw::GetAspectRatio());
        CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
        RwCameraClear(Scene.camera, (RwRGBA *)&gColourTop, rwCAMERACLEARZ);
        if (!RsCameraBeginUpdate(Scene.camera))
            return;
    }

    drawMenu();

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    DoFade();

    Render2dStuffAfterFade();
    CCredits::Render();

    DoRWStuffEndOfFrame();
}

// The fog override is shared with the PS2 post-effects renderer at 0x00515DE0.
extern bool gUsePostEffectFogOverride;
extern RwUInt32 gPostEffectFogShade;
extern RwInt32 gPostEffectFarClip;
bool gMemoryCardCheckedAtStartup;

static inline void BeginWorldFrame()
{
    float viewWindow = CMaths::Tan((PI / 360.0f) * CDraw::GetFOV());
    CDraw::CalculateAspectRatio();
    CameraSize(Scene.camera, NULL, viewWindow, CDraw::GetAspectRatio());
    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
    RwCameraClear(Scene.camera, &gFrameClearColour, rwCAMERACLEARZ);
    if (RsCameraBeginUpdate(Scene.camera))
    {
        DefinedState();
        TheCamera.UpdateViewMatrix();
        CClouds::RenderSkyPolys();
    }
}

static inline bool8 CheckForStartupSave()
{
    if (TheMemoryCard.CheckForValidSave(0))
    {
        CGame::currLevel = static_cast<eLevelName>(TheMemoryCard.GetSavedLevel());
        return true;
    }
    return false;
}

void RunGame()
{
    printf("Into TheGame!!!\n");
    CMemoryMgr::PushMemId(1);
    CTimer::Initialise();
    CGame::Initialise("DATA\\GTA.DAT");
    SetLoadingMessage("Starting Game", NULL);

    LoadCodeOverlay("mc.pm", _overlay_load);
    bool8 loadSavedGame = CheckForStartupSave();

    for (;;)
    {
        FrontEndMenuManager.WantsToLoad = false;
        CTimer::Update();
        CLoadingScreen::Shutdown(false);
        FrontEndMenuManager.m_bActivateMenuNextFrame = false;

        while (FrontEndMenuManager.m_WantsToRestartGame != true && !loadSavedGame)
        {
            CSprite2d::InitPerFrame();
            CFont::InitPerFrame();
            CPointLights::InitForFrame();

            CMemoryMgr::PushMemId(18);
            CGame::Process();
            CMemoryMgr::PopMemId();

            CMemoryMgr::PushMemId(31);
            AudioEngine.Service();
            CMemoryMgr::PopMemId();

            if (FrontEndMenuManager.m_WantsToRestartGame == true || loadSavedGame)
                break;

            SetLightsWithTimeOfDayColour(Scene.world);
            CMemoryMgr::PushMemId(21);
            CRenderer::ConstructRenderList();

            if (!FrontEndMenuManager.m_bMenuActive && TheCamera.GetScreenFadeStatus() != DARK_SCREEN)
            {
                CRenderer::PreRender();
                CWorld::ProcessPedsAfterPreRender();
                FlagPipelineLightsChanged();
                CMirrors::BeforeMainRender();

                if (gUsePostEffectFogOverride)
                {
                    RwCameraSetFarClipPlane(Scene.camera, gPostEffectFarClip);
                    Scene.camera->fogPlane = MIN(CTimeCycle::GetFogStart(), gPostEffectFarClip * 0.1f);
                    RwUInt32 fog = gPostEffectFogShade;
                    RwRenderStateSet(rwRENDERSTATEFOGCOLOR, (void *)((fog << 24) | (fog << 16) | (fog << 8) | fog));
                }
                else
                {
                    RwCameraSetFarClipPlane(Scene.camera, CTimeCycle::GetFarClip());
                    Scene.camera->fogPlane = CTimeCycle::GetFogStart();
                }

                if (CWeather::LightningFlash)
                {
                    CTimeCycle::SetFogRed(255);
                    CTimeCycle::SetFogGreen(255);
                    CTimeCycle::SetFogBlue(255);
                    BeginWorldFrame();
                }
                else
                {
                    BeginWorldFrame();
                }

                DefinedState();
                CMirrors::RenderMirrorBuffer();
                RenderScene();
                EmptyMainFunction2();
                RenderEffects();

                if ((TheCamera.GetBlurType() == 0 || TheCamera.GetBlurType() == 2) &&
                    TheCamera.m_ScreenReductionPercentage > 0.0f)
                    TheCamera.SetMotionBlurAlpha(150);

                TheCamera.RenderMotionBlur();
                Render2dStuff();
            }
            else
            {
                CDraw::CalculateAspectRatio();
                float viewWindow = CMaths::Tan((PI / 360.0f) * CDraw::GetFOV());
                CameraSize(Scene.camera, NULL, viewWindow, CDraw::GetAspectRatio());
                CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
                RwCameraClear(Scene.camera, &gFrameClearColour, rwCAMERACLEARZ);
                RsCameraBeginUpdate(Scene.camera);
            }

            drawMenu();

            if (FrontEndMenuManager.WantsToLoad == true)
            {
                CMemoryMgr::PopMemId();
                break;
            }

            DoFade();
            Render2dStuffAfterFade();
            g_LoadMonitor.Render();
            CDebug::DebugDisplayTextBuffer();
            FlushObrsPrintfs();
            (RwCameraEndUpdate)(Scene.camera);
            RsCameraShowRaster(Scene.camera);
            CTimer::Update();
            CMemoryMgr::PopMemId();
        }

        CCheat::ResetCheats();
        CPad::StopPadsShaking();
        CGame::ShutDownForRestart();
        CTimer::Stop();

        if (FrontEndMenuManager.m_WantsToRestartGame != true && !loadSavedGame)
            break;

        if (loadSavedGame == true)
        {
            FrontEndMenuManager.m_WantsToRestartGame = true;
            FrontEndMenuManager.WantsToLoad = true;
            FrontEndMenuManager.MessageScreen("FELD_WR", false, false);
        }

        CGame::InitialiseWhenRestarting();
        FrontEndMenuManager.m_WantsToRestartGame = false;
        loadSavedGame = false;
    }
}

void PrintRwUsageInfo()
{
}

void MemoryCardVersionCheck()
{
}

void TheGame()
{
    printf("Into TheGame!!!\n");

    CTimer::Initialise();

    CGame::Initialise("DATA\\GTA.DAT");

    LoadingScreen("Starting Game", NULL, NULL);
}

void RenderScene()
{
    bool bUnderWater = CWeather::UnderWaterness > 0.0f;

    // statics of the function in libGTASA's DWARF (3278, 3283), not of the file; mobile's code doesn't use them
    static float gBufferFixAmount = 256.0f;  // PS2 value at 0x006662B0
    static float smallestZUnit = 1.0f / 16777216.0f;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_NONE)
    {
        CMovingThings::Render_BeforeClouds();
        CClouds::Render();
    }

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);

    CCarFXRenderer::PreRenderUpdate();
    RenderPreWorldFilter();

    CRenderer::RenderRoads();

    CCoronas::RenderReflections();

    CRenderer::RenderEverythingBarRoads();
    RenderPostWorldFilter();

    g_breakMan.Render(false);

    CRenderer::RenderFadingInUnderwaterEntities();

    if (!bUnderWater)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        CWaterLevel::RenderWater();
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    }

    CRenderer::RenderFadingInEntities();

    if (!CMirrors::bRenderingReflection)
    {
        float zFix = smallestZUnit * gBufferFixAmount;
        float clipNearOld = RwCameraGetNearClipPlane(Scene.camera);
        float lookDownAmount = TheCamera.Cams[TheCamera.ActiveCam].Front.z;
        lookDownAmount = lookDownAmount > 0.0f ? 0.0f : -lookDownAmount;
        zFix += (zFix * 0.25f - zFix) * lookDownAmount;
        float n = zFix * (RwCameraGetFarClipPlane(Scene.camera) - clipNearOld);

        (RwCameraEndUpdate)(Scene.camera);
        RwCameraSetNearClipPlane(Scene.camera, clipNearOld + n);
        (RwCameraBeginUpdate)(Scene.camera);

        CShadows::UpdateStaticShadows();
        CShadows::RenderStaticShadows();
        CShadows::RenderStoredShadows();

        (RwCameraEndUpdate)(Scene.camera);
        RwCameraSetNearClipPlane(Scene.camera, clipNearOld);
        (RwCameraBeginUpdate)(Scene.camera);
    }

    g_breakMan.Render(true);

    CPlantMgr::Render();

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_NONE)
    {
        CClouds::RenderBottomFromHeight();
        CWeather::RenderRainStreaks();
        CCoronas::RenderSunReflection();
    }

    if (bUnderWater)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        CWaterLevel::RenderWater();
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    }

    CWaterLevel::RenderWaterFog();
    CClouds::MovingFogRender();
    CClouds::VolumetricCloudsRender();
}

// PC-only stubs with no name or use in any source (was FAKEMATCH PC #2912; closed as unimprovable, maintainer
// 2026-11-19) EmptyMainFunction2 and EmptyMainFunction3 are written as free functions with
// invented names:
// nothing in the exe refers to any of them, so their class, names and parameters are unknown, and only their addresses
// put them here. The first, 53d480, is Draw.h's CDraw::InitialiseFog (called from somewhere in Main.cpp)
void EmptyMainFunction2() // real name unknown: an empty function nothing calls (was sub_53D5D0)
{
}

void RenderDebugShit()
{
}

void RenderEffects()
{
    CBirds::Render();

    CSkidmarks::Render();

    CRopes::Render();

    CGlass::Render();

    CMovingThings::Render();

    CVisibilityPlugins::RenderReallyDrawLastObjects();

    CCoronas::Render();

    g_fx.Render(TheCamera.m_pRwCamera, false);

    CWaterCannons::Render();

    // (PC's RenderWaterFog, MovingFogRender and VolumetricCloudsRender aren't called here on the PS2: 246fd0 goes on
    // to the search lights)

    if (CHeli::GetNumberOfHeliSearchLights() || CTheScripts::GetNumberOfSearchLights())
    {
        CHeli::Pre_SearchLightCone();
        CHeli::RenderAllHeliSearchLights();
        CTheScripts::RenderAllSearchLights();
        CHeli::Post_SearchLightCone();
    }

    CWeaponEffects::Render();

    // (PC's DrawTriangleForMouseRecruitPed is gone: the PS2 has no mouse lock-on)

    CSpecialFX::Render();
    CVehicleRecording::Render();

    CPointLights::RenderFogEffect();

    CRenderer::RenderFirstPersonVehicle();

    CPostEffects::Render();
}

void Render2dStuff()
{
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    CPopCycle::Display();

    CPickups::RenderPickUpText();

    if (TheCamera.m_WideScreenOn && !FrontEndMenuManager.m_PrefsUseWideScreen)
    {
        TheCamera.DrawBordersForWideScreen();
    }

    // The scope borders use the fixed PS2 viewport dimensions.
    eWeaponType weaponType;
    CPed *pPed = FindPlayerPed();
    if (pPed)
        weaponType = pPed->GetWeapon()->m_eWeaponType;

    Int16 mode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
    bool bFirstPersonWeapon = false;
    if (mode == CCam::MODE_SNIPER || mode == CCam::MODE_SNIPER_RUNABOUT || mode == CCam::MODE_ROCKETLAUNCHER ||
        mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT || mode == CCam::MODE_CAMERA ||
        mode == CCam::MODE_HELICANNON_1STPERSON)
        bFirstPersonWeapon = true;

    if ((weaponType == WEAPONTYPE_SNIPERRIFLE || weaponType == WEAPONTYPE_ROCKET) && bFirstPersonWeapon)
    {
        CRGBA black(0, 0, 0, 255);

        if (weaponType == WEAPONTYPE_ROCKET)
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT / 2.0f - ROCKET_SCOPE_CLEAR_TOP),
                                black);
            CSprite2d::DrawRect(CRect(0.0f, SCREEN_HEIGHT / 2.0f + ROCKET_SCOPE_CLEAR_BOTTOM,
                                      SCREEN_WIDTH, SCREEN_HEIGHT),
                                black);
        }
        else
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT / 2.0f - SNIPER_SCOPE_CLEAR_HALF_HEIGHT),
                                black);
            CSprite2d::DrawRect(CRect(0.0f, SCREEN_HEIGHT / 2.0f + SNIPER_SCOPE_CLEAR_HALF_HEIGHT,
                                      SCREEN_WIDTH, SCREEN_HEIGHT),
                                black);
        }
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, SCREEN_WIDTH / 2.0f - SCOPE_CLEAR_HALF_WIDTH, SCREEN_HEIGHT), black);
        CSprite2d::DrawRect(CRect(SCREEN_WIDTH / 2.0f + SCOPE_CLEAR_HALF_WIDTH, 0.0f,
                                  SCREEN_WIDTH, SCREEN_HEIGHT),
                            black);
    }

    AudioEngine.DisplayRadioStationName();

    CHud::Draw();

    CSpecialFX::Render2DFXs();
    CUserDisplay::OnscnTimer.ProcessForDisplay();
    CMessages::Display(true);
    CDarkel::DrawMessages();
    CGarages::PrintMessages();
    RenderFontBuffer();
}

void drawMenu()
{
    if (FrontEndMenuManager.m_bMenuActive)
        FrontEndMenuManager.DrawFrontEnd();
}

void Render2dStuffAfterFade()
{
    CHud::DrawAfterFade();

    CMessages::Display(false);
    RenderFontBuffer();
    CCredits::Render();
}

RsEventStatus AppEventHandler(RsEvent event, void *param)
{
    switch (event)
    {
    case rsINITIALIZE:
        CGame::InitialiseOnceBeforeRW();
        return RsInitialize() ? rsEVENTPROCESSED : rsEVENTERROR;

    case rsCAMERASIZE:
    {
        float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));
        CameraSize(Scene.camera, (RwRect *)param, ViewWindow, DEFAULT_ASPECTRATIO);
        return rsEVENTPROCESSED;
    }

    case rsRWINITIALIZE:
    {
        RwBool rt = Initialise3D(param);
        return rt ? rsEVENTPROCESSED : rsEVENTERROR;
    }

    case rsRWTERMINATE:
        CGame::ShutdownRenderWare();
        RsRwTerminate();
        return rsEVENTPROCESSED;

    case rsTERMINATE:
        CGame::FinalShutdown();
        return rsEVENTPROCESSED;

    case rsPLUGINATTACH:
        return PluginAttach() ? rsEVENTPROCESSED : rsEVENTERROR;

    default:
        return rsEVENTNOTPROCESSED;
    }
}
