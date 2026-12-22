// text.h, then Pad.h, ahead of Frontend.h (include order fitted to the original's layout, maintainer's ruling
// 2026-11-28 12:43Z, PC #3750): the original's copies of text.h's inlines come before Pad.h's (572d70-572d80, then
// 572d90), and of the two held header bodies Pad.h's CMousePointerStateHelper() (574330) comes out ahead of Frontend.h's
// GETTIMEINMILLISECONDS (574340). cl 13 writes held bodies in the order it parsed them, so Pad.h is read first
// (PC #4475)
#include "../Text/text.h"
#include "../Core/Pad.h"
#include "Frontend.h"
// ahead of what brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first
#include "../Core/Camera.h"
#include "Menus.h"
#include "../Audio/AEAudioUtility.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/RadioStations.h"
#include "../Control/cheat.h"
#include "../Core/Debug.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Control/script.h"
#include "../Core/zones.h"
#include "../Core/user.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Peds/PlayerPed.h"
#include "Radar.h"
#include "menusystem.h"
#include "hud.h"
#include "hud_colour.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
// Was FAKEMATCH PC #2915; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on PC #3296.
// It sits in Frontend.cpp's run of header inline copies (fm7), after Pad.h's GetRightMouseButtonJustDown, so it's most
// likely a header inline this file used. EmptyFrontendFunction2 is written as a free function with an invented name:
// nothing in the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
// (Its neighbour at 572d90 was CMousePointerStateHelper::Init's copy, Pad.h.) It's defined here, ahead of
// GenericGameStorage.h, as cl writes a function where its body is parsed: the original's run has
// CGenericGameStorage::GetSlot's copy (572eb0) after it (definition order fitted to the original's layout, untagged:
// maintainer's ruling 2026-11-28 12:43Z, PC #3750; PC #3751 wp5)
void EmptyFrontendFunction2() // real name unknown: an empty function nothing calls (was sub_572E90)
{
}
// Renderer.h isn't in the unit's precompiled header (precompiled_vtimer.h): its line is where the original's run has
// CRenderer::SetLodDistanceScale's copy (572ea0), after EmptyFrontendFunction2 and ahead of GetSlot
#include "../Core/Renderer.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../SaveLoad/pcsave.h"
#include "../Text/messages.h"
#include "../Vehicles/Vehicle.h"
#include "../skeleton/skeleton.h"
#include "../win/osw.h"
#include "../RwStuff/TexturePool.h"
#include <stdio.h>
#include <string.h>
#include "../Control/replay.h"

#include "../Core/Main.h"

// Android's strcasecmp calls, by the CRT's own name: General.h's strcasecmp is the old name, which only the
// original's files before AnimManager.cpp, its first direct reference, call (PC #3752)

#include "../Audio/AEUserRadioTrackManager.h"
#include "../Core/CodeOverlay.h"
#include "../SaveLoad/MemoryCard.h"
#include "../Renderer/mblur.h"
#include "../Renderer/credits.h"
#include "../jpeg/jpeg.h"

// 0x35B020 (invented name): the raster JPEG.PM unpacks the gallery's picture into and grabs the screen from
RwRaster *GetGalleryRaster();

// The numbers left bare in this file (PC #4452) are the menus' layout: places and sizes on the DEFAULT_HUD_WIDTH x
// DEFAULT_HUD_HEIGHT screen that StretchX/StretchY scale, font scales, CRGBA components and full alpha, and fade steps,
// each used once or twice; Android's Frontend.cpp writes them as literals too, so no name is known for them.
// Frontend.h names the ones the menus share (MENU_*, SLIDER_*).

// Android defines MousePointerStateHelper here, ahead of FrontEndMenuManager (the original's .bss has them in that order).
// Its empty constructor's copy is 574330.
// Android's: Camera.cpp and train.cpp read it, and the original has it first in the file's .bss (ba6728)
bool gbModelViewer;
CMousePointerStateHelper MousePointerStateHelper;
CMenuManager FrontEndMenuManager;

// the sprites' texture and mask names (0x8cdf28), Android's
// The PS2's (0x5F9E30): no mouse pointers (FrontEndSprites' size), and the controller picture
// (PrintController draws it) in the MP3 player's slot
char *FrontEndFilenames[SPRITEI_MOUSE_POINTER][2] = {
    {"arrow", "arrowA"},
    {"radio_playback", ""},
    {"radio_krose", ""},
    {"radio_KDST", ""},
    {"radio_bounce", ""},
    {"radio_SFUR", ""},
    {"radio_RLS", ""},
    {"radio_RADIOX", ""},
    {"radio_csr", ""},
    {"radio_kjah", ""},
    {"radio_mastersounds", ""},
    {"radio_WCTR", ""},
    {"CONTROLLER_PS2", "CONTROLLER_PS2A"},
    {"back2", ""},
    {"back3", ""},
    {"back4", ""},
    {"back5", ""},
    {"back6", ""},
    {"back7", ""},
    {"back8", ""},
    {"map", ""},
    {"back8_top", ""},
    {"back8_right", ""},
};


CMenuManager::CMenuManager()
{
    ScreenXOffset = 0;
    ScreenYOffset = 0;
    m_bActivateMenuForPadLoss = false;
    waypoint_blip = 0;
    bPauseWhenInWidescreen = false;
    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
    m_StatsScrollDirection = true;
    m_PrefsAudioOutputMode = AE_OUTPUT_MODE_STEREO;
    m_PrefsSfxVolume = VOLUME_MAX;
    m_PrefsMusicVolume = VOLUME_MAX;
    m_PrefsUseBass = true;
    m_PrefsAutoRetune = true;
    m_bWaitingForMapStreaming = false;
    m_bAllStreamingStuffLoaded = false;
    m_PrefsRadioStation = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_bUnusedSetFlag = true;
    m_UnusedIndex = -1;
    m_PrefsBrightness = BRIGHTNESS_DEFAULT;
    m_PrefsLOD = CRenderer::GetLodDistanceScale();
    m_KeyPressedCode = -1;
    bFrontEnd_ReloadObrTxtGxt = false;
    m_PrefsShowSubtitles = true;
    m_PrefsShowLegend = false;
    m_PrefsUseWideScreen = false;
    m_PrefsFrameLimiter = false;
    m_PrefsOnOffOption9 = true;
    m_PrefsOnOffOption10 = true;
    m_PrefsLanguage = LANGUAGE_ENGLISH;
    m_previousLanguage = LANGUAGE_ENGLISH;
    m_SystemLanguage = LANGUAGE_ENGLISH;
    m_bUnusedClearedFlag = false;
    m_PrefsUseVibration = true;
    m_PrefsDisplayHud = true;
    m_PrefsRadarMode = 0;
    for (UInt8 i = 0; i < NUM_MAP_LEGEND_GROUPS; i++)
        m_PrefsMapLegend[i] = true;
    m_DisplayControllerOnFoot = false;
    m_bDontDrawFrontEnd = false;
    m_bActivateMenuNextFrame = false;
    m_PrefsKeyboardLanguage = 1;
    m_bMenuActive = false;
    m_bIsSaveDone = false;
    WantsToLoad = false;
    m_bStartUpFrontEndRequested = false;
    // The PS2 initializes the map scale to 500.0 at 0x0023359C.
    NEW_MAP_SCALE = 500.0f;
    MAP_OFFSET_X = MAP_CENTRE_X;
    MAP_OFFSET_Y = MAP_CENTRE_Y;
}

// The PS2's (0x2335C0) clears the gallery's state and unlocks the zone the player's in, opens the map (or, with
// m_bEnteredViaGallery, screen 38) and reads the memory card's slots
void CMenuManager::Initialise()
{
    TimeToStopPadShaking = 0;
    recheckNumPhotos = true;
    m_bSlotInfoPopulated = 0;
    CurrentSelectedRealPhoto = 0;
    CurrentMaxRealPhotos = 0;
    CurrentMaxGalleryImages = 0;
    CurrentGallerySelected = 0;
    CTheZones::SetCurrentZoneAsUnlocked();
    TimeToStopPadShaking = 0;
    CCamera::m_bUseMouse3rdPerson = false;
    CurrentOption = 0;
    SelectedSlot = 0;
    BriefDisplay = NUM_BRIEFS_SHOWN - 1;
    NEW_MAP_SCALE = MAP_MAX_SCALE;

    float map_limit_top, map_limit_bottom, map_limit_left, map_limit_right;
    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);
    if (map_limit_left > 0.0f)
        MAP_OFFSET_X -= map_limit_left;
    if (map_limit_right < DEFAULT_HUD_WIDTH)
        MAP_OFFSET_X += DEFAULT_HUD_WIDTH - map_limit_right;
    if (map_limit_top > 0.0f)
        MAP_OFFSET_Y -= map_limit_top;
    if (map_limit_bottom < DEFAULT_HUD_HEIGHT)
        MAP_OFFSET_Y += DEFAULT_HUD_HEIGHT - map_limit_bottom;
    CRadar::SetMapCentreToPlayerCoords();

    CPad::StopPadsShaking();
    if (!m_bStartUpFrontEndRequested)
    {
        if (!m_bEnteredViaGallery)
        {
            SwitchToNewScreen(SCR_MAP);
            InOptionsMenu = false;
            m_StartScreenTab = 3;
        }
        else
        {
            SwitchToNewScreen(38);  // the PS2's screen 38, unnamed yet
            InOptionsMenu = true;
            m_StartScreenTab = 7;
        }
    }
    m_PrefsRadioStation = AudioEngine.GetCurrentRadioStationID();
    m_SysMenu = MENU_NONE;
    CFileMgr::SetDir("");
    TheMemoryCard.PopulateSlotInfo(0);
    CTimer::StartUserPause();
}

// The PS2's (0x233780) has no frontend_pc TXD, and its paths' separators are slashes
void CMenuManager::LoadAllTextures()
{
    int32 FrontEndTxdId = -1;

    if (TexturesLoaded)
        return;

    CTimer::Stop();
    CStreaming::MakeSpaceFor(FRONTEND1_TXD_SIZE);
    CStreaming::ImGonnaUseStreamingMemory();
    CGame::TidyUpMemory(false, true);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend1");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN1.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    CStreaming::MakeSpaceFor(FRONTEND2_TXD_SIZE);
    CStreaming::ImGonnaUseStreamingMemory();
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN2.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    TexturesLoaded = true;
    CTimer::Update();
}

// The PS2's (0x233960) has two TXDs to let go, and clears m_bAdjustingScreenPosition either way
void CMenuManager::UnloadTextures()
{
    int32 FrontEndTxdId;

    if (TexturesLoaded)
    {
        SwapTexturesRound(false);
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
        for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        TexturesLoaded = false;
    }
    m_bAdjustingScreenPosition = false;
}

void CMenuManager::SwapTexturesRound(bool8 loadMap)
{
    static bool8 TexturesSwapped;
    if (TexturesSwapped == loadMap)
        return;
    TexturesSwapped = loadMap;

    int32 FrontEndTxdId;

    // the PS2's tests loadMap alone (0x233a48)
    if (!loadMap)
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(FRONTEND2_TXD_SIZE);
        CStreaming::ImGonnaUseStreamingMemory();
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2");
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN2.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
        }
        CTxdStore::PopCurrentTxd();
        CStreaming::IHaveUsedStreamingMemory();
    }
    else
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(FRONTEND3_TXD_SIZE);
        CStreaming::ImGonnaUseStreamingMemory();
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend3");
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN3.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
        }
        CTxdStore::PopCurrentTxd();
        CStreaming::IHaveUsedStreamingMemory();
    }
}

// The PS2's (0x233C70) has no controls to set up again
void CMenuManager::InitialiseChangedLanguageSettings()
{
    if (bFrontEnd_ReloadObrTxtGxt)
    {
        bFrontEnd_ReloadObrTxtGxt = false;
        CTimer::Stop();
        Char MissionTextToReload[8];
        TheText.GetNameOfLoadedMissionText(MissionTextToReload);
        if (CGame::bMissionPackGame > 0)
            TheText.Load(true);
        else
            TheText.Load(false);
        if (MissionTextToReload[0])
            TheText.LoadMissionText(MissionTextToReload);
        CTimer::Update();

        if (m_SystemLanguage != LANGUAGE_FRENCH && m_SystemLanguage != LANGUAGE_GERMAN)
        {
            // the PS2's cases (0x233D08)
            switch (m_PrefsLanguage)
            {
            case LANGUAGE_ENGLISH:
            case LANGUAGE_ITALIAN:
            case LANGUAGE_SPANISH:
                CLocalisation::SetNormalGame();
                break;
            case LANGUAGE_FRENCH:
                CLocalisation::SetFrenchGame();
                break;
            case LANGUAGE_GERMAN:
                CLocalisation::SetNormalGame();
                break;
            }
        }
        if (m_SystemLanguage == LANGUAGE_FRENCH)
            CLocalisation::SetFrenchGame();
    }
}

// The PS2's (0x233d90): no quitting test or main screen to resolve, and the screen m_StartScreenTab picks
void CMenuManager::DrawFrontEnd()
{
    if (m_bDontDrawFrontEnd)
        return;

    CFont::SetAlphaFade(255.0f);
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    SetFrontEndRenderStates();
    if (CurrentOption == 0 && aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_PS2_SUBTITLE)
        CurrentOption = 1;
    if (!InOptionsMenu && !m_bStartUpFrontEndRequested)
    {
        switch (m_StartScreenTab)
        {
        case 1:
            CurrentScreen = SCR_GAME;
            break;
        case 2:
            CurrentScreen = SCR_BRIEF;
            break;
        case 3:
            CurrentScreen = SCR_MAP;
            break;
        case 4:
            CurrentScreen = SCR_STATS;
            break;
        case 5:
            CurrentScreen = 24;  // the PS2's controller screen
            break;
        case 6:
            CurrentScreen = SCR_AUDIO;
            break;
        case 7:
            CurrentScreen = SCR_GALLERY;
            break;
        case 8:
            CurrentScreen = SCR_DISPLAY;
            break;
        }
    }
    DrawBackground();
}

// The PS2's (0x233ED0): nothing while a pad's out (the no controller message is up instead), a background for each
// screen (screens 6, 37 and 39-54 have the eighth; screen 38 draws none), the map kept where the menu had it, and the
// helper text but on the memory card's screens
void CMenuManager::DrawBackground()
{
    uint8 backgroundToDraw;

    if (CheckControllerDisconnected(true))
    {
        m_bSlotInfoPopulated = 0;
        return;
    }

    if (!TexturesLoaded)
        return;

    switch (CurrentScreen)
    {
    case SCR_MAP:
        backgroundToDraw = 0;
        break;
    case SCR_BRIEF:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND2;
        break;
    case SCR_GALLERY:
    case 37:
    case 39:
    case 40:
    case 41:
    case 42:
    case 43:
    case 44:
    case 45:
    case 46:
    case 47:
    case 48:
    case 49:
    case 50:
    case 51:
    case 52:
    case 53:
    case 54:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND8;
        break;
    case SCR_GAME:
    case 32:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND3;
        break;
    case SCR_STATS:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND4;
        break;
    case 24:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND6;
        break;
    case SCR_AUDIO:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND5;
        break;
    case SCR_DISPLAY:
    default:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND7;
        break;
    }

    CRect BackGroundBox;
    if (backgroundToDraw)
    {
        switch (backgroundToDraw)
        {
        case SPRITEI_MENU_BACKGROUND2:
            BackGroundBox = CRect(DEFAULT_SCREEN_WIDTH - StretchX(325), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(325));
            break;
        case SPRITEI_MENU_BACKGROUND3:
            BackGroundBox = CRect(DEFAULT_SCREEN_WIDTH - StretchX(309), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(309));
            break;
        case SPRITEI_MENU_BACKGROUND4:
            BackGroundBox = CRect(DEFAULT_SCREEN_WIDTH - StretchX(256.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND5:
            BackGroundBox = CRect(DEFAULT_SCREEN_WIDTH / 2 - StretchX(128.0f), 0.0f,
                                  DEFAULT_SCREEN_WIDTH / 2 + StretchX(128.0f), StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND6:
            BackGroundBox = CRect(DEFAULT_SCREEN_WIDTH - StretchX(256.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND7:
            BackGroundBox = CRect(DEFAULT_SCREEN_WIDTH - StretchX(408.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f));
            break;
        case SPRITEI_MENU_BACKGROUND8:
            BackGroundBox = CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f));
            break;
        }
    }

    if (CurrentScreen != 38)
    {
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        if (backgroundToDraw)
            FrontEndSprites[backgroundToDraw].Draw(BackGroundBox, CRGBA(255, 255, 255, 255));
    }

    if (CurrentScreen == SCR_MAP)
    {
        // PrintMap moves the map: the menu keeps where it was
        float OldMapScale = NEW_MAP_SCALE;
        float OldMapOffsetX = MAP_OFFSET_X;
        float OldMapOffsetY = MAP_OFFSET_Y;
        PrintMap();
        NEW_MAP_SCALE = OldMapScale;
        MAP_OFFSET_X = OldMapOffsetX;
        MAP_OFFSET_Y = OldMapOffsetY;
    }

    DrawStandardMenus(true);

    if (CurrentScreen != SCR_SAVE_WARNING_SCR && CurrentScreen != SCR_DELETE_WARNING &&
        CurrentScreen != SCR_LOAD_WARNING && CurrentScreen != 29 && CurrentScreen != 40 && CurrentScreen != 42 &&
        CurrentScreen != 43 && CurrentScreen != 41 && CurrentScreen != 38)
        DisplayHelperTextPS2(0, false);
}

// The PS2's (0x2365B0, invented name): moves the gallery's selection the way it's going past the gallery file's EMPTY
// slots, turning at the ends
void CMenuManager::SkipEmptyGallerySlots(int8 direction)
{
    char tag[8];

    if (TheMemoryCard.PopulateSlotInfo(0) == 0)
        return;
    McChangeDirectory(0, SAVE_CARD_DIRECTORY);
    TheMemoryCard.PopulateFileTable(0, "*.DAT");
    strcpy(tag, "EMPTY");
    while (strncmp(tag, "EMPTY", 5) == 0 && TheMemoryCard.PopulateSlotInfo(0) != 0)
    {
        int32 file = McOpenFile(0, "GALLERY.DAT", SCE_RDONLY);
        if (file >= 0)
        {
            McSeek(file, CurrentGallerySelected * MC_GALLERY_PICTURE_SIZE + MC_GALLERY_PICTURE_SIZE - 5, 0);
            McRead(file, tag, 5);
            McCloseFile(file);
        }
        if (strncmp(tag, "EMPTY", 5) == 0)
        {
            CurrentGallerySelected += direction;
            if (CurrentGallerySelected < 0)
            {
                CurrentSelectedRealPhoto = 0;
                direction = 1;
                CurrentGallerySelected = 0;
            }
            if (CurrentGallerySelected > CurrentMaxGalleryImages - 1)
            {
                if (m_bEnteredViaGallery)
                    return;
                if (m_bFakeEnteredViaGallery)
                    return;
                direction = -1;
                CurrentSelectedRealPhoto = CurrentMaxRealPhotos - 1;
                CurrentGallerySelected = CurrentMaxGalleryImages - 1;
            }
        }
    }
}

// The PS2 pause menu draws its eight section headings in two centred rows.
void CMenuManager::RenderHeadingOptionsMenu(bool8)
{
    if (!(CurrentScreen == SCR_MAP || CurrentScreen == SCR_GALLERY || CurrentScreen == 38) || !InOptionsMenu)
    {
        if (!m_bEnteredViaGallery)
        {

            if (!m_bStartUpFrontEndRequested)
            {
                CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
                CFont::SetEdge(2);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                CFont::SetScaleLang(0.5f, 0.9f);
                CFont::SetOrientation(FO_LEFT);

                const float spacing = 20.0f;
                float firstRowWidth = spacing * 3.0f +
                    (CFont::GetStringWidth(TheText.Get("FEH_STA"), false, false) +
                     (CFont::GetStringWidth(TheText.Get("FEH_MAP"), false, false) +
                      (CFont::GetStringWidth(TheText.Get("FEH_LOA"), false, false) +
                       CFont::GetStringWidth(TheText.Get("FEH_BRI"), false, false))));
                float secondRowWidth = spacing * 3.0f +
                    (CFont::GetStringWidth(TheText.Get("FEH_DIS"), false, false) +
                     (CFont::GetStringWidth(TheText.Get("FEH_GAL"), false, false) +
                      (CFont::GetStringWidth(TheText.Get("FEH_CON"), false, false) +
                       CFont::GetStringWidth(TheText.Get("FEH_AUD"), false, false))));

                float loadX = (DEFAULT_SCREEN_WIDTH - firstRowWidth) / 2.0f;
                float controllerX = (DEFAULT_SCREEN_WIDTH - secondRowWidth) / 2.0f;
                float briefX = spacing + (loadX + CFont::GetStringWidth(TheText.Get("FEH_LOA"), false, false));
                float mapX = spacing + (briefX + CFont::GetStringWidth(TheText.Get("FEH_BRI"), false, false));
                float statsX = spacing + (mapX + CFont::GetStringWidth(TheText.Get("FEH_MAP"), false, false));
                float audioX = spacing + (controllerX + CFont::GetStringWidth(TheText.Get("FEH_CON"), false, false));
                float galleryX = spacing + (audioX + CFont::GetStringWidth(TheText.Get("FEH_AUD"), false, false));
                float displayX = spacing + (galleryX + CFont::GetStringWidth(TheText.Get("FEH_GAL"), false, false));
                CFont::GetStringWidth(TheText.Get("FEH_DIS"), false, false);

                // These lookups are present in retail even though their returned title is unused.
                switch (m_StartScreenTab)
                {
                case 2:
                    TheText.Get("FEH_BRI");
                    break;
                case 3:
                    TheText.Get("FEH_MAP");
                    break;
                case 4:
                    TheText.Get("FEH_STA");
                    break;
                case 5:
                    TheText.Get("FEH_CON");
                    break;
                case 6:
                    TheText.Get("FEH_AUD");
                    break;
                case 7:
                    TheText.Get("FEH_GAL");
                    break;
                case 8:
                    TheText.Get("FEH_DIS");
                    break;
                default:
                    TheText.Get("FEH_LOA");
                    break;
                }

                CFont::SetEdge(2);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));

                int firstRowY = DEFAULT_SCREEN_HEIGHT - 65;
                int secondRowY = firstRowY + 20;

                if (m_StartScreenTab == 1)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(loadX, static_cast<float>(firstRowY), TheText.Get("FEH_LOA"));

                if (m_StartScreenTab == 2)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(briefX, static_cast<float>(firstRowY), TheText.Get("FEH_BRI"));

                if (m_StartScreenTab == 3)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(mapX, static_cast<float>(firstRowY), TheText.Get("FEH_MAP"));

                if (m_StartScreenTab == 4)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(statsX, static_cast<float>(firstRowY), TheText.Get("FEH_STA"));

                if (m_StartScreenTab == 5)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(controllerX, static_cast<float>(secondRowY), TheText.Get("FEH_CON"));

                if (m_StartScreenTab == 6)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(audioX, static_cast<float>(secondRowY), TheText.Get("FEH_AUD"));

                if (m_StartScreenTab == 7)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(galleryX, static_cast<float>(secondRowY), TheText.Get("FEH_GAL"));

                if (m_StartScreenTab == 8)
                    CFont::SetColor(CRGBA(225, 225, 225, 255));
                else
                    CFont::SetColor(CRGBA(144, 98, 16, 255));
                CFont::PrintString(displayX, static_cast<float>(secondRowY), TheText.Get("FEH_DIS"));

                CFont::SetEdge(0);
            }

            if (m_bAdjustingScreenPosition)
            {
                CSprite2d::DrawRect(CRect(DEFAULT_SCREEN_WIDTH - 4.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT),
                                   CRGBA(225, 225, 225, 255));
                CSprite2d::DrawRect(CRect(0.0f, 0.0f, 4.0f, DEFAULT_SCREEN_HEIGHT), CRGBA(225, 225, 225, 255));
                CSprite2d::DrawRect(CRect(0.0f, DEFAULT_SCREEN_HEIGHT - 4.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT),
                                   CRGBA(225, 225, 225, 255));
                CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, 4.0f), CRGBA(225, 225, 225, 255));
            }
        }
    }
}

// The PS2's (0x234460): the gallery (PrintGallery) and its picture (screen 38, once the card answers) drawn from here,
// the questions' subtitles in the standard font, the save slots' names from the card, the PS2's options' values,
// three sliders, the page headers (RenderHeadingOptionsMenu) and the memory card screens' messages
void CMenuManager::DrawStandardMenus(bool8 DrawingCurrentScreen)
{
    float Y;
    Int32 OptionLoop;
    char *pMainString, *pExtraString;
    UInt32 PIXELSPERLINE = 29;

    Y = 0.0f;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetWrapx(DEFAULT_SCREEN_WIDTH - 10);
    CFont::SetRightJustifyWrap(10.0f);
    CFont::SetCentreSize(DEFAULT_SCREEN_WIDTH);

    if (CurrentScreen != 38)
        m_bSlotInfoPopulated = false;
    switch (CurrentScreen)
    {
    case SCR_STATS:
        PrintStats();
        break;
    case SCR_AUDIO:
        if (DrawingCurrentScreen)
            PrintRadioStationList();
        break;
    case SCR_BRIEF:
        PrintBrief();
        break;
    case SCR_GALLERY:
        PrintGallery();
        break;
    case 38:  // the gallery's picture, drawn once the card's there
        if (!m_bSlotInfoPopulated && TheMemoryCard.PopulateSlotInfo(0) != 0)
        {
            PrintGalleryPicture();
            m_bSlotInfoPopulated = true;
        }
        break;
    }

    if (DrawingCurrentScreen && aScreens[CurrentScreen].m_szTitle[0] != '\0')
    {
        if (!((CurrentScreen == SCR_MAP || CurrentScreen == SCR_GALLERY || CurrentScreen == 38) && InOptionsMenu))
        {
            CFont::SetOrientation(FO_LEFT);
            CFont::SetFontStyle(FO_FONT_STYLE_BANK);
            CFont::SetScale(StretchX(1.7f), StretchY(3.1f));
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
            CFont::PrintString(StretchX(MENU_TITLE_X), StretchY(MENU_TITLE_Y), TheText.Get(aScreens[CurrentScreen].m_szTitle));
        }
    }

    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_PS2_SUBTITLE)
    {
        CFont::SetWrapx(DEFAULT_SCREEN_WIDTH - 40);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetScaleLang(StretchX(0.7f * 0.7f), StretchY(1.2f));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(CRGBA(74, 90, 107, 255));
        switch (CurrentScreen)
        {
        case SCR_SAVEGAMEPROCEED:
            switch (CGenericGameStorage::GetSlot(SelectedSlot))
            {
            case SLOT_FILLED:
                pMainString = TheText.Get("FESZ_QO");
                break;
            case SLOT_CORRUPTED:
                pMainString = TheText.Get("FESZ_QC");
                break;
            default:
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
                break;
            }
            break;
        case SCR_SURETOLOAD:
            pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        case SCR_SURETODELETE:
            pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        default:
            pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        }
        CFont::PrintString(StretchX(MENU_SUBTITLE_X), StretchY(MENU_SUBTITLE_Y), pMainString);
        CFont::SetWrapx(DEFAULT_SCREEN_WIDTH - 10);
        CFont::SetRightJustifyWrap(10.0f);
    }

    int16 ArrowPosition = 0;
    Int32 starting_count;
    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_PS2_SUBTITLE)
        starting_count = 1;
    else
        starting_count = 0;
    for (OptionLoop = 0; OptionLoop < NUM_MENU_ENTRIES; OptionLoop++)
    {
        pExtraString = NULL;

        // the PS2's save slots are text types 2 to 9 (ProcessUserInput)
        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= 2 &&
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= 9)
        {
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(1);
            CFont::SetScale(StretchX(0.7f * 0.6f), StretchY(0.95f));
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        }
        else
        {
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        }

        if (OptionLoop == CurrentOption && InOptionsMenu)
            CFont::SetColor(CRGBA(172, 203, 241, 255));
        else
            CFont::SetColor(CRGBA(74, 90, 107, 255));

        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAlign[0])
        {
        case MENU_ALIGN_LEFT:
            CFont::SetOrientation(FO_LEFT);
            break;
        case MENU_ALIGN_RIGHT:
            CFont::SetOrientation(FO_RIGHT);
            break;
        case MENU_ALIGN_CENTRE:
        default:
            CFont::SetOrientation(FO_CENTRE);
            break;
        }

        // the mission packs' entries are text type 37 on the PS2
        if ((aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX == 0 &&
             aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY == 0) ||
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == 37)
        {
            if (OptionLoop == 0 || (OptionLoop == 1 && starting_count == 1))
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MENU_OPTION_START_X;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY = MENU_OPTION_START_Y;
            }
            else
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX =
                    aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nX;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY =
                    aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nY + MENU_OPTION_SPACING;
            }
        }

        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENU_PS2_SUBTITLE &&
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName[0] != '\0')
        {
            ArrowPosition = 0;
            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= 2 &&
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= 9)
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MENU_SLOT_X;
                CFont::SetOrientation(FO_LEFT);

                // the save's name less its last two characters, with "..." after a long one, and the card's date
                pMainString = NULL;
                if (CGenericGameStorage::GetSlot(OptionLoop - 1) == SLOT_FILLED)
                {
                    sprintf(gString, "%s", GxtCharToAscii(CGenericGameStorage::GetNameOfSavedGame(OptionLoop - 1), 3));
                    gString[strlen(gString) - 2] = '\0';
                    AsciiToGxtChar(gString, gGxtString);
                    pMainString = gGxtString;
                    if (GxtCharStrlen(pMainString) >= 24)
                    {
                        AsciiToGxtChar("...", gGxtString2);
                        GxtCharStrcat(pMainString, gGxtString2);
                    }
                    pExtraString = TheMemoryCard.GetSlotSaveDate(OptionLoop - 1);
                }
                else if (CGenericGameStorage::GetSlot(OptionLoop - 1) == SLOT_CORRUPTED)
                    pMainString = TheText.Get("FESZ_CS");

                if (pMainString == NULL || !pMainString[0])
                {
                    sprintf(gString, "FEM_SL%d", OptionLoop);
                    CFont::SetOrientation(FO_CENTRE);
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MENU_OPTION_START_X;
                    pMainString = TheText.Get(gString);
                    ArrowPosition = StretchX(MENU_ARROW_GAP);
                }
            }
            else if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == 37)
            {
                if (MissionPack[OptionLoop - MENU_FIRST_MISSION_PACK_ENTRY].id > 0)
                {
                    AsciiToGxtChar(MissionPack[OptionLoop - MENU_FIRST_MISSION_PACK_ENTRY].name, gGxtString);
                    pMainString = gGxtString;
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction = 33;  // the PS2's pack choice
                }
                else
                {
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction = MENUOPT_PS2_SKIP;
                    pMainString = NULL;
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY =
                        aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nY;
                }
            }
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName);

            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
            case 35:  // the audio output (0x234F74)
                switch (m_PrefsAudioOutputMode)
                {
                case 0:
                    pExtraString = TheText.Get("FEA_MON");
                    break;
                case 1:
                    pExtraString = TheText.Get("FEA_ST");
                    break;
                case 2:
                    pExtraString = TheText.Get("FEA_DPL");
                    break;
                }
                break;
            case MENUOPT_PS2_AUTO_RETUNE:
                if (m_PrefsAutoRetune)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PS2_ONOFF_BASS:
                if (m_PrefsUseBass)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case 19:  // the radio station
                pExtraString = (char *)AudioEngine.GetRadioStationName(m_PrefsRadioStation);
                break;
            case MENUOPT_PS2_ONOFF_BLUR:
                if (CMBlur::BlurOn)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PS2_ONOFF_LEGEND:
                if (m_PrefsShowLegend)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PS2_ONOFF_SUBTITLES:
                if (m_PrefsShowSubtitles)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PS2_ONOFF_WIDESCREEN:
                if (m_PrefsUseWideScreen)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case 31:  // the language
                switch (m_PrefsLanguage)
                {
                case LANGUAGE_ENGLISH:
                    pExtraString = TheText.Get("FEL_ENG");
                    break;
                case LANGUAGE_FRENCH:
                    pExtraString = TheText.Get("FEL_FRE");
                    break;
                case LANGUAGE_GERMAN:
                    pExtraString = TheText.Get("FEL_GER");
                    break;
                case LANGUAGE_ITALIAN:
                    pExtraString = TheText.Get("FEL_ITA");
                    break;
                case LANGUAGE_SPANISH:
                    pExtraString = TheText.Get("FEL_SPA");
                    break;
                }
                break;
            case 29:  // the radar's mode
                switch (m_PrefsRadarMode)
                {
                case RADAR_MODE_MAP_AND_BLIPS:
                    pExtraString = TheText.Get("FED_RDM");
                    break;
                case RADAR_MODE_BLIPS_ONLY:
                    pExtraString = TheText.Get("FED_RDB");
                    break;
                case RADAR_MODE_OFF:
                    pExtraString = TheText.Get("FEM_OFF");
                    break;
                }
                break;
            case MENUOPT_PS2_HUD_MODE:
                if (m_PrefsDisplayHud)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PS2_ONOFF_CONTDISPLAY:
                if (m_DisplayControllerOnFoot)
                    pExtraString = TheText.Get("FEC_ONF");
                else
                    pExtraString = TheText.Get("FEC_INC");
                break;
            case MENUOPT_PS2_ONOFF_VIBRATION:
                if (m_PrefsUseVibration)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PS2_ONOFF_INVERT_CONTROLS:
                if (!CPad::bInvertLook4Pad)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case 9:  // m_PrefsOnOffOption9's
                if (m_PrefsOnOffOption9)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case 10:  // m_PrefsOnOffOption10's
                if (m_PrefsOnOffOption10)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            }

            if (pMainString)
                CFont::PrintString(StretchX(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX),
                                   StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY), pMainString);

            if (pExtraString)
            {
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(1);
                CFont::SetOrientation(FO_RIGHT);
                if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= 2 &&
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= 9)
                    CFont::SetScale(StretchX(0.35f), StretchY(0.95f));
                else if (CurrentScreen == SCR_AUDIO && OptionLoop == 5)
                    CFont::SetScale(StretchX(0.56f), StretchY(1.0f));
                else
                    CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
                CFont::PrintString(DEFAULT_SCREEN_WIDTH - StretchX(MENU_VALUE_RIGHT_MARGIN),
                                   StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY), pExtraString);
            }

            if (pMainString && OptionLoop == CurrentOption)
            {
                if (CurrentScreen != SCR_MAP && CurrentScreen != SCR_GALLERY && CurrentScreen != SCR_BRIEF)
                {
                    if (!ArrowPosition)
                    {
                        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAlign[0])
                        {
                        case MENU_ALIGN_LEFT:
                            ArrowPosition =
                                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX - StretchX(MENU_ARROW_GAP);
                            break;
                        case MENU_ALIGN_RIGHT:
                            ArrowPosition =
                                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX + StretchX(MENU_ARROW_GAP);
                            break;
                        case MENU_ALIGN_CENTRE:
                        default:
                            ArrowPosition = aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX -
                                            StretchX(MENU_ARROW_GAP + CFont::GetStringWidth(pMainString, true, false) / 2);
                            break;
                        }
                    }
                    if (InOptionsMenu && CurrentScreen != SCR_LOAD_WARNING && CurrentScreen != SCR_DELETE_WARNING &&
                        CurrentScreen != SCR_SAVE_WARNING_SCR)
                        FrontEndSprites[SPRITEI_MENU_ARROW].Draw(
                            CRect(ArrowPosition,
                                  aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY - StretchX(5.0f),
                                  StretchX(32.0f) + ArrowPosition,
                                  aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY + StretchX(47.0f)),
                            CRGBA(255, 255, 255, 255));
                }
            }

            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
            case MENUOPT_PS2_SLIDER_BRIGHTNESS:
                DisplaySlider(StretchX(SLIDER_X), StretchY(130.0f), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT),
                              StretchX(SLIDER_LENGTH), m_PrefsBrightness / BRIGHTNESS_MAX, StretchX(SLIDER_SEGMENT_WIDTH));
                break;
            case MENUOPT_PS2_SLIDER_MUSICVOLUME:
                DisplaySlider(StretchX(SLIDER_X), StretchY(125.0f), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT),
                              StretchX(SLIDER_LENGTH), m_PrefsMusicVolume / (float)VOLUME_MAX, StretchX(SLIDER_SEGMENT_WIDTH));
                break;
            case MENUOPT_PS2_SLIDER_SFXVOLUME:
                DisplaySlider(StretchX(SLIDER_X), StretchY(155.0f), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT),
                              StretchX(SLIDER_LENGTH), m_PrefsSfxVolume / (float)VOLUME_MAX, StretchX(SLIDER_SEGMENT_WIDTH));
                break;
            }

            if (pMainString)
                Y += CFont::GetNumberLines(60.0f, Y, pMainString) * PIXELSPERLINE;

            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction == 19)
                Y += 70.0f;
        }
    }

    RenderHeadingOptionsMenu(DrawingCurrentScreen);  // the page headers (0x2420F0)

    // the memory card's busy screens
    switch (CurrentScreen)
    {
    case 40:
    case SCR_SAVE_WARNING_SCR:
        MessageScreen("FESZ_WR", true, false);
        break;
    case 43:
        MessageScreen("FELD_WR", true, false);
        break;
    case 41:
        MessageScreen("FEG_RPG", true, false);
        break;
    case 42:
    case SCR_DELETE_WARNING:
        MessageScreen("FEDL_WR", true, false);
        break;
    case 24:
        PrintController();
        break;
    case 29:
        MessageScreen("FES_CFM", true, false);
        break;
    }
}

void CMenuManager::PrintRadioStationList()
{
    // the PS2's places and sizes (0x235C80)
    for (uint8 c = RS_CLASSIC_HIP_HOP; c <= RS_OFF - 1; c++)
    {
        if (m_PrefsRadioStation != c)
            FrontEndSprites[c].Draw(StretchX(52 * (c - 1) + 44), StretchY(294.0f), StretchX(40.0f), StretchY(40.0f),
                                    CRGBA(255, 255, 255, 70));
    }
    if (m_PrefsRadioStation > 0 && m_PrefsRadioStation < RS_OFF)
        FrontEndSprites[m_PrefsRadioStation].Draw(StretchX(52 * (m_PrefsRadioStation - 1) + 32), StretchY(284.0f),
                                                  StretchX(65.0f), StretchY(65.0f), CRGBA(255, 255, 255, 255));
}

// PC only: Android's is empty. The current category's stats scroll up the screen (m_StatsScrollDirection picks the way, m_StatsScrollSpeed
// the speed) and fade in and out at the edges, with the criminal rating above them
void CMenuManager::PrintStats()
{
    static uint8 OldStatCategory = 15;
    static float StatScroll = STATS_SCROLL_START;
    static UInt32 LastScrollTime;

    // the PS2's (0x235E60) goes back to the first category past the last
    if (CurrentOption >= NUM_STATS_CATEGORIES)
        CurrentOption = 0;
    if (OldStatCategory != CurrentOption)
    {
        StatScroll = STATS_SCROLL_START;
        OldStatCategory = CurrentOption;
    }

    Int32 i;
    Int32 NumLines = CStats::ConstructStatLine(STATS_COUNT_LINES, CurrentOption);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetScale(StretchX(0.3f), StretchY(0.75f));

    if (CTimer::m_snTimeInMillisecondsPauseMode - LastScrollTime > STATS_SCROLL_TIME)
    {
        if (m_StatsScrollSpeed > 0.0f)
        {
            if (m_StatsScrollDirection)
                StatScroll += StretchY(STATS_SCROLL_STEP) / m_StatsScrollSpeed;
            else
                StatScroll -= StretchY(STATS_SCROLL_STEP) / m_StatsScrollSpeed;
        }
        LastScrollTime = CTimer::m_snTimeInMillisecondsPauseMode;
    }

    for (i = 0; i < NumLines; i++)
    {
        float fAlpha;
        float y = StretchY(STATS_LINE_SPACING) * i + StretchY(STATS_TOP) - StatScroll;
        // the lines wrap round, with a gap of seven lines
        while (y < StretchY(STATS_TOP))
            y += StretchY((NumLines + STATS_GAP_LINES) * STATS_LINE_SPACING);
        while (y > DEFAULT_SCREEN_HEIGHT - StretchY(STATS_TOP))
            y -= StretchY((NumLines + STATS_GAP_LINES) * STATS_LINE_SPACING);

        fAlpha = 0.0f;
        if (y > StretchY(STATS_TOP) && y < StretchY(STATS_BOTTOM))
        {
            CStats::ConstructStatLine(i, CurrentOption);
            if (gGxtString[0] == '\0')
                y -= StretchY(37.0f);

            if (y < StretchY(STATS_FADE_OUT_END) && y > StretchY(STATS_FADE_OUT_START))
                fAlpha = (StretchY(STATS_FADE_OUT_END) - y) * STATS_FADE_RATE;
            if (y > StretchY(STATS_FADE_IN_START) && y < StretchY(STATS_FADE_IN_END))
                fAlpha = (y - StretchY(STATS_FADE_IN_START)) * STATS_FADE_RATE;
            if (y >= StretchY(STATS_FADE_IN_END) && y <= StretchY(STATS_FADE_OUT_START))
                fAlpha = 255.0f;
            if (fAlpha > 255.0f)
                fAlpha = 255.0f;

            CFont::SetDropColor(CRGBA(0, 0, 0, (uint8)fAlpha));
            CFont::SetEdge(1);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetColor(CRGBA(225, 225, 225, (uint8)fAlpha));
            CFont::PrintString(StretchX(STATS_X), y, gGxtString);
            if (!CStats::m_ThisStatIsABarChart)
            {
                CFont::SetColor(CRGBA(172, 203, 241, (uint8)fAlpha));
                CFont::PrintString(StretchX(STATS_X), StretchY(17.0f) + y, gGxtString2);
            }
            else
            {
                CSprite2d::DrawBarChart(StretchX(400.0f), StretchY(17.0f) + y,
                                        (DEFAULT_SCREEN_WIDTH / DEFAULT_HUD_WIDTH) * 100.0f,
                                        (DEFAULT_SCREEN_HEIGHT / DEFAULT_HUD_HEIGHT) * 10.0f,
                                        CMaths::Min(CStats::GetStatValue(CStats::m_ThisStatIsABarChart) / 1000.0f * 100.0f, 1000.0f), 0, false,
                                        true, CRGBA(172, 203, 241, (uint8)fAlpha), CRGBA(0, 0, 0, 0));
            }
        }
    }

    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
    CFont::SetScale(StretchX(0.6f), StretchY(0.8f));
    CFont::SetOrientation(FO_CENTRE);
    char RatingNumber[80];
    sprintf(gString, "%d", CStats::FindCriminalRatingNumber());
    AsciiToGxtChar(gString, RatingNumber);
    GxtCharStrcpy(gGxtString, (char *)CStats::FindCriminalRatingString());
    CFont::PrintString(StretchX(STATS_X), StretchY(40.0f), gGxtString);
    CFont::PrintString(StretchX(STATS_X), StretchY(57.0f), RatingNumber);
}

// The PS2's (0x236760, invented name): the gallery. Outside its options (InOptionsMenu) the number of photos on the
// card, or why there are none; inside them the photo picked (CurrentGallerySelected, past the gallery file's EMPTY
// slots), read off the card by JPEG.PM, in a frame with its number. Once it's up the pads are polled here until the
// player moves on: start resumes the game, triangle (or the pad or card going) leaves the photo, cross opens the
// photo's options, circle deletes it, left and right (and the shoulders, ten at a time) go through the photos
void CMenuManager::PrintGallery()
{
    static int32 LoadedPhoto = FRONTEND_NONE;  // invented name: the photo on screen
    static bool8 bPhotoRead;  // invented name
    static bool8 bPhotoShown;  // invented name: the frame's drawn, waiting for the pad
    static bool8 bReadOK;  // invented name: cleared when reading the card fails
    static int8 ScrollRepeat;  // invented name: the photos the shoulders still have to go through
    static bool8 bPleaseWaitShown;  // invented name

    if (!InOptionsMenu)
    {
        if (bPhotoRead)
            bPhotoRead = false;
        ReloadImageTime = 0;
        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetJustify(true);
        CFont::SetWrapx(DEFAULT_SCREEN_WIDTH - StretchX(100.0f));
        CFont::SetColor(CRGBA(74, 90, 107, 255));
        CFont::SetEdge(0);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetScale(StretchX(0.7f * 0.6f), StretchY(0.8f));
        CFont::PrintString(StretchX(100.0f), StretchY(230.0f), TheText.Get("FEG_HOW"));
        CFont::SetJustify(false);
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetCentreSize(500.0f);
        if (PollMemoryCardSlotInfo(0) == false || PollMemoryCardSlotInfo(0) == 1)
        {
            CurrentMaxGalleryImages = 0;
            CurrentGallerySelected = 0;
            CurrentMaxRealPhotos = 0;
            CurrentSelectedRealPhoto = 0;
            CFont::SetCentreSize(430.0f);
            CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
            CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
            CFont::SetColor(CRGBA(74, 90, 107, 255));
            if (PollMemoryCardSlotInfo(0) == false)
                CFont::PrintString(StretchX(320.0f), StretchY(150.0f), TheText.Get("FES_NOC"));
            else
                CFont::PrintString(StretchX(320.0f), StretchY(150.0f), TheText.Get("FES_NOF"));
            recheckNumPhotos = true;
        }
        else if (!bPleaseWaitShown && recheckNumPhotos)
        {
            // counting the photos takes a while
            if ((uint32)TheMemoryCard.GetNumberOfGalleryPictures(0) > 20)
            {
                CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
                CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
                CFont::SetScale(StretchX(0.56f), StretchY(1.0f));
                CFont::PrintString(StretchX(320.0f), StretchY(168.0f), TheText.Get("FEM_PWT"));
            }
            bPleaseWaitShown = true;
        }
        else
        {
            bPleaseWaitShown = false;
            if (recheckNumPhotos)
            {
                CurrentMaxGalleryImages = TheMemoryCard.GetNumberOfGalleryPictures(0);
                CurrentMaxRealPhotos = CountGalleryPhotos();
                CurrentGallerySelected = CurrentMaxGalleryImages;
                CurrentSelectedRealPhoto = CurrentMaxRealPhotos;
                recheckNumPhotos = false;
            }
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            sprintf(gString, "%d", CurrentMaxRealPhotos);
            AsciiToGxtChar(gString, gGxtString);
            CFont::SetScale(StretchX(2.1f), StretchY(3.0f));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
            CFont::PrintString(StretchX(320.0f), StretchY(150.0f), gGxtString);
        }
        ReloadImageTime = CTimer::m_snTimeInMillisecondsPauseMode;
        bPhotoRead = true;
        bPhotoShown = true;
        bReadOK = true;
        ScrollRepeat = 0;
        return;
    }

    Int32 top = StretchY(60.0f);
    Int32 bottom = DEFAULT_SCREEN_HEIGHT - StretchY(60.0f);
    Int32 left = StretchX(60.0f);
    Int32 right = DEFAULT_SCREEN_WIDTH - StretchX(60.0f);

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
    // the photo picked is read again after two seconds
    if (CTimer::m_snTimeInMillisecondsPauseMode - ReloadImageTime > 2000)
    {
        if (CurrentGallerySelected != LoadedPhoto)
            bPhotoRead = false;
        ReloadImageTime = CTimer::m_snTimeInMillisecondsPauseMode;
    }
    if (bPhotoShown)
    {
        SmallMessageScreen("FELD_WR", false, false);
        RenderFontBuffer();
    }

    bool bNewPhoto = false;  // invented name: the slot past the last photo, for a new one (GAL_SES)
    if (!bPhotoRead)
    {
        if (recheckNumPhotos)
        {
            CurrentMaxRealPhotos = CountGalleryPhotos();
            CurrentMaxGalleryImages = TheMemoryCard.GetNumberOfGalleryPictures(0);
        }
        if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
        {
            CurrentMaxRealPhotos++;
            CurrentMaxGalleryImages++;
        }
        if (CurrentMaxGalleryImages < CurrentGallerySelected)
            CurrentGallerySelected = CurrentMaxGalleryImages;

        if (CurrentMaxGalleryImages == 0 || PollMemoryCardSlotInfo(0) == false)
        {
            recheckNumPhotos = true;
            CurrentGallerySelected = 0;
            CurrentMaxGalleryImages = 0;
            SwapTexturesRound(false);
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
            FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                CRGBA(255, 255, 255, 255));
            if (m_bEnteredViaGallery)
            {
                SwitchToNewScreen(50);
                InOptionsMenu = true;
            }
            else
                InOptionsMenu = false;
            return;
        }

        if (!(m_bEnteredViaGallery || m_bFakeEnteredViaGallery) || CurrentSelectedRealPhoto < CurrentMaxRealPhotos - 1)
        {
            if (CurrentGallerySelected > LoadedPhoto)
                SkipEmptyGallerySlots(1);
            else if (CurrentGallerySelected < LoadedPhoto)
                SkipEmptyGallerySlots(-1);

            if (CurrentMaxGalleryImages == 0 || TheMemoryCard.PopulateSlotInfo(0) == 0)
            {
                recheckNumPhotos = true;
                CurrentGallerySelected = 0;
                CurrentMaxGalleryImages = 0;
                SwapTexturesRound(false);
                CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                    CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                    CRGBA(255, 255, 255, 255));
                bPhotoShown = false;
                LoadedPhoto = FRONTEND_NONE;
                bPhotoRead = false;
                if (!bReadOK)
                {
                    JumpToGenericMessageScreen(37, "FEH_GAL", "FES_LCE");
                    InOptionsMenu = true;
                }
                else if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
                {
                    SwitchToNewScreen(44);
                    InOptionsMenu = true;
                }
                else
                    InOptionsMenu = false;
                bReadOK = false;
                return;
            }

            bNewPhoto = false;
            LoadCodeOverlay("jpeg.pm", _overlay_load);
            if (!JPegDecompressToVramFromMemoryCard(GetGalleryRaster(), "GALLERY.DAT", CurrentGallerySelected))
            {
                SwapTexturesRound(false);
                CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                    CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                    CRGBA(255, 255, 255, 255));
                bPhotoShown = false;
                LoadedPhoto = FRONTEND_NONE;
                bPhotoRead = false;
                if (!bReadOK)
                {
                    JumpToGenericMessageScreen(37, "FEH_GAL", "FES_LCE");
                    InOptionsMenu = true;
                }
                else if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
                {
                    SwitchToNewScreen(44);
                    InOptionsMenu = true;
                }
                else
                    InOptionsMenu = false;
                bReadOK = false;
            }
            ForgetCodeOverlay();
            LoadCodeOverlay("mc.pm", _overlay_load);
        }
        else
        {
            bNewPhoto = true;
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(20, 20, 20, 255));
            SmallMessageScreen("GAL_SES", false, false);
        }
        bPhotoShown = false;
        bPhotoRead = true;
        bReadOK = true;
        LoadedPhoto = CurrentGallerySelected;
    }

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, top), CRGBA(0, 0, 0, 255));
    CSprite2d::DrawRect(CRect(0.0f, bottom, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
    CSprite2d::DrawRect(CRect(0.0f, 0.0f, left, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
    CSprite2d::DrawRect(CRect(right, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));

    CSprite2d::DrawRect(CRect(left - 4, top - 4, right + 4, top - 1), CRGBA(100, 100, 100, 255));
    CSprite2d::DrawRect(CRect(left - 4, bottom + 1, right + 4, bottom + 4), CRGBA(100, 100, 100, 255));
    CSprite2d::DrawRect(CRect(left - 4, top - 4, left - 1, bottom + 4), CRGBA(100, 100, 100, 255));
    CSprite2d::DrawRect(CRect(right + 1, top - 4, right + 4, bottom + 4), CRGBA(100, 100, 100, 255));

    FrontEndSprites[SPRITEI_MENU_BACKGROUND8_A].Draw(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, top - 4),
                                                     CRGBA(255, 255, 255, 255));
    FrontEndSprites[SPRITEI_MENU_BACKGROUND8_B].Draw(
        CRect(right + 4, top - 4, DEFAULT_SCREEN_WIDTH, (float)(top - 4) + StretchY(113.0f)), CRGBA(255, 255, 255, 255));

    if (!bPhotoShown)
    {
        DisplayHelperTextPS2(!bNewPhoto, false);
        CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
        CFont::SetWrapx(DEFAULT_SCREEN_WIDTH);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetScale(StretchX(0.8f), StretchY(0.8f));
        CFont::SetColor(CRGBA(225, 225, 225, 255));
        CFont::SetEdge(2);
        CFont::SetOrientation(FO_RIGHT);
        if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
            sprintf(gString, "%d/%d", MIN(CurrentSelectedRealPhoto + 1, CurrentMaxRealPhotos), CurrentMaxRealPhotos);
        else
            sprintf(gString, "%d/%d (%d)", MIN(CurrentSelectedRealPhoto + 1, CurrentMaxRealPhotos), CurrentMaxRealPhotos,
                    CurrentMaxGalleryImages);
        AsciiToGxtChar(gString, gGxtString);
        CFont::PrintString(right - 30, bottom - 30, gGxtString);
    }

    // the photo's up: the pads are read here until it's left
    bool8 bDone = false;  // invented name
    if (bPhotoShown)
    {
        while (!bDone)
        {
            CPad::UpdatePads();
            CTimer::Update();
            if (bReadOK)
            {
                // start: back to the game
                if (CPad::GetPad(0)->StartJustDown())
                {
                    SwapTexturesRound(false);
                    CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                    FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                        CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                        CRGBA(255, 255, 255, 255));
                    bPhotoShown = false;
                    LoadedPhoto = FRONTEND_NONE;
                    bDone = true;
                    bPhotoRead = false;
                    bReadOK = false;
                    InOptionsMenu = false;
                    recheckNumPhotos = true;
                    ScrollRepeat = 0;
                    m_bDontDrawFrontEnd = true;
                }
                // triangle, or the pad or the card gone: out of the photo
                if (CPad::GetPad(0)->ButtonTriangleJustDown() || CPad::bPadNotConnected[0] || CPad::bPadNotConnected[1] ||
                    CPad::bPadLost[0] || CPad::bPadLost[1] || PollMemoryCardSlotInfo(50) == false)
                {
                    if (CPad::GetPad(0)->ButtonTriangleJustDown())
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                    SwapTexturesRound(false);
                    CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                    FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                        CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                        CRGBA(255, 255, 255, 255));
                    bPhotoShown = false;
                    recheckNumPhotos = true;
                    LoadedPhoto = FRONTEND_NONE;
                    bPhotoRead = false;
                    if (!bReadOK)
                    {
                        JumpToGenericMessageScreen(37, "FEH_GAL", "FES_LCE");
                        InOptionsMenu = true;
                    }
                    else if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
                    {
                        SwitchToNewScreen(44);
                        InOptionsMenu = true;
                    }
                    else
                    {
                        recheckNumPhotos = true;
                        InOptionsMenu = false;
                    }
                    bReadOK = false;
                    bDone = true;
                    ScrollRepeat = 0;
                }
                // cross: the photo's options, or a new photo's
                if (CPad::GetPad(0)->ButtonCrossJustDown() && !ScrollRepeat)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    SwapTexturesRound(false);
                    CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                    FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                        CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                        CRGBA(255, 255, 255, 255));
                    bPhotoShown = false;
                    LoadedPhoto = FRONTEND_NONE;
                    bPhotoRead = false;
                    bReadOK = false;
                    ScrollRepeat = 0;
                    if (!m_bEnteredViaGallery && !m_bFakeEnteredViaGallery)
                        SwitchToNewScreen(45);
                    else if (CurrentSelectedRealPhoto < CurrentMaxRealPhotos - 1 && !bNewPhoto)
                        SwitchToNewScreen(54);
                    else
                    {
                        CurrentGallerySelected = FindFreeGalleryPhotoSlot();
                        SwitchToNewScreen(40);
                    }
                    bDone = true;
                    InOptionsMenu = true;
                }
                // circle: delete the photo
                if (!bNewPhoto && !ScrollRepeat && !m_bEnteredViaGallery && !m_bFakeEnteredViaGallery && CPad::GetPad(0)->ButtonCircleJustDown())
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    SwapTexturesRound(false);
                    CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                    FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                        CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                        CRGBA(255, 255, 255, 255));
                    SwitchToNewScreen(48);
                    InOptionsMenu = true;
                    bDone = true;
                    bPhotoShown = false;
                    LoadedPhoto = FRONTEND_NONE;
                    bPhotoRead = false;
                    bReadOK = false;
                    ScrollRepeat = 0;
                }
            }
            else if (PollMemoryCardSlotInfo(50) == false)
            {
                SwapTexturesRound(false);
                CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                    CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                    CRGBA(255, 255, 255, 255));
                bPhotoShown = false;
                recheckNumPhotos = true;
                LoadedPhoto = FRONTEND_NONE;
                bPhotoRead = false;
                ScrollRepeat = 0;
                if (!bReadOK)
                {
                    JumpToGenericMessageScreen(37, "FEH_GAL", "FES_LCE");
                    InOptionsMenu = true;
                }
                else if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
                {
                    SwitchToNewScreen(44);
                    InOptionsMenu = true;
                }
                else
                {
                    recheckNumPhotos = true;
                    InOptionsMenu = false;
                }
                bReadOK = false;
                return;
            }

            bool8 bMoved = false;  // invented name
            if (CheckFrontEndLeftInput() || ScrollRepeat < 0)
            {
                if (ScrollRepeat < 0)
                    ScrollRepeat++;
                else
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                if (CurrentSelectedRealPhoto > 0)
                {
                    bMoved = true;
                    CurrentGallerySelected--;
                    CurrentSelectedRealPhoto--;
                }
            }
            if (CheckFrontEndRightInput() || ScrollRepeat > 0)
            {
                if (ScrollRepeat > 0)
                    ScrollRepeat--;
                else
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                if (CurrentSelectedRealPhoto + 1 < CurrentMaxRealPhotos)
                {
                    bMoved = true;
                    CurrentGallerySelected++;
                    CurrentSelectedRealPhoto++;
                }
            }
            if (CPad::GetPad(0)->LeftShoulder1JustDown() && !ScrollRepeat)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                ScrollRepeat = -10;
                bMoved = true;
            }
            if (CPad::GetPad(0)->RightShoulder1JustDown() && !ScrollRepeat)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                ScrollRepeat = 10;
                bMoved = true;
            }
            if (CurrentGallerySelected < 0)
                CurrentGallerySelected = 0;
            if (CurrentGallerySelected > CurrentMaxGalleryImages - 1)
                CurrentGallerySelected = CurrentMaxGalleryImages - 1;
            if (CurrentSelectedRealPhoto < 0)
                CurrentSelectedRealPhoto = 0;
            if (CurrentSelectedRealPhoto > CurrentMaxRealPhotos - 1)
                CurrentSelectedRealPhoto = CurrentMaxRealPhotos - 1;

            if (CurrentGallerySelected != LoadedPhoto)
            {
                if (CurrentGallerySelected < LoadedPhoto)
                    LoadedPhoto += 2;
                if (CurrentGallerySelected > LoadedPhoto)
                    LoadedPhoto -= 2;
                if (!m_bEnteredViaGallery && !m_bFakeEnteredViaGallery)
                {
                    if (CurrentGallerySelected > LoadedPhoto)
                        SkipEmptyGallerySlots(1);
                    else if (CurrentGallerySelected < LoadedPhoto)
                        SkipEmptyGallerySlots(-1);
                    if (!bDone && (CurrentMaxGalleryImages == 0 || TheMemoryCard.PopulateSlotInfo(0) == 0))
                    {
                        CurrentGallerySelected = 0;
                        CurrentMaxGalleryImages = 0;
                        SwapTexturesRound(false);
                        CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
                        FrontEndSprites[SPRITEI_MENU_BACKGROUND8].Draw(
                            CRect(DEFAULT_SCREEN_WIDTH - StretchX(440.0f), 0.0f, DEFAULT_SCREEN_WIDTH, StretchY(128.0f)),
                            CRGBA(255, 255, 255, 255));
                        bPhotoShown = false;
                        recheckNumPhotos = true;
                        LoadedPhoto = FRONTEND_NONE;
                        bPhotoRead = false;
                        if (!bReadOK)
                        {
                            JumpToGenericMessageScreen(37, "FEH_GAL", "FES_LCE");
                            InOptionsMenu = true;
                        }
                        else if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
                        {
                            SwitchToNewScreen(44);
                            InOptionsMenu = true;
                        }
                        else
                        {
                            recheckNumPhotos = true;
                            InOptionsMenu = false;
                        }
                        bReadOK = false;
                        return;
                    }
                }
                bReadOK = false;
                bDone = true;
            }
            if (bMoved)
                ReloadImageTime = CTimer::m_snTimeInMillisecondsPauseMode;
            if (!bPhotoRead)
                return;
        }
        return;
    }
    bPhotoShown = true;
}

// The PS2's (0x238320, invented name): the gallery's picture, unpacked by JPEG.PM from the photo read off the card into
// the raster 0x35B020 hands out, in a grey frame on black with the gallery's sprites at the top and right
void CMenuManager::PrintGalleryPicture()
{
    if (gallery_image_buffer)
    {
        Int32 top = StretchY(60.0f);
        Int32 bottom = DEFAULT_SCREEN_HEIGHT - StretchY(60.0f);
        Int32 left = StretchX(60.0f);
        Int32 right = DEFAULT_SCREEN_WIDTH - StretchX(60.0f);

        CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        LoadCodeOverlay("jpeg.pm", _overlay_load);
        JPegDecompressToVramFromBuffer(GetGalleryRaster(), &gallery_image_buffer);
        ForgetCodeOverlay();
        LoadCodeOverlay("mc.pm", _overlay_load);

        CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, top), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, bottom, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, left, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(right, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));

        CSprite2d::DrawRect(CRect(left - 4, top - 4, right + 4, top - 1), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(left - 4, bottom + 1, right + 4, bottom + 4), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(left - 4, top - 4, left - 1, bottom + 4), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(right + 1, top - 4, right + 4, bottom + 4), CRGBA(100, 100, 100, 255));

        FrontEndSprites[SPRITEI_MENU_BACKGROUND8_A].Draw(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, top - 4),
                                                         CRGBA(255, 255, 255, 255));
        FrontEndSprites[SPRITEI_MENU_BACKGROUND8_B].Draw(
            CRect(right + 4, top - 4, DEFAULT_SCREEN_WIDTH, (float)(top - 4) + StretchY(113.0f)),
            CRGBA(255, 255, 255, 255));

        DisplayHelperTextPS2(0, false);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetCentreSize(400.0f);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetScaleLang(StretchX(0.5f), StretchY(0.8f));
        CFont::SetColor(CRGBA(225, 225, 225, 255));
        CFont::SetEdge(2);
        CFont::SetOrientation(FO_CENTRE);
        CFont::PrintString(DEFAULT_SCREEN_WIDTH / 2, bottom + StretchY(20.0f), TheText.Get("FES_SGL"));
    }
}

// The PS2's (0x2400B0; reVC's name for VC's): the pad's picture with what each button does, on foot or in a car
// (m_DisplayControllerOnFoot), the buttons with more than one use turning through them every two seconds
void CMenuManager::PrintController()
{
    static uint8 ControllerPage;
    uint8 i, j;

    CFont::SetWrapx(630.0f);
    CFont::SetRightJustifyWrap(10.0f);
    FrontEndSprites[SPRITEI_FE_RADIO_MP3].Draw(192.0f, 150.0f, 256.0f, 256.0f, CRGBA(255, 255, 255, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetScaleLang(0.4f, 0.7f);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_GREY));
    CFont::SetDropShadowPosition(0);

    char Text[19][4][8];
    CVector2D TextPos[19] = {
        CVector2D(182.0f, 193.0f), CVector2D(182.0f, 204.0f), CVector2D(182.0f, 288.0f), CVector2D(182.0f, 300.0f),
        CVector2D(182.0f, 228.0f), CVector2D(182.0f, 244.0f), CVector2D(182.0f, 259.0f), CVector2D(182.0f, 274.0f),
        CVector2D(182.0f, 319.0f), CVector2D(458.0f, 193.0f), CVector2D(458.0f, 204.0f), CVector2D(458.0f, 288.0f),
        CVector2D(458.0f, 300.0f), CVector2D(458.0f, 228.0f), CVector2D(458.0f, 244.0f), CVector2D(458.0f, 259.0f),
        CVector2D(458.0f, 274.0f), CVector2D(458.0f, 319.0f), CVector2D(320.0f, 187.0f),
    };
    for (i = 0; i < 19; i++)
        for (j = 0; j < 4; j++)
            Text[i][j][0] = '\0';

    static UInt32 LastPageTime = CTimer::m_snTimeInMillisecondsPauseMode;
    if (CTimer::m_snTimeInMillisecondsPauseMode - LastPageTime > 2000)
    {
        ControllerPage++;
        if (m_DisplayControllerOnFoot)
        {
            if (ControllerPage >= 4)
                ControllerPage = 0;
        }
        else
        {
            if (ControllerPage >= 3)
                ControllerPage = 0;
        }
        LastPageTime = CTimer::m_snTimeInMillisecondsPauseMode;
    }

    if (m_DisplayControllerOnFoot)
    {
        strcpy(Text[0][0], "FEC_CWL");
        strcpy(Text[0][1], "FEC_ZSO");
        strcpy(Text[0][2], "FEC_CWL");
        strcpy(Text[0][3], "FEC_ZSO");
        strcpy(Text[1][0], "FEC_LOF");
        strcpy(Text[1][1], "FEC_VST");
        strcpy(Text[1][2], "FEC_FWT");
        strcpy(Text[1][3], "FEC_ANP");
        strcpy(Text[2][0], "FEC_MOV");
        strcpy(Text[2][1], "FEC_STR");
        strcpy(Text[2][2], "FEC_MOV");
        strcpy(Text[2][3], "FEC_STR");
        strcpy(Text[3][0], "FEC_CR3");
        strcpy(Text[3][1], "FEC_DK3");
        strcpy(Text[3][2], "FEC_CR3");
        strcpy(Text[3][3], "FEC_DK3");
        strcpy(Text[4][0], "FEC_TKP");
        strcpy(Text[5][0], "FEC_GAM");
        strcpy(Text[6][0], "FEC_TKN");
        strcpy(Text[7][0], "FEC_GPM");
        strcpy(Text[8][0], "FEC_CAM");
        strcpy(Text[9][0], "FEC_CWR");
        strcpy(Text[9][1], "FEC_ZSI");
        strcpy(Text[9][2], "FEC_CWR");
        strcpy(Text[9][3], "FEC_ZSI");
        strcpy(Text[10][0], "FEC_TAR");
        strcpy(Text[11][0], "FEC_MCA");
        strcpy(Text[11][1], "FEC_MSC");
        strcpy(Text[11][2], "FEC_MCA");
        strcpy(Text[11][3], "FEC_MSC");
        strcpy(Text[12][0], "FEC_LB4");
        strcpy(Text[13][0], "FEC_JUM");
        strcpy(Text[13][1], "FEC_CLB");
        strcpy(Text[13][2], "FEC_JUM");
        strcpy(Text[13][3], "FEC_CLB");
        strcpy(Text[14][0], "FEC_ENV");
        strcpy(Text[14][1], "FEC_PKU");
        strcpy(Text[14][2], "FEC_USE");
        strcpy(Text[14][3], "FEC_PKU");
        strcpy(Text[15][0], "FEC_ATT");
        strcpy(Text[15][1], "FEC_FWE");
        strcpy(Text[15][2], "FEC_DUW");
        strcpy(Text[15][3], "FEC_FWE");
        strcpy(Text[16][0], "FEC_RUN");
        strcpy(Text[16][1], "FEC_RN2");
        strcpy(Text[16][2], "FEC_SWF");
        strcpy(Text[16][3], "FEC_RN2");
        strcpy(Text[17][0], "FEC_PAU");
    }
    else
    {
        CSprite2d::DrawRect(CRect(268.0f, 201.0f, 372.0f, 202.0f), CRGBA(225, 225, 225, 255));
        strcpy(Text[0][0], "FEC_LL");
        strcpy(Text[0][1], "FEC_RL");
        strcpy(Text[1][0], "FEC_CAW");
        strcpy(Text[2][0], "FEC_VES");
        strcpy(Text[3][0], "FEC_HO3");
        strcpy(Text[3][1], "FEC_HOV");
        strcpy(Text[4][0], "FEC_TSK");
        strcpy(Text[5][0], "FEC_RSC");
        strcpy(Text[6][0], "FEC_NA");
        strcpy(Text[7][0], "FEC_RSP");
        strcpy(Text[8][0], "FEC_CAM");
        strcpy(Text[9][0], "FEC_LR");
        strcpy(Text[9][1], "FEC_RR");
        strcpy(Text[10][0], "FEC_HAB");
        strcpy(Text[11][0], "FEC_TUC");
        strcpy(Text[11][1], "FEC_MCA");
        strcpy(Text[12][0], "FEC_SM3");
        strcpy(Text[12][1], "FEC_GER");
        strcpy(Text[13][0], "FEC_BRA");
        strcpy(Text[13][1], "FEC_REV");
        strcpy(Text[13][2], "FEC_HCD");
        strcpy(Text[14][0], "FEC_EXV");
        strcpy(Text[15][0], "FEC_CAW");
        strcpy(Text[15][1], "FEC_ALW");
        strcpy(Text[16][0], "FEC_ACC");
        strcpy(Text[16][1], "FEC_HCA");
        strcpy(Text[16][2], "FEC_THR");
        strcpy(Text[17][0], "FEC_PAU");
        strcpy(Text[18][0], "FEC_LBA");
    }

    // the left-hand buttons, then the right-hand ones; a button with nothing on this page shows its first
    CFont::SetOrientation(FO_RIGHT);
    for (i = 0; i <= 8; i++)
    {
        uint8 page = ControllerPage;
        if (!Text[i][page][0])
            page = 0;
        float x, y;
        y = TextPos[i].y;
        x = TextPos[i].x;
        CFont::PrintString(x, y, TheText.Get(Text[i][page]));
    }
    CFont::SetOrientation(FO_LEFT);
    for (i = 9; i <= 17; i++)
    {
        uint8 page = ControllerPage;
        if (!Text[i][page][0])
            page = 0;
        float x, y;
        y = TextPos[i].y;
        x = TextPos[i].x;
        CFont::PrintString(x, y, TheText.Get(Text[i][page]));
    }
    CFont::SetOrientation(FO_CENTRE);
    if (!m_DisplayControllerOnFoot)
    {
        uint8 page = ControllerPage;
        if (!Text[18][page][0])
            page = 0;
        float x, y;
        y = TextPos[18].y;
        x = TextPos[18].x;
        CFont::PrintString(x, y, TheText.Get(Text[18][page]));
    }
    CFont::SetWrapx(630.0f);
    CFont::SetRightJustifyWrap(10.0f);
}

// The PS2's (0x2388A0; Android's is empty, its map is MobileMenuMap.cpp's Menu_MapRender, whose names these are).
// Until the menu is open (InOptionsMenu) the map is a small frame round the player; then the whole map in a grey
// frame, with the zones not yet visited shaded, the blips, the place under the cursor and the legend
void CMenuManager::PrintMap()
{
    static bool8 status;
    static UInt32 MapTimeUpdater;

    DisplayingMap = true;
    CRadar::InitFrontEndMap();

    if (!InOptionsMenu)
    {
        if (m_SysMenu >= 0)
        {
            CMenuSystem::SwitchOffMenu(m_SysMenu);
            m_SysMenu = MENU_NONE;
        }
        MAP_OFFSET_X = MAP_CENTRE_X;
        MAP_OFFSET_Y = MAP_SMALL_CENTRE_Y;
        NEW_MAP_SCALE = MAP_LIMIT_HALF_SIZE;

        // the map zooms out until the player is on it
        CVector2D RadarPos;
        CVector2D ScreenPos;
        CVector PlayerCoors = FindPlayerCentreOfWorld_NoSniperShift(0);
        CVector2D PlayerPos(PlayerCoors);
        CRadar::TransformRealWorldPointToRadarSpace(RadarPos, PlayerPos);
        CRadar::LimitRadarPoint(RadarPos);
        CRadar::TransformRadarPointToScreenSpace(ScreenPos, RadarPos);
        if (ScreenPos.x > MAP_LIMIT_HALF_SIZE + MAP_OFFSET_X)
            NEW_MAP_SCALE -= ScreenPos.x - (MAP_LIMIT_HALF_SIZE + MAP_OFFSET_X);
        else if (ScreenPos.y > MAP_LIMIT_HALF_SIZE + MAP_OFFSET_Y)
            NEW_MAP_SCALE -= ScreenPos.y - (MAP_LIMIT_HALF_SIZE + MAP_OFFSET_Y);
        else if (ScreenPos.x < MAP_OFFSET_X - MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= MAP_OFFSET_X - MAP_LIMIT_HALF_SIZE - ScreenPos.x;
        else if (ScreenPos.y < MAP_OFFSET_Y - MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= MAP_OFFSET_Y - MAP_LIMIT_HALF_SIZE - ScreenPos.y;
        if (NEW_MAP_SCALE < MAP_SMALL_MIN_SCALE)
            NEW_MAP_SCALE = MAP_SMALL_MIN_SCALE;
    }

    float SECTION_SCALE = NEW_MAP_SCALE / (RADAR_NUM_TILES / 2);
    float SECTION_BLANK_SCALE = NEW_MAP_SCALE / 5.0f;

    // the window, MAP_WINDOW_LEFT in from each side (the PS2's)
    Int32 max_n = StretchY(MAP_WINDOW_TOP);
    Int32 max_s = DEFAULT_SCREEN_HEIGHT - StretchY(MAP_WINDOW_TOP);
    Int32 max_w = StretchX(MAP_WINDOW_LEFT);
    Int32 max_e = DEFAULT_SCREEN_WIDTH - StretchX(MAP_WINDOW_LEFT);

    float xxx = StretchX(MAP_OFFSET_X - NEW_MAP_SCALE);
    float yyy = StretchY(MAP_OFFSET_Y - NEW_MAP_SCALE);

    // the full map waits 400ms after the menu opens, with a message
    if (InOptionsMenu)
    {
        if (m_bWaitingForMapStreaming && !m_bAllStreamingStuffLoaded)
        {
            MapTimeUpdater = CTimer::m_snTimeInMillisecondsPauseMode;
            status = false;
        }
        if (CTimer::m_snTimeInMillisecondsPauseMode - MapTimeUpdater > MAP_SHOW_DELAY)
            status = true;
    }
    else
    {
        MapTimeUpdater = CTimer::m_snTimeInMillisecondsPauseMode;
        status = false;
    }

    Int32 i, j;
    if (InOptionsMenu)
    {
        if (m_bAllStreamingStuffLoaded)
            m_bWaitingForMapStreaming = false;
        if (!status)
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
            SmallMessageScreen("FEM_PWT");
            m_bAllStreamingStuffLoaded = true;
        }
        else
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT),
                                CRGBA(111, 137, 170, 255));
            // the PS2's sections are square: StretchX both ways
            for (i = 0; i < RADAR_NUM_TILES; i++)
            {
                for (j = 0; j < RADAR_NUM_TILES; j++)
                {
                    if (xxx + StretchX(SECTION_SCALE) * i > max_w - StretchX(SECTION_SCALE) &&
                        yyy + StretchX(SECTION_SCALE) * j > max_n - StretchX(SECTION_SCALE) &&
                        xxx + StretchX(SECTION_SCALE) * (i + 1) < max_e + StretchX(SECTION_SCALE) &&
                        yyy + StretchX(SECTION_SCALE) * (j + 1) < max_s + StretchX(SECTION_SCALE))
                        CRadar::DrawRadarSectionMap(
                            i, j,
                            CRect(xxx + StretchX(SECTION_SCALE) * i, yyy + StretchX(SECTION_SCALE) * j,
                                  xxx + StretchX(SECTION_SCALE) * (i + 1), yyy + StretchX(SECTION_SCALE) * (j + 1)));
                }
            }
        }
    }
    else
    {
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 145.0f), StretchY(MAP_OFFSET_Y - 145.0f),
                                  StretchX(145.0f + MAP_OFFSET_X), StretchY(145.0f + MAP_OFFSET_Y)),
                            CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 141.0f), StretchY(MAP_OFFSET_Y - 141.0f),
                                  StretchX(141.0f + MAP_OFFSET_X), StretchY(141.0f + MAP_OFFSET_Y)),
                            CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 140.0f), StretchY(MAP_OFFSET_Y - 140.0f),
                                  StretchX(140.0f + MAP_OFFSET_X), StretchY(140.0f + MAP_OFFSET_Y)),
                            CRGBA(111, 137, 170, 255));
        FrontEndSprites[SPRITEI_MAP].Draw(CRect(StretchX(MAP_OFFSET_X - NEW_MAP_SCALE),
                                                StretchY(MAP_OFFSET_Y - NEW_MAP_SCALE),
                                                StretchX(MAP_OFFSET_X + NEW_MAP_SCALE),
                                                StretchY(MAP_OFFSET_Y + NEW_MAP_SCALE)),
                                          CRGBA(255, 255, 255, 255));
    }

    if (status || !InOptionsMenu)
    {
        CRadar::DrawRadarGangOverlay(true);
        if (CTheZones::ZonesRevealed < MAP_ZONES_REVEALED_FOR_ALL_BLIPS)
        {
            for (i = 0; i < ZONES_VISITED_GRID_SIZE; i++)
            {
                for (j = 0; j < ZONES_VISITED_GRID_SIZE; j++)
                {
                    if (!CTheZones::ZonesVisited[i][j])
                        CSprite2d::DrawRect(CRect(xxx + StretchX(SECTION_BLANK_SCALE) * i,
                                                  yyy + StretchX(SECTION_BLANK_SCALE) * j,
                                                  xxx + StretchX(SECTION_BLANK_SCALE) * (i + 1),
                                                  yyy + StretchX(SECTION_BLANK_SCALE) * (j + 1)),
                                            CRGBA(111, 137, 170, 200));
                }
            }
        }
        if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
            CRadar::DrawBlips();
    }

    if (InOptionsMenu)
    {
        char *AreaName = (char *)CUserDisplay::PlaceName.GetForMap(m_MapCursorX, m_MapCursorY);

        // black round the map, in a grey frame (as the gallery's picture)
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, max_n), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, max_s, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, max_w, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(max_e, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(max_w - 4, max_n - 4, max_e + 4, max_n - 1), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(max_w - 4, max_s + 1, max_e + 4, max_s + 4), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(max_w - 4, max_n - 4, max_w - 1, max_s + 4), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(max_e + 1, max_n - 4, max_e + 4, max_s + 4), CRGBA(100, 100, 100, 255));

        if (status)
        {
            DisplayHelperTextPS2(0, false);
            if (CTheZones::ZonesRevealed >= MAP_ZONES_REVEALED_FOR_ALL_BLIPS ||
                CTheZones::GetCurrentZoneLockedOrUnlocked(m_MapCursorX, m_MapCursorY))
            {
                CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
                CFont::SetWrapx(DEFAULT_HUD_WIDTH);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                CFont::SetScale(StretchX(0.8f), StretchY(0.8f));
                CFont::SetColor(CRGBA(225, 225, 225, 255));
                CFont::SetEdge(2);
                CFont::SetOrientation(FO_RIGHT);
                CFont::PrintString(max_e - 30, max_s - 30, AreaName);
            }

            if (m_PrefsShowLegend)
            {
                Int32 halfy = (CRadar::MapLegendCounter - 1) / 2;
                Int32 y_bottom = StretchY(100.0f);
                for (i = 0; i < halfy + 3; i++)
                    y_bottom += StretchY(19.0f);
                DrawWindow(CRect(StretchX(95.0f), StretchY(100.0f), StretchX(555.0f), y_bottom), "FE_MLG", 0,
                           CRGBA(0, 0, 0, 190), SWIRLS_BOTH, true);

                CFont::SetWrapx(DEFAULT_SCREEN_WIDTH - 40);
                CFont::SetRightJustifyWrap(84.0f);
                CFont::SetDropShadowPosition(1);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                CFont::SetOrientation(FO_LEFT);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetScale(StretchX(0.3f), StretchY(0.55f));
                CFont::SetColor(CRGBA(172, 203, 241, 255));

                Int32 y_position = StretchY(127.0f);
                Int32 x_position = StretchX(160.0f);
                for (i = 0; i < CRadar::MapLegendCounter; i++)
                {
                    CRadar::DrawLegend(x_position, y_position, CRadar::MapLegendList[i]);
                    // two columns
                    if (i == halfy)
                    {
                        x_position = StretchX(350.0f);
                        y_position = StretchY(127.0f);
                    }
                    else
                        y_position += StretchY(19.0f);
                }
            }
        }
    }

    if (status && m_SysMenu >= 0)
        CMenuSystem::Process(m_SysMenu);
    DisplayingMap = false;
    CFont::SetWrapx(DEFAULT_SCREEN_WIDTH - 10);
    CFont::SetRightJustifyWrap(10.0f);
}

// PC only: Android's is empty. The last four briefs, newest at the top, with arrows when there are more either way
void CMenuManager::PrintBrief()
{
    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetOrientation(FO_LEFT);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    // 0.7f squared (0x3efae147), one ulp under 0.49f
    CFont::SetScaleLang(StretchX(0.7f * 0.7f), StretchY(0.7f));
    CFont::SetWrapx(StretchX(560.0f));
    CFont::SetDropShadowPosition(1);
    CFont::SetJustify(false);

    float y = 100.0f;
    for (Int32 i = BriefDisplay; i >= BriefDisplay - (NUM_BRIEFS_SHOWN - 1); i--)
    {
        if (CMessages::PreviousBriefs[i].pMessage)
        {
            CMessages::InsertNumberInString(
                CMessages::PreviousBriefs[i].pMessage, CMessages::PreviousBriefs[i].NumberToInsert,
                CMessages::PreviousBriefs[i].NumberToInsert2, CMessages::PreviousBriefs[i].NumberToInsert3,
                CMessages::PreviousBriefs[i].NumberToInsert4, CMessages::PreviousBriefs[i].NumberToInsert5,
                CMessages::PreviousBriefs[i].NumberToInsert6, gGxtString);
            CMessages::InsertStringInString(gGxtString, CMessages::PreviousBriefs[i].pShortMessage);
            CMessages::InsertPlayerControlKeysInString(gGxtString);
            CFont::PrintString(StretchX(70.0f), StretchY(y), gGxtString);
            y += StretchY(70.0f);  // the PS2's (0x2399E4)
        }
    }
    CFont::SetJustify(false);

    if (InOptionsMenu)
    {
        static UInt32 LastFlash;
        // the brief history's arrows blink: they're drawn while this is set (the asm's label). A static here, as the
        // original's .data has it between PrintStats's statics and DrawBackground's (8cdff9), not in the file's own
        // section with FrontEndFilenames
        static bool8 bBriefHistoryAllowedToUpdate = true;
        if (CTimer::m_snTimeInMillisecondsPauseMode - LastFlash > BRIEF_ARROW_FLASH_TIME)
        {
            LastFlash = CTimer::m_snTimeInMillisecondsPauseMode;
            bBriefHistoryAllowedToUpdate = !bBriefHistoryAllowedToUpdate;
        }
        if (bBriefHistoryAllowedToUpdate)
        {
            // the PS2's arrows aren't stretched (0x239A90)
            if (BriefDisplay < BRIEF_DISPLAY_MAX && CMessages::PreviousBriefs[BriefDisplay + 1].pMessage)
                CSprite2d::Draw2DPolygon(50.0f, 100.0f, 55.0f, 110.0f, 45.0f, 110.0f, 50.0f, 100.0f,
                                         CRGBA(225, 225, 225, 255));
            if (BriefDisplay > NUM_BRIEFS_SHOWN - 1)
                CSprite2d::Draw2DPolygon(50.0f, 348.0f, 55.0f, 338.0f, 45.0f, 338.0f, 50.0f, 348.0f,
                                         CRGBA(225, 225, 225, 255));
        }
    }
}

Int32 CMenuManager::DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length,
                                  float Value, int seg_size)
{
    int32 SEGMENTS_IN_SLIDER = 16;
    int32 SLIDER_BAR_WIDTH = seg_size;

    Int32 Segment;
    float BarX;
    float BarHeight;
    CRGBA Colour;

    Int32 xpos_value = 0;
    for (Segment = 0; Segment < SEGMENTS_IN_SLIDER; Segment++)
    {
        // the PS2's operands the other way round (0x239bf0, 0x239c04)
        BarX = Length * Segment / SEGMENTS_IN_SLIDER + ScreenX;
        BarHeight = (Segment * EndHeight + (SEGMENTS_IN_SLIDER - Segment) * StartHeight) / SEGMENTS_IN_SLIDER;
        if (1.0f / (SEGMENTS_IN_SLIDER * 2) + Segment / (float)SEGMENTS_IN_SLIDER < Value)
        {
            Colour = CRGBA(172, 203, 241, 255);
            xpos_value = BarX;
        }
        else
            Colour = CRGBA(74, 90, 107, 255);
        CSprite2d::DrawRect(
            CRect(BarX + StretchX(2.0f), MAX(StartHeight, EndHeight) + ScreenY - BarHeight + StretchY(2.0f),
                  BarX + SLIDER_BAR_WIDTH + StretchX(2.0f), MAX(StartHeight, EndHeight) + ScreenY + StretchY(2.0f)),
            CRGBA(0, 0, 0, 200));
        CSprite2d::DrawRect(CRect(BarX, MAX(StartHeight, EndHeight) + ScreenY - BarHeight, BarX + SLIDER_BAR_WIDTH,
                                  MAX(StartHeight, EndHeight) + ScreenY),
                            Colour);
    }
    return xpos_value;
}

// The PS2's (0x239e00): its gallery's message (screen 37) goes on to screen 44 or back to the gallery
void CMenuManager::JumpToGenericMessageScreen(int8 NewScreen, const char *HeadingText, const char *ErrorText)
{
    SwitchToNewScreen(NewScreen);
    // the message's OK entry goes back to where the load or save started
    switch (NewScreen)
    {
    case SCR_SAVE_INFO:
        aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = SCR_SAVEGAMELIST;
        break;
    case SCR_LOAD_INFO:
        aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = SCR_GAME;
        break;
    case 37:
        if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
        {
            aScreens[CurrentScreen].m_aEntries[1].m_nAction = 6;
            aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = 44;
        }
        else
        {
            aScreens[CurrentScreen].m_aEntries[1].m_nAction = 40;
            aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = SCR_GALLERY;
        }
        break;
    }
    strncpy(aScreens[CurrentScreen].m_szTitle, HeadingText, MENU_TEXT_KEY_LENGTH);
    strncpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, ErrorText, MENU_TEXT_KEY_LENGTH);
}

// The PS2's (0x239FD0): the pad stops shaking half a second after the vibration option started it
void CMenuManager::Process()
{
    if (m_bMenuActive)
    {
        if (TimeToStopPadShaking && CTimer::m_snTimeInMillisecondsPauseMode - TimeToStopPadShaking > 500)
            CPad::StopPadsShaking();
        ProcessStreaming(m_bAllStreamingStuffLoaded);
        UserInput();
        ProcessFileActions();
    }
    SwitchMenuOnAndOff();
}

// The PS2's (0x23A050): its menu options' actions are done here (Enter, and left and right for the options with
// values), the on/off ones by ProcessOnOffMenuOptions. Going back is UserInput's
void CMenuManager::ProcessUserInput(bool8 GoDownMenu, bool8 GoUpMenu, bool8 EnterMenuOption, bool8 GoBackOneMenu,
                                    Int8 LeftRight)
{
    if (GetNumberOfMenuOptions() > 1 && GoDownMenu)
    {
        if (CurrentScreen != SCR_MAP && CurrentScreen != SCR_GALLERY)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        CurrentOption++;
        while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_PS2_SKIP)
            CurrentOption++;
        if (CurrentOption >= NUM_MENU_ENTRIES || aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_NONE)
        {
            if (aScreens[CurrentScreen].m_aEntries[0].m_nAction != MENU_PS2_SUBTITLE)
                CurrentOption = 0;
            else
                CurrentOption = 1;
        }
    }

    if (GetNumberOfMenuOptions() > 1 && GoUpMenu)
    {
        if (CurrentScreen != SCR_MAP && CurrentScreen != SCR_GALLERY)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        Int32 starting_option;
        if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_PS2_SUBTITLE)
            starting_option = 1;
        else
            starting_option = 0;
        if (CurrentOption > starting_option)
        {
            CurrentOption--;
            while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_PS2_SKIP)
                CurrentOption--;
        }
        else
        {
            while (CurrentOption < NUM_MENU_ENTRIES - 1 &&
                   aScreens[CurrentScreen].m_aEntries[CurrentOption + 1].m_nAction != MENUOPT_NONE)
                CurrentOption++;
            while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_PS2_SKIP)
                CurrentOption--;
        }
    }

    if (EnterMenuOption)
    {
        switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
        {
        case 55:  // the gallery, from the start: the photos on the card
            m_bFakeEnteredViaGallery = true;
            if (CountGalleryPhotos())
            {
                SwitchToNewScreen(SCR_GALLERY);
                SwapTexturesRound(true);
                InOptionsMenu = true;
                recheckNumPhotos = true;
                CurrentGallerySelected = CurrentSelectedRealPhoto = TheMemoryCard.GetNumberOfGalleryPictures(0) + 1;
            }
            else
            {
                CurrentMaxGalleryImages = 0;
                CurrentMaxRealPhotos = 0;
                CurrentSelectedRealPhoto = 0;
                CurrentGallerySelected = 0;
                SwitchToNewScreen(40);
            }
            break;
        case 56:  // the gallery
            if (!m_bFakeEnteredViaGallery)
            {
                SwitchToNewScreen(SCR_GALLERY);
                SwapTexturesRound(true);
                InOptionsMenu = true;
                recheckNumPhotos = true;
                CurrentGallerySelected = CurrentSelectedRealPhoto = TheMemoryCard.GetNumberOfGalleryPictures(0);
                break;
            }
        case 40:  // leaving the gallery
            if (gallery_image_buffer)
            {
                CMemoryMgr::Free(gallery_image_buffer);
                gallery_image_buffer = NULL;
            }
            if (m_bEnteredViaGallery)
                m_bDontDrawFrontEnd = true;
        case 39:
            m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
            m_bEnteredViaGallery = false;
            m_bFakeEnteredViaGallery = false;
            InOptionsMenu = false;
            break;
        case 57:
            InOptionsMenu = false;
            m_StartScreenTab = 7;
        case 4:
        case 6:
        case 5:
            SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu);
            break;
        case 33:  // a mission pack
            CurrentSelectedMissionPack = MissionPack[CurrentOption - MENU_FIRST_MISSION_PACK_ENTRY].id;
            SwitchToNewScreen(SCR_LOADMISSION);
            break;
        case 32:  // a new game: the mission packs' list on the card, or the new game screen
        {
            uint8 c;
            char mpname[256];

            McCheckCard(0);
            TheMemoryCard.PopulateSlotInfo(0);
            bool8 packFound = false;
            for (c = 0; c < NUM_MISSION_PACKS; c++)
                MissionPack[c].id = 0;

            sprintf(gString, "MPACK.DAT");
            int32 fid = McOpenFile(0, gString, SCE_RDONLY);
            if (fid >= 0)
            {
                packFound = true;
                int32 ends = McSeek(fid, 0, SEEK_END);
                McSeek(fid, 0, SEEK_SET);
                bool8 doing_id = packFound;
                uint8 count = 0;
                uint8 CurrentMissionPackNum = 0;
                char tempname;

                for (uint8 c = 0; c < ends; c++)
                {
                    McRead(fid, &tempname, 1);
                    if (tempname == '#')
                    {
                        if (count > 0)
                        {
                            mpname[count] = '\0';
                            if (doing_id)
                                MissionPack[CurrentMissionPackNum].id = atoi(mpname);
                            else
                            {
                                strcpy(MissionPack[CurrentMissionPackNum].name, mpname);
                                CurrentMissionPackNum++;
                            }
                            count = 0;
                            doing_id = !doing_id;
                        }
                    }
                    else if (tempname != '\n' && tempname != '\r')
                    {
                        mpname[count] = tempname;
                        count++;
                    }
                }
                McCloseFile(fid);
            }

            if (packFound)
                SwitchToNewScreen(SCR_MISSIONPACKLIST);
            else
            {
                SwitchToNewScreen(SCR_NEWGAME);
                if (CGame::bMissionPackGame > 0)
                    strncpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, "FESZ_MR", MENU_TEXT_KEY_LENGTH);
                else
                    strncpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, "FESZ_QR", MENU_TEXT_KEY_LENGTH);
            }
            break;
        }
        case 26:
            SwitchToNewScreen(SCR_AUDIO);
            break;
        case 37:
            m_bAdjustingScreenPosition = !m_bAdjustingScreenPosition;
            break;
        case 38:
            SwitchToNewScreen(29);
            if (!m_bStartUpFrontEndRequested)
                strncpy(aScreens[CurrentScreen].m_szTitle, "FEH_GAL", MENU_TEXT_KEY_LENGTH);
            break;
        case 21:  // a save slot to load or delete
            if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= 2 &&
                aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= 9)
            {
                SelectedSlot = CurrentOption - 1;
                switch (CurrentScreen)
                {
                case SCR_LOADGAME:
                    if (!(CGenericGameStorage::GetSlot(SelectedSlot) == SLOT_FREE ||
                          CGenericGameStorage::GetSlot(SelectedSlot) == SLOT_CORRUPTED))
                        SwitchToNewScreen(SCR_SURETOLOAD);
                    break;
                case SCR_DELETEGAME:
                    if (CGenericGameStorage::GetSlot(SelectedSlot) != SLOT_FREE)
                        SwitchToNewScreen(SCR_SURETODELETE);
                    break;
                }
            }
            break;
        case 27:  // a save slot to save to
            if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= 2 &&
                aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= 9)
            {
                SelectedSlot = CurrentOption - 1;
                SwitchToNewScreen(SCR_SAVEGAMEPROCEED);
            }
            break;
        case 34:  // the mission pack chosen
            CGame::bMissionPackGame = CurrentSelectedMissionPack;
            FrontEndMenuManager.MessageScreen("FELM_WR", true, false);
            DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);
            DoRWStuffEndOfFrame();
            DoSettingsBeforeStartingAGame();
            break;
        case 22:  // a new game
            CGame::bMissionPackGame = 0;
            FrontEndMenuManager.MessageScreen("RESTART", true, false);
            DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);
            DoRWStuffEndOfFrame();
            DoSettingsBeforeStartingAGame();
            m_bDontDrawFrontEnd = true;
            break;
        case 23:  // resume
            m_bDontDrawFrontEnd = true;
            break;
        }
        ProcessOnOffMenuOptions();

        if (!GoBackOneMenu)
        {
            if (!m_bStartUpFrontEndRequested && aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= 2 &&
                aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= 9 &&
                CGenericGameStorage::GetSlot(CurrentOption - 1) != SLOT_FILLED)
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            else
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        }
    }

    if (LeftRight)
    {
        switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
        {
        case 2:  // the stats' scroll: its way, then its speed (normal, fast, stopped)
            if (LeftRight == 1)
            {
                if (!m_StatsScrollDirection && m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else if (!m_StatsScrollDirection)
                    m_StatsScrollSpeed = 0.0f;
                else if (m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else if (m_StatsScrollSpeed == STATS_SCROLL_SPEED_NORMAL)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_FAST;
                m_StatsScrollDirection = true;
            }
            else
            {
                if (m_StatsScrollDirection && m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else if (m_StatsScrollDirection)
                    m_StatsScrollSpeed = 0.0f;
                else if (m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else if (m_StatsScrollSpeed == STATS_SCROLL_SPEED_NORMAL)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_FAST;
                m_StatsScrollDirection = false;
            }
            break;
        case 19:  // the radio station
            ScrollRadioStations(LeftRight);
            break;
        case 31:  // the language
            if (LeftRight > 0)
            {
                if (m_PrefsLanguage == LANGUAGE_SPANISH)
                    m_PrefsLanguage = LANGUAGE_ENGLISH;
                else
                    m_PrefsLanguage++;
                m_previousLanguage = FRONTEND_NONE;
            }
            else
            {
                if (m_PrefsLanguage == LANGUAGE_ENGLISH)
                    m_PrefsLanguage = LANGUAGE_SPANISH;
                else
                    m_PrefsLanguage--;
                m_previousLanguage = FRONTEND_NONE;
            }
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings();
            SaveSettings();
            break;
        case 29:  // the radar's mode
            m_PrefsRadarMode += LeftRight;
            if (m_PrefsRadarMode < RADAR_MODE_MAP_AND_BLIPS)
                m_PrefsRadarMode = RADAR_MODE_OFF;
            if (m_PrefsRadarMode > RADAR_MODE_OFF)
                m_PrefsRadarMode = RADAR_MODE_MAP_AND_BLIPS;
            SaveSettings();
            break;
        case 35:  // the audio output
            m_PrefsAudioOutputMode = m_PrefsAudioOutputMode + LeftRight;
            if (m_PrefsAudioOutputMode < AE_OUTPUT_MODE_MONO)
                m_PrefsAudioOutputMode = AE_OUTPUT_MODE_PRO_LOGIC_II;
            else if (m_PrefsAudioOutputMode >= AE_NUM_OUTPUT_MODES)
                m_PrefsAudioOutputMode = AE_OUTPUT_MODE_MONO;
            AudioEngine.SetAudioOutputMode(m_PrefsAudioOutputMode);
            SaveSettings();
            break;
        }
        CheckSliderMovement(LeftRight);
        ProcessOnOffMenuOptions();
    }
}

// PC only: Android's is empty
// The PS2's (0x23ADA0): the start button opens the menu (not from the gallery's options), and so does a pad going
// missing (m_bActivateMenuForPadLoss); not on the memory card's busy screens. The menus' code is the mc.pm overlay's
void CMenuManager::SwitchMenuOnAndOff()
{
    if ((!TheCamera.m_WideScreenOn || bPauseWhenInWidescreen) && !CCredits::bCreditsGoing &&
        !AudioEngine.IsRadioRetuneInProgress())
    {
        if ((CPad::GetPad(0)->StartJustDown() && (CurrentScreen != SCR_GALLERY || !InOptionsMenu)) || m_bDontDrawFrontEnd ||
            m_bActivateMenuNextFrame || m_bActivateMenuForPadLoss)
        {
            if (CurrentScreen == SCR_SAVE_WARNING_SCR || CurrentScreen == SCR_DELETE_WARNING || CurrentScreen == 29 ||
                CurrentScreen == 40 || CurrentScreen == 42 || CurrentScreen == 43 || CurrentScreen == 41)
            {
                m_bDontDrawFrontEnd = false;
                return;
            }
            if (m_bActivateMenuForPadLoss)
            {
                if (!CPad::bPadNotConnected[0] && !CPad::bPadLost[0] && !CPad::bPadNotConnected[1] &&
                    !CPad::bPadLost[1])
                {
                    m_bActivateMenuForPadLoss = false;
                    return;
                }
                m_bActivateMenuForPadLoss = false;
                m_bActivateMenuNextFrame = true;
            }
            if (!m_bMenuActive && !m_bActivateMenuNextFrame && !m_bDontDrawFrontEnd)
                CUserDisplay::PlaceName.ProcessAfterFrontEndShutDown();
            if ((!m_bEnteredViaGallery || !m_bActivateMenuNextFrame) && !WantsToLoad)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_START, 0.0f, 1.0f);
                AudioEngine.Service();
            }

            m_bMenuActive = !m_bMenuActive;
            if (m_bDontDrawFrontEnd)
                m_bMenuActive = false;
            if (m_bActivateMenuNextFrame)
                m_bMenuActive = true;

            if (!m_bMenuActive)
            {
                AudioEngine.StopRadio(NULL, false);
                if (m_SysMenu >= 0)
                {
                    CMenuSystem::SwitchOffMenu(m_SysMenu);
                    m_SysMenu = MENU_NONE;
                }
                m_bEnteredViaGallery = false;
                m_bFakeEnteredViaGallery = false;
                if (CMBlur::BlurOn)
                    CMBlur::MotionBlurOpen(Scene.camera);
                else
                    CMBlur::MotionBlurClose();
                if (!m_bStartUpFrontEndRequested)
                {
                    AudioEngine.Service();
                    CVector pos = FindPlayerCentreOfWorld_NoSniperShift(0);
                    CRadar::StreamRadarSections(pos);
                    CStreaming::LoadAllRequestedModels(false);
                }
                m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                SaveSettings();
                m_UnusedResetOnClose2 = 0;
                m_UnusedResetOnClose1 = 0;
                UnloadTextures();
                CTimer::EndUserPause();
                CTimer::Update();
                CPad::GetPad(0)->JustOutOfFrontEnd = 25;
                CPad::GetPad(0)->LastTimeTouched = 0;
                CPad::GetPad(1)->LastTimeTouched = 0;
                if (m_bStartUpFrontEndRequested)
                {
                    TheCamera.SetFadeColour(0, 0, 0);
                    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
                    TheCamera.ProcessFade();
                    TheCamera.Fade(0.2f, CCamera::FADE_IN);
                }
                m_bStartUpFrontEndRequested = false;
                ForgetCodeOverlay();
            }
            else if (!m_bStartUpFrontEndRequested)
            {
                DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
                DoRWStuffEndOfFrame();
                DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
                DoRWStuffEndOfFrame();
                LoadCodeOverlay("mc.pm", _overlay_load);
                Initialise();
                LoadAllTextures();
                if (m_bEnteredViaGallery)
                {
                    recheckNumPhotos = 1;
                    SwapTexturesRound(true);
                }
            }
        }
    }

    if (m_bIsSaveDone)
    {
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
        DoRWStuffEndOfFrame();
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
        DoRWStuffEndOfFrame();
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_START, 0.0f, 1.0f);
        AudioEngine.Service();
        LoadCodeOverlay("mc.pm", _overlay_load);
        m_bIsSaveDone = false;
        m_bMenuActive = true;
        m_bStartUpFrontEndRequested = true;
        InOptionsMenu = true;
        Initialise();
        LoadAllTextures();
        if (CCheat::m_bHasPlayerCheated)
        {
            CurrentOption = 0;
            CurrentScreen = SCR_SAVE_AND_CHEAT_SCR;
        }
        else
        {
            CurrentOption = 0;
            CurrentScreen = 32;
        }
    }
    m_bDontDrawFrontEnd = false;
    m_bActivateMenuNextFrame = false;
}

void CMenuManager::DoSettingsBeforeStartingAGame()
{
    for (int32 i = 0; i < NUM_RADIO_STATIONS; i++)
        CStats::FavoriteRadioStationList[i] = 0;
    if (m_bMenuActive)
        AudioEngine.Reset();
    m_PrefsRadioStation = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_bDontDrawFrontEnd = true;
    m_WantsToRestartGame = true;
    if (waypoint_blip)
    {
        CRadar::ClearBlip(waypoint_blip);
        waypoint_blip = 0;
    }
    CStats::UpdateRespectStat(true);
    CCheat::m_bHasPlayerCheated = false;
    // no zone name to clear on the PS2 (0x23b31c)
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
    TheCamera.ProcessFade();
    TheCamera.Fade(2.0f, CCamera::FADE_IN);
}

// Android's new_size local: its own copy compiles the same either way, PrintMap's inlined copies follow it
float CMenuManager::StretchX(float x)
{
    if (DEFAULT_SCREEN_WIDTH == 640)
        return x;
    else
    {
        float new_size = DEFAULT_SCREEN_WIDTH * x / DEFAULT_HUD_WIDTH;
        return new_size;
    }
}

float CMenuManager::StretchY(float y)
{
    if (DEFAULT_SCREEN_HEIGHT == 448)
        return y;
    else
    {
        float new_size = DEFAULT_SCREEN_HEIGHT * y / DEFAULT_HUD_HEIGHT;
        return new_size;
    }
}

void CMenuManager::ProcessMenuOptions(int8 LeftRight, bool8 *GoBackOneMenu, bool8 EnterMenuOption)
{
    if (ProcessPCMenuOptions(LeftRight, EnterMenuOption))
        return;

    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_BACK:
        *GoBackOneMenu = true;
        break;
    case MENUOPT_ONOFF_SUBTITLES:
        m_PrefsShowSubtitles = !m_PrefsShowSubtitles;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_LEGEND:
        m_PrefsShowLegend = !m_PrefsShowLegend;
        break;
    case MENUOPT_ONOFF_WIDESCREEN:
        m_PrefsUseWideScreen = !m_PrefsUseWideScreen;
        SaveSettings();
        break;
    case MENUOPT_HUD_MODE:
        m_PrefsDisplayHud = !m_PrefsDisplayHud;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_INVERT_CONTROLS:
        CPad::bInvertLook4Pad = !CPad::bInvertLook4Pad;
        break;
    case MENUOPT_ONOFF_CONTDISPLAY:
        m_DisplayControllerOnFoot = !m_DisplayControllerOnFoot;
        break;
    case MENUOPT_AUTO_RETUNE:
        m_PrefsAutoRetune = !m_PrefsAutoRetune;
        AudioEngine.SetRadioAutoRetuneOnOff(m_PrefsAutoRetune);
        SaveSettings();
        break;
    case MENUOPT_ONOFF_BASS:
        m_PrefsUseBass = !m_PrefsUseBass;
        AudioEngine.SetBassEnhanceOnOff(m_PrefsUseBass);
        SaveSettings();
        break;
    case MENUOPT_SCROLL_STATS:
        // PC only: the stats scroll (m_StatsScrollSpeed its speed, m_StatsScrollDirection its direction): the way it's going speeds it up,
        // the other way stops it or starts it
        if (LeftRight == 1)
        {
            if (!m_StatsScrollDirection)
            {
                if (m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else
                    m_StatsScrollSpeed = 0.0f;
            }
            else
            {
                if (m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else if (m_StatsScrollSpeed == STATS_SCROLL_SPEED_NORMAL)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_FAST;
            }
            m_StatsScrollDirection = true;
        }
        else
        {
            if (m_StatsScrollDirection)
            {
                if (m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else
                    m_StatsScrollSpeed = 0.0f;
            }
            else
            {
                if (m_StatsScrollSpeed == 0.0f)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                else if (m_StatsScrollSpeed == STATS_SCROLL_SPEED_NORMAL)
                    m_StatsScrollSpeed = STATS_SCROLL_SPEED_FAST;
            }
            m_StatsScrollDirection = false;
        }
        break;
    case MENUOPT_CHANNEL:
        ScrollRadioStations(LeftRight);
        break;
    case MENUOPT_LANGUAGE:
        // cycles through the five languages; -99 is no language, so HasLanguageChanged reports a change
        if (LeftRight > 0)
        {
            if (m_PrefsLanguage == LANGUAGE_SPANISH)
                m_PrefsLanguage = LANGUAGE_ENGLISH;
            else
                m_PrefsLanguage++;
        }
        else
        {
            if (m_PrefsLanguage == LANGUAGE_ENGLISH)
                m_PrefsLanguage = LANGUAGE_SPANISH;
            else
                m_PrefsLanguage--;
        }
        m_previousLanguage = FRONTEND_NONE;
        bFrontEnd_ReloadObrTxtGxt = true;
        InitialiseChangedLanguageSettings();
        SaveSettings();
        break;
    case MENUOPT_RADAR_MODE:
        m_PrefsRadarMode += LeftRight;
        if (m_PrefsRadarMode < 0)
            m_PrefsRadarMode = RADAR_MODE_OFF;
        if (m_PrefsRadarMode > RADAR_MODE_OFF)
            m_PrefsRadarMode = RADAR_MODE_MAP_AND_BLIPS;
        SaveSettings();
        break;
    case MENUOPT_YES:
    case MENUOPT_NO:
    case MENUOPT_JUMP:
        SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu);
        break;
    case MENUOPT_CHOOSE_MISSIONPACK:
        CurrentSelectedMissionPack = MissionPack[CurrentOption - MENU_FIRST_MISSION_PACK_ENTRY].id;
        SwitchToNewScreen(SCR_LOADMISSION);
        break;
    case MENUOPT_CHOOSE_NEWGAME:
        ProcessMissionPackNewGame();
        break;
    case MENUOPT_SELECTGAMESLOT:
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= TI_SLOT8)
        {
            SelectedSlot = CurrentOption - 1;
            switch (CurrentScreen)
            {
            case SCR_LOADGAME:
                if (CGenericGameStorage::GetSlot(SelectedSlot) != SLOT_FREE &&
                    CGenericGameStorage::GetSlot(SelectedSlot) != SLOT_CORRUPTED)
                    SwitchToNewScreen(SCR_SURETOLOAD);
                break;
            case SCR_DELETEGAME:
                if (CGenericGameStorage::GetSlot(SelectedSlot) != SLOT_FREE)
                    SwitchToNewScreen(SCR_SURETODELETE);
                break;
            }
        }
        break;
    case MENUOPT_SELECTSAVESLOT:
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= TI_SLOT8)
        {
            SelectedSlot = CurrentOption - 1;
            SwitchToNewScreen(SCR_SAVEGAMEPROCEED);
        }
        break;
    case MENUOPT_LOAD_MISSION:
        CGame::bMissionPackGame = CurrentSelectedMissionPack;
        DoSettingsBeforeStartingAGame();
        break;
    case MENUOPT_NEWGAME:
        CGame::bMissionPackGame = 0;
        DoSettingsBeforeStartingAGame();
        m_bDontDrawFrontEnd = true;
        break;
    case MENUOPT_LEAVESAFEHOUSE:
        m_bDontDrawFrontEnd = true;
        break;
    }
}

// The PS2's (0x23B3A0; reVC's name for VC's): the on/off options
void CMenuManager::ProcessOnOffMenuOptions()
{
    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_PS2_ONOFF_BLUR:
        CMBlur::BlurOn = !CMBlur::BlurOn;
        SaveSettings();
        if (CMBlur::BlurOn)
            CMBlur::MotionBlurOpen(Scene.camera);
        else
            CMBlur::MotionBlurClose();
        break;
    case MENUOPT_PS2_ONOFF_SUBTITLES:
        m_PrefsShowSubtitles = !m_PrefsShowSubtitles;
        SaveSettings();
        break;
    case MENUOPT_PS2_ONOFF_LEGEND:
        m_PrefsShowLegend = !m_PrefsShowLegend;
        break;
    case MENUOPT_PS2_ONOFF_WIDESCREEN:
        m_PrefsUseWideScreen = !m_PrefsUseWideScreen;
        SaveSettings();
        break;
    case MENUOPT_PS2_HUD_MODE:
        m_PrefsDisplayHud = !m_PrefsDisplayHud;
        SaveSettings();
        break;
    case MENUOPT_PS2_ONOFF_INVERT_CONTROLS:
        CPad::bInvertLook4Pad = !CPad::bInvertLook4Pad;
        break;
    case MENUOPT_PS2_ONOFF_CONTDISPLAY:
        m_DisplayControllerOnFoot = !m_DisplayControllerOnFoot;
        break;
    case MENUOPT_PS2_ONOFF_VIBRATION:
        m_PrefsUseVibration = !m_PrefsUseVibration;
        if (m_PrefsUseVibration)
        {
            CPad::GetPad(0)->StartShake(300, 150, 0);
            TimeToStopPadShaking = CTimer::m_snTimeInMillisecondsPauseMode;
        }
        break;
    case MENUOPT_PS2_AUTO_RETUNE:
        m_PrefsAutoRetune = !m_PrefsAutoRetune;
        AudioEngine.SetRadioAutoRetuneOnOff(m_PrefsAutoRetune);
        break;
    case MENUOPT_PS2_ONOFF_BASS:
        m_PrefsUseBass = !m_PrefsUseBass;
        AudioEngine.SetBassEnhanceOnOff(m_PrefsUseBass);
        break;
    }
}

// Android's handles only the brief. PC's also saves the stats (S) and has the map's controls, which Android's
// Menu_MapUpdate (MobileMenuMap.cpp) took over, hence its names: zooming, moving the map and the cursor (MAP_AREA,
// m_MapCursorX) with the keys, the pad or the mouse, the waypoint and the legend's blip menu
void CMenuManager::CheckSliderMovement(int8 LeftRight)
{
    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_PS2_SLIDER_BRIGHTNESS:
        // no gamma here on the PS2
        m_PrefsBrightness += LeftRight * BRIGHTNESS_STEP;
        m_PrefsBrightness = MAX(0, m_PrefsBrightness);
        m_PrefsBrightness = MIN(m_PrefsBrightness, BRIGHTNESS_MAX);
        SaveSettings();
        break;
    case MENUOPT_PS2_SLIDER_MUSICVOLUME:
        m_PrefsMusicVolume += LeftRight * VOLUME_STEP;
        m_PrefsMusicVolume = MAX(0, m_PrefsMusicVolume);
        m_PrefsMusicVolume = MIN(m_PrefsMusicVolume, VOLUME_MAX);
        AudioEngine.SetMusicMasterVolume(m_PrefsMusicVolume);
        SaveSettings();
        break;
    case MENUOPT_PS2_SLIDER_SFXVOLUME:
        m_PrefsSfxVolume += LeftRight * VOLUME_STEP;
        m_PrefsSfxVolume = MAX(0, m_PrefsSfxVolume);
        m_PrefsSfxVolume = MIN(m_PrefsSfxVolume, VOLUME_MAX);
        AudioEngine.SetEffectsMasterVolume(m_PrefsSfxVolume);
        SaveSettings();
        break;
    }
}

// The PS2's (0x23b7b0): no parent screens to go back to, and none of PC's settings, sounds or new games here. Screen
// 44 (FEH_GAL) is 38 after SwapTexturesRound, or 39
void CMenuManager::SwitchToNewScreen(int8 newCurrentScreen)
{
    PreviousScreen = CurrentScreen;

    if (newCurrentScreen && newCurrentScreen != SCREEN_GO_BACK)
    {
        CurrentOption = 0;
        CurrentScreen = newCurrentScreen;
    }

    if (!newCurrentScreen)
    {
        CurrentScreen = aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu;
        CurrentOption = 0;
    }

    if (CurrentScreen == 44)
    {
        if (m_bEnteredViaGallery)
        {
            SwapTexturesRound(true);
            CurrentScreen = 38;
        }
        else
            CurrentScreen = 39;
    }

    if (CurrentScreen == SCR_SAVEGAMELIST)
        CurrentOption = 9;
}

// The PS2's: the first pad, no keyboard. UserInput inlines them (0x23F00C-0x23F2C4); the up and down ones have no
// copies of their own, left and right do (0x23B890, 0x23B8F0)
#pragma auto_inline on
bool8 CMenuManager::CheckFrontEndUpInput()
{
    if (CPad::GetPad(0)->GetAnaloguePadUp() || CPad::GetPad(0)->DPadUpJustDown())
        return true;
    return false;
}

bool8 CMenuManager::CheckFrontEndDownInput()
{
    if (CPad::GetPad(0)->GetAnaloguePadDown() || CPad::GetPad(0)->DPadDownJustDown())
        return true;
    return false;
}

bool8 CMenuManager::CheckFrontEndLeftInput()
{
    if (CPad::GetPad(0)->GetAnaloguePadLeft() || CPad::GetPad(0)->DPadLeftJustDown())
        return true;
    return false;
}

bool8 CMenuManager::CheckFrontEndRightInput()
{
    if (CPad::GetPad(0)->GetAnaloguePadRight() || CPad::GetPad(0)->DPadRightJustDown())
        return true;
    return false;
}
#pragma auto_inline reset

// The PS2's (0x23B950): no settings file to save; the returns leave the original's branch to the epilogue
void CMenuManager::ScrollRadioStations(Int8 direction)
{
    if (m_PrefsRadioStation == 0 || AudioEngine.IsCutsceneTrackActive())
        return;
    m_PrefsRadioStation += direction;
    if (m_PrefsRadioStation <= 0)
        m_PrefsRadioStation = RS_OFF;
    if (m_PrefsRadioStation >= NUM_RADIO_STATIONS)
        m_PrefsRadioStation = RS_CLASSIC_HIP_HOP;
    AudioEngine.RetuneRadio(m_PrefsRadioStation);
    return;
}

// The PS2's (0x23B9F0): the options' own input while they're open (InOptionsMenu): the brief's scrolling, the gallery's
// message (screen 38: cross shows the photos, triangle goes back to the game), the map and the display's position
// (m_bAdjustingScreenPosition). The map has the pad only: circle sets the waypoint, L2 and R2 zoom about the cursor, the stick and
// the d-pad move the cursor (and the map, at its edges), cross shows the legend, and R1 held the legend's groups as a
// menu of their own
void CMenuManager::AdditionalOptionInput(bool8 *pGoUpMenu, bool8 *pGoDownMenu)
{
    if (InOptionsMenu)
    {
        switch (CurrentScreen)
        {
        case SCR_BRIEF:
            if (CheckFrontEndUpInput())
            {
                if (BriefDisplay < BRIEF_DISPLAY_MAX && CMessages::PreviousBriefs[BriefDisplay + 1].pMessage)
                {
                    BriefDisplay++;
                    *pGoUpMenu = true;
                }
            }
            if (CheckFrontEndDownInput())
            {
                if (BriefDisplay > NUM_BRIEFS_SHOWN - 1)
                {
                    BriefDisplay--;
                    *pGoDownMenu = true;
                }
            }
            break;
        case 38:  // the gallery's message
            if (CPad::GetPad(0)->ButtonCrossJustDown())
            {
                m_bFakeEnteredViaGallery = true;
                if (CountGalleryPhotos())
                {
                    SwitchToNewScreen(SCR_GALLERY);
                    InOptionsMenu = true;
                    recheckNumPhotos = true;
                    CurrentGallerySelected = CurrentSelectedRealPhoto = TheMemoryCard.GetNumberOfGalleryPictures(0) + 1;
                }
                else
                {
                    SwapTexturesRound(false);
                    CurrentMaxGalleryImages = 0;
                    CurrentMaxRealPhotos = 0;
                    CurrentSelectedRealPhoto = 0;
                    CurrentGallerySelected = 0;
                    SwitchToNewScreen(40);
                }
            }
            else if (CPad::GetPad(0)->ButtonTriangleJustDown())
            {
                if (gallery_image_buffer)
                {
                    CMemoryMgr::Free(gallery_image_buffer);
                    gallery_image_buffer = NULL;
                }
                SwapTexturesRound(false);
                m_bDontDrawFrontEnd = true;
            }
            break;
        case SCR_MAP:
            if (!m_bAllStreamingStuffLoaded)
            {
                static UInt32 LastMapPress;
                CVector2D radarPt;
                CVector2D screenPt;
                Int32 max_n = MAP_WINDOW_TOP;
                Int32 max_s = MAP_WINDOW_BOTTOM;
                Int32 max_w = MAP_WINDOW_LEFT;
                Int32 max_e = MAP_WINDOW_RIGHT;

                FrontEndMenuManager.DisplayingMap = true;

                float map_limit_top, map_limit_bottom, map_limit_left, map_limit_right;
                CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);

                float centre_pos_x = MAP_CENTRE_X - MAP_OFFSET_X;
                float centre_pos_y = MAP_CENTRE_Y - MAP_OFFSET_Y;
                float percentage_x = centre_pos_x / NEW_MAP_SCALE;
                float percentage_y = centre_pos_y / NEW_MAP_SCALE;

                if (m_SysMenu < 0)
                {
                    // the waypoint
                    if (CPad::GetPad(0)->ButtonCircleJustDown())
                    {
                        if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
                        {
                            if (waypoint_blip)
                            {
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                                CRadar::ClearBlip(waypoint_blip);
                                waypoint_blip = 0;
                            }
                            else
                            {
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                                waypoint_blip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(m_MapCursorX, m_MapCursorY, 0.0f), 0,
                                                                 BLIPDISPLAY_BLIPONLY, "CODEWAY");
                                CRadar::SetBlipSprite(waypoint_blip, RADAR_SPRITE_WAYPOINT);
                            }
                        }
                    }

                    // zooming out, about the cursor
                    if (CPad::GetPad(0)->NewState.LeftShoulder2 && !CPad::GetPad(0)->NewState.RightShoulder2 &&
                        MAP_PRESS_DUE(LastMapPress))
                    {
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        centre_pos_x -= screenPt.x - MAP_CENTRE_X;
                        centre_pos_y -= screenPt.y - MAP_CENTRE_Y;
                        if (NEW_MAP_SCALE < 1100)
                        {
                            NEW_MAP_SCALE += MAP_ZOOM_STEP;
                            float amount_to_adjust_x = percentage_x * NEW_MAP_SCALE - centre_pos_x;
                            float amount_to_adjust_y = percentage_y * NEW_MAP_SCALE - centre_pos_y;
                            MAP_OFFSET_X -= amount_to_adjust_x;
                            MAP_OFFSET_Y -= amount_to_adjust_y;
                        }
                        else
                            NEW_MAP_SCALE = 1100;

                        CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        while (screenPt.x > max_e - MAP_CURSOR_MARGIN)
                        {
                            m_MapCursorX -= 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                        while (screenPt.x < max_w + MAP_CURSOR_MARGIN)
                        {
                            m_MapCursorX += 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                        while (screenPt.y < max_n + MAP_CURSOR_MARGIN)
                        {
                            m_MapCursorY -= 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                        while (screenPt.y > max_s - MAP_CURSOR_MARGIN)
                        {
                            m_MapCursorY += 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                    }

                    // zooming in
                    if (CPad::GetPad(0)->NewState.RightShoulder2 && !CPad::GetPad(0)->NewState.LeftShoulder2 &&
                        MAP_PRESS_DUE(LastMapPress))
                    {
                        if (NEW_MAP_SCALE > 500.0f)
                        {
                            NEW_MAP_SCALE -= MAP_ZOOM_STEP;
                            float amount_to_adjust_x = percentage_x * NEW_MAP_SCALE - centre_pos_x;
                            float amount_to_adjust_y = percentage_y * NEW_MAP_SCALE - centre_pos_y;
                            MAP_OFFSET_X -= amount_to_adjust_x;
                            MAP_OFFSET_Y -= amount_to_adjust_y;
                        }
                        else
                            NEW_MAP_SCALE = 500.0f;
                    }

                    CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                    CRadar::LimitRadarPoint(radarPt);
                    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

                    int16 XAxis;
                    int16 YAxis;

                    XAxis = 0;
                    YAxis = 0;
                    if (CPad::GetPad(0)->NewState.LeftStickX)
                        XAxis = CPad::GetPad(0)->NewState.LeftStickX;
                    if (CPad::GetPad(0)->NewState.LeftStickY)
                        YAxis = CPad::GetPad(0)->NewState.LeftStickY;
                    if (CPad::GetPad(0)->NewState.LeftStickX)
                        XAxis = CPad::GetPad(0)->NewState.LeftStickX;
                    if (CPad::GetPad(0)->NewState.DPadUp)
                        YAxis = -(CPad::GetPad(0)->NewState.DPadUp * MAP_DPAD_SCALE);
                    if (CPad::GetPad(0)->NewState.DPadDown)
                        YAxis = CPad::GetPad(0)->NewState.DPadDown * MAP_DPAD_SCALE;
                    if (CPad::GetPad(0)->NewState.DPadLeft)
                        XAxis = -(CPad::GetPad(0)->NewState.DPadLeft * MAP_DPAD_SCALE);
                    if (CPad::GetPad(0)->NewState.DPadRight)
                        XAxis = CPad::GetPad(0)->NewState.DPadRight * MAP_DPAD_SCALE;

                    // the map moves until it reaches its edge, then the cursor does
                    if (XAxis > 0)
                    {
                        if (map_limit_right <= max_e || screenPt.x < MAP_CENTRE_X)
                        {
                            if (MAP_PRESS_DUE(LastMapPress) && screenPt.x < max_e - MAP_CURSOR_MARGIN)
                                m_MapCursorX -= (-XAxis / MAP_AXIS_MAX) * (MAP_SCROLL_SPEED_KEYS * MAP_SCROLL_STEP);
                        }
                        else
                        {
                            if (MAP_PRESS_DUE(LastMapPress))
                                MAP_OFFSET_X -= (XAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_right > max_e && screenPt.x < MAP_CENTRE_X)
                            {
                                m_MapCursorX += 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }
                    if (XAxis < 0)
                    {
                        if (map_limit_left >= max_w || screenPt.x > MAP_CENTRE_X)
                        {
                            if (MAP_PRESS_DUE(LastMapPress) && screenPt.x > max_w + MAP_CURSOR_MARGIN)
                                m_MapCursorX += MAP_SCROLL_SPEED_KEYS * MAP_SCROLL_STEP * (XAxis / MAP_AXIS_MAX);
                        }
                        else
                        {
                            if (MAP_PRESS_DUE(LastMapPress))
                                MAP_OFFSET_X += (-XAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_left < max_w && screenPt.x > MAP_CENTRE_X)
                            {
                                m_MapCursorX -= 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }
                    if (YAxis > 0)
                    {
                        if (map_limit_bottom <= max_s || screenPt.y < MAP_CENTRE_Y)
                        {
                            if (MAP_PRESS_DUE(LastMapPress) && screenPt.y < max_s - MAP_CURSOR_MARGIN)
                                m_MapCursorY -= MAP_SCROLL_SPEED_KEYS * MAP_SCROLL_STEP * (YAxis / MAP_AXIS_MAX);
                        }
                        else
                        {
                            if (MAP_PRESS_DUE(LastMapPress))
                                MAP_OFFSET_Y -= (YAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_bottom > max_s && screenPt.y < MAP_CENTRE_Y)
                            {
                                m_MapCursorY -= 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }
                    if (YAxis < 0)
                    {
                        if (map_limit_top >= max_n || screenPt.y > MAP_CENTRE_Y)
                        {
                            if (MAP_PRESS_DUE(LastMapPress) && screenPt.y > max_n + MAP_CURSOR_MARGIN)
                                m_MapCursorY += (-YAxis / MAP_AXIS_MAX) * (MAP_SCROLL_SPEED_KEYS * MAP_SCROLL_STEP);
                        }
                        else
                        {
                            if (MAP_PRESS_DUE(LastMapPress))
                                MAP_OFFSET_Y += (-YAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_top < max_n && screenPt.y > MAP_CENTRE_Y)
                            {
                                m_MapCursorY += 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(m_MapCursorX, m_MapCursorY));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }

                    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);
                    if (map_limit_left > max_w)
                        MAP_OFFSET_X -= map_limit_left - max_w;
                    if (map_limit_right < max_e)
                        MAP_OFFSET_X += max_e - map_limit_right;
                    if (map_limit_top > max_n)
                        MAP_OFFSET_Y -= map_limit_top - max_n;
                    if (map_limit_bottom < max_s)
                        MAP_OFFSET_Y += max_s - map_limit_bottom;

                    if (m_MapCursorX > 3000)
                        m_MapCursorX = 3000;
                    if (m_MapCursorX < -3000)
                        m_MapCursorX = -3000;
                    if (m_MapCursorY > 3000)
                        m_MapCursorY = 3000;
                    if (m_MapCursorY < -3000)
                        m_MapCursorY = -3000;

                    // cross shows and hides the legend
                    if (CPad::GetPad(0)->ButtonCrossJustDown())
                        m_PrefsShowLegend = !m_PrefsShowLegend;
                }

                // R1 held shows the legend's groups (m_PrefsMapLegend) as a menu of their own, to switch on and off
                if (CPad::GetPad(0)->RightShoulder1JustDown() && m_SysMenu == MENU_NONE)
                {
                    char BlipText[NUM_MAP_LEGEND_GROUPS][10];
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    m_SysMenu = CMenuSystem::CreateNewMenu(MENU_TYPE_STANDARD, "FEP_OPT", 77.0f, 250.0f, 100.0f, 2, true,
                                                           true, true);
                    CMenuSystem::InsertMenu(m_SysMenu, 0, NULL, "FED_BL1", "FED_BL2", "FED_BL3", "FED_BL4", "FED_BL5",
                                            NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                    if (m_PrefsMapLegend[0])
                        strcpy(BlipText[0], "FEM_ON");
                    else
                        strcpy(BlipText[0], "FEM_OFF");
                    if (m_PrefsMapLegend[1])
                        strcpy(BlipText[1], "FEM_ON");
                    else
                        strcpy(BlipText[1], "FEM_OFF");
                    if (m_PrefsMapLegend[2])
                        strcpy(BlipText[2], "FEM_ON");
                    else
                        strcpy(BlipText[2], "FEM_OFF");
                    if (m_PrefsMapLegend[3])
                        strcpy(BlipText[3], "FEM_ON");
                    else
                        strcpy(BlipText[3], "FEM_OFF");
                    if (m_PrefsMapLegend[4])
                        strcpy(BlipText[4], "FEM_ON");
                    else
                        strcpy(BlipText[4], "FEM_OFF");
                    CMenuSystem::InsertMenu(m_SysMenu, 1, NULL, BlipText[0], BlipText[1], BlipText[2], BlipText[3],
                                            BlipText[4], NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                }
                if (m_SysMenu >= 0)
                {
                    Int8 Accepted = CMenuSystem::CheckForAccept(m_SysMenu);
                    if (Accepted >= 0)
                    {
                        char BlipText[NUM_MAP_LEGEND_GROUPS][10];
                        m_PrefsMapLegend[Accepted] = !m_PrefsMapLegend[Accepted];
                        if (m_PrefsMapLegend[0])
                            strcpy(BlipText[0], "FEM_ON");
                        else
                            strcpy(BlipText[0], "FEM_OFF");
                        if (m_PrefsMapLegend[1])
                            strcpy(BlipText[1], "FEM_ON");
                        else
                            strcpy(BlipText[1], "FEM_OFF");
                        if (m_PrefsMapLegend[2])
                            strcpy(BlipText[2], "FEM_ON");
                        else
                            strcpy(BlipText[2], "FEM_OFF");
                        if (m_PrefsMapLegend[3])
                            strcpy(BlipText[3], "FEM_ON");
                        else
                            strcpy(BlipText[3], "FEM_OFF");
                        if (m_PrefsMapLegend[4])
                            strcpy(BlipText[4], "FEM_ON");
                        else
                            strcpy(BlipText[4], "FEM_OFF");
                        CMenuSystem::InsertMenu(m_SysMenu, 1, NULL, BlipText[0], BlipText[1], BlipText[2],
                                                BlipText[3], BlipText[4], NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                        if (CMenuSystem::CheckForSelected(m_SysMenu) == NUM_MAP_LEGEND_GROUPS - 1)
                            CMenuSystem::SetActiveMenuItem(m_SysMenu, 0);
                        else
                            CMenuSystem::SetActiveMenuItem(m_SysMenu, CMenuSystem::CheckForSelected(m_SysMenu) + 1);
                    }
                    // R1 let go
                    CPad *pPad = CPad::GetPad(0);
                    bool bReleased = !pPad->NewState.RightShoulder1 && pPad->OldState.RightShoulder1;
                    if (bReleased)
                    {
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                        CMenuSystem::SwitchOffMenu(m_SysMenu);
                        m_SysMenu = MENU_NONE;
                    }
                }

                if (MAP_PRESS_DUE(LastMapPress))
                    LastMapPress = GETTIMEINMILLISECONDS();

                FrontEndMenuManager.DisplayingMap = false;
            }
            break;
        case SCR_DISPLAY:  // the screen's position, with m_bAdjustingScreenPosition
            if (m_bAdjustingScreenPosition)
            {
                if (CPad::GetPad(0)->NewState.DPadRight || CPad::GetPad(0)->GetAnalogueLeftRight() > 0)
                {
                    if (ScreenXOffset < 256)
                        ScreenXOffset += 4;
                }
                if (CPad::GetPad(0)->NewState.DPadLeft || CPad::GetPad(0)->GetAnalogueLeftRight() < 0)
                {
                    if (ScreenXOffset > -256)
                        ScreenXOffset -= 4;
                }
                if (CPad::GetPad(0)->NewState.DPadDown || CPad::GetPad(0)->GetAnalogueUpDown() > 0)
                {
                    if (ScreenYOffset < 50)
                        ScreenYOffset++;
                }
                if (CPad::GetPad(0)->NewState.DPadUp || CPad::GetPad(0)->GetAnalogueUpDown() < 0)
                {
                    if (ScreenYOffset > -50)
                        ScreenYOffset--;
                }
                if (CPad::GetPad(0)->ButtonCrossJustDown())
                    InOptionsMenu = false;
                if (CPad::GetPad(0)->ButtonTriangleJustDown())
                {
                    m_bAdjustingScreenPosition = false;
                    InOptionsMenu = false;
                }
                SetScreenPosition(ScreenXOffset, ScreenYOffset);
            }
            break;
        }
    }
}

// The PS2's (0x23D160): the memory card's work for the screen that's up. The gallery's and the save game's screens
// do theirs on their second frame (the first one draws their "please wait" message), then show how it went
void CMenuManager::ProcessFileActions()
{
    switch (CurrentScreen)
    {
    case 49:
        if (PollMemoryCardSlotInfo(0) != false)
        {
            ProcessMemoryCardStatus();
            SwapTexturesRound(true);
            SwitchToNewScreen(SCR_GALLERY);
            recheckNumPhotos = true;
            InOptionsMenu = true;
        }
        break;
    case 50:
        if (PollMemoryCardSlotInfo(0) != false)
        {
            ProcessMemoryCardStatus();
            recheckNumPhotos = true;
            SwitchToNewScreen(44);
        }
        break;
    case 51:
        if (PollMemoryCardSlotInfo(0) != false)
        {
            ProcessMemoryCardStatus();
            if (CountGalleryPhotos())
            {
                SwapTexturesRound(true);
                SwitchToNewScreen(SCR_GALLERY);
                recheckNumPhotos = true;
                InOptionsMenu = true;
            }
            else
            {
                SwitchToNewScreen(SCR_GALLERY);
                InOptionsMenu = false;
            }
        }
        break;
    case 33:
        if (PollMemoryCardSlotInfo(0) != false)
        {
            ProcessMemoryCardStatus();
            SwitchToNewScreen(32);
        }
        break;
    case 34:
        if (PollMemoryCardSlotInfo(0) != false)
        {
            ProcessMemoryCardStatus();
            SwitchToNewScreen(SCR_GAME);
        }
        break;
    case 35:
        if (PollMemoryCardSlotInfo(0) != false)
        {
            ProcessMemoryCardStatus();
            SwitchToNewScreen(SCR_LOADGAME);
        }
        break;
    case 36:
        if (PollMemoryCardSlotInfo(0) != false)
        {
            ProcessMemoryCardStatus();
            SwitchToNewScreen(SCR_DELETEGAME);
        }
        break;
    case SCR_GALLERY:
        // the card's gone: the gallery empties
        if (InOptionsMenu && PollMemoryCardSlotInfo(0) == false)
        {
            recheckNumPhotos = true;
            CurrentSelectedRealPhoto = 0;
            CurrentMaxRealPhotos = 0;
            CurrentGallerySelected = 0;
            CurrentMaxGalleryImages = 0;
            SwapTexturesRound(false);
            if (m_bEnteredViaGallery)
            {
                SwitchToNewScreen(50);
                InOptionsMenu = true;
            }
            else
                InOptionsMenu = false;
        }
        break;
    case SCR_MISSIONPACKLIST:
    case SCR_LOADMISSION:
    case SCR_LOADGAME:
    case SCR_DELETEGAME:
    case SCR_SURETOLOAD:
    case SCR_SURETODELETE:
    case SCR_SAVEGAMELIST:
    case SCR_SAVEGAMEPROCEED:
    case 25:
    case 26:
    case 30:
    case 31:
    case 38:
    case 45:
    case 46:
    case 47:
    case 48:
    case 54:
        ProcessMemoryCardStatus();
        break;
    case 43:  // the gallery's photo, read from the card
    {
        static bool8 bReadPhoto;  // invented name
        int8 result = 0;
        if (!bReadPhoto)
        {
            bReadPhoto = true;
            break;
        }
        McChangeDirectory(0, SAVE_CARD_DIRECTORY);
        TheMemoryCard.PopulateFileTable(0, "*.DAT");
        int32 file = McOpenFile(0, "GALLERY.DAT", SCE_RDONLY);
        if (file >= 0)
        {
            McSeek(file, CurrentGallerySelected * MC_GALLERY_PICTURE_SIZE, 0);
            CStreaming::ImGonnaUseStreamingMemory();
            gallery_image_buffer = (char *)CMemoryMgr::Malloc(MC_GALLERY_PICTURE_SIZE, 0);
            CStreaming::IHaveUsedStreamingMemory();
            if (McRead(file, gallery_image_buffer, MC_GALLERY_PICTURE_SIZE) < 0)
                result = 2;
            else
                result = 1;
            if (McCloseFile(file) < 0)
                result = 2;
        }
        if (result == 1)
            SwitchToNewScreen(39);
        else
        {
            switch (result)
            {
            case 3:
                SwitchToNewScreen(49);
                break;
            default:
            case 2:
                JumpToGenericMessageScreen(37, "FEH_GAL", "FES_LCE");
                break;
            }
            InOptionsMenu = true;
            m_StartScreenTab = 7;
        }
        bReadPhoto = false;
        break;
    }
    case 41:  // the gallery's photo, deleted from the card
    {
        static bool8 bDeletePhoto;  // invented name
        TheMemoryCard.GetNumberOfGalleryPictures(0);
        if (CountGalleryPhotos() == 1)
        {
            CurrentScreen = 42;
            break;
        }
        int8 result = 0;
        if (!bDeletePhoto)
        {
            bDeletePhoto = true;
            break;
        }
        if (TheMemoryCard.PopulateSlotInfo(0) == 0)
        {
            recheckNumPhotos = true;
            SwitchToNewScreen(SCR_GALLERY);
        }
        else if (!TheMemoryCard.ValidateSaveDirectory(0))
            result = 2;
        else
        {
            McChangeDirectory(0, SAVE_CARD_DIRECTORY);
            TheMemoryCard.PopulateFileTable(0, "*.DAT");
        }
        if (result == 0)
        {
            McChangeDirectory(0, SAVE_CARD_DIRECTORY);
            TheMemoryCard.PopulateFileTable(0, "*.DAT");
            int32 file = McOpenFile(0, "GALLERY.DAT", SCE_WRONLY);
            result = 2;
            if (file >= 0)
            {
                char tag[8];
                result = 1;
                strcpy(tag, "EMPTY");
                McSeek(file, CurrentGallerySelected * MC_GALLERY_PICTURE_SIZE + MC_GALLERY_PICTURE_SIZE - 5, 0);
                if (McWrite(file, tag, 5) < 0)
                    result = 2;
                if (McCloseFile(file) < 0)
                    result = 2;
            }
        }
        if (result == 1 && !CountGalleryPhotos())
        {
            // the last photo: the file goes, and the directory with it if nothing else is in it
            TheMemoryCard.PopulateFileTable(0, "*.DAT");
            result = (int8)TheMemoryCard.DeleteMemoryCardFile(0, "GALLERY.DAT") != MC_ERR_SUCCESS ? 2 : 1;
            if (result == 1 && TheMemoryCard.CheckForExistingFiles(0, 0) == false)
                TheMemoryCard.DeleteSaveDirectory(0);
        }
        switch (result)
        {
        case 3:
            SwitchToNewScreen(51);
            break;
        case 2:
            JumpToGenericMessageScreen(37, "FEH_GAL", "FES_DEE");
            break;
        default:
        case 1:
            if (!CountGalleryPhotos())
                JumpToGenericMessageScreen(37, "FEH_GAL", "FES_DSC");
            else
                JumpToGenericMessageScreen(37, "FEH_GAL", "FEG_PRS");
            break;
        }
        InOptionsMenu = true;
        m_StartScreenTab = 7;
        recheckNumPhotos = true;
        bDeletePhoto = false;
        break;
    }
    case 42:  // the gallery's last photo, deleted from the card
    {
        static bool8 bDeleteGallery;  // invented name
        int8 result = 0;
        if (!bDeleteGallery)
        {
            bDeleteGallery = true;
            break;
        }
        if (TheMemoryCard.PopulateSlotInfo(0) == 0)
        {
            recheckNumPhotos = true;
            SwitchToNewScreen(SCR_GALLERY);
        }
        else if (McChangeDirectory(0, SAVE_CARD_DIRECTORY) != 0)
            result = 2;
        else
            TheMemoryCard.PopulateFileTable(0, "*.DAT");
        if (result == 0)
        {
            result = (int8)TheMemoryCard.DeleteMemoryCardFile(0, "GALLERY.DAT") != MC_ERR_SUCCESS ? 2 : 1;
            if (result == 1 && TheMemoryCard.CheckForExistingFiles(0, 0) == false)
                TheMemoryCard.DeleteSaveDirectory(0);
        }
        switch (result)
        {
        case 2:
            JumpToGenericMessageScreen(37, "FEH_GAL", "FES_DEE");
            break;
        case 3:
            SwitchToNewScreen(51);
            break;
        default:
        case 1:
            JumpToGenericMessageScreen(37, "FEH_GAL", "FES_DSC");
            break;
        }
        InOptionsMenu = true;
        m_StartScreenTab = 7;
        recheckNumPhotos = true;
        bDeleteGallery = false;
        break;
    }
    case 40:  // the photo taken, saved in the gallery
    {
        static bool8 bSavePhoto;  // invented name
        int8 result = 0;
        int32 slot = 0;
        if (!bSavePhoto)
        {
            bSavePhoto = true;
            break;
        }
        if (TheMemoryCard.PopulateSlotInfo(0) == 0)
        {
            recheckNumPhotos = true;
            result = 3;
        }
        else if (TheMemoryCard.PopulateSlotInfo(0) == 1)
            result = 5;
        else if (!(CurrentGallerySelected < CurrentMaxGalleryImages - 1 && TheMemoryCard.CheckSaveDirectory(0)))
        {
            if (TheMemoryCard.CheckSaveDirectory(0))
            {
                if (!TheMemoryCard.CheckSpaceForFile(0, 0x50))
                    result = 4;
            }
            else if (!TheMemoryCard.CheckSpaceForFile(0, 0x119))
                result = 4;
        }
        if (result == 0)
        {
            if (!TheMemoryCard.ValidateSaveDirectory(0))
                result = 2;
            else
            {
                McChangeDirectory(0, SAVE_CARD_DIRECTORY);
                slot = CurrentGallerySelected;
            }
        }
        uint16 numPhotos = TheMemoryCard.GetNumberOfGalleryPictures(0);
        if (result == 0)
        {
            int32 file;
            TheMemoryCard.PopulateFileTable(0, "*.DAT");
            if (numPhotos == 0)
                file = McOpenFile(0, "GALLERY.DAT", SCE_CREAT | SCE_WRONLY);
            else
            {
                file = McOpenFile(0, "GALLERY.DAT", SCE_RDWR);
                if (file < 0)
                    file = McOpenFile(0, "GALLERY.DAT", SCE_CREAT | SCE_WRONLY);
            }
            if (file >= 0)
            {
                char tag[8];
                strcpy(tag, "EMPTY");
                McSeek(file, slot * MC_GALLERY_PICTURE_SIZE + MC_GALLERY_PICTURE_SIZE - 5, 0);
                McWrite(file, tag, 5);
                McSeek(file, slot * MC_GALLERY_PICTURE_SIZE, 0);
                if (McWrite(file, gallery_image_buffer, MC_GALLERY_PICTURE_SIZE) < 0)
                    result = 2;
                else
                    result = 1;
                if (McCloseFile(file) < 0)
                    result = 2;
            }
            else
                result = 2;
        }
        switch (result)
        {
        case 2:
            SwitchToNewScreen(53);
            break;
        case 3:
            SwitchToNewScreen(50);
            break;
        case 5:
            CurrentScreen = 26;
            break;
        case 4:
            if (TheMemoryCard.CheckForExistingFiles(0, 0) == 1)
                JumpToGenericMessageScreen(37, "FEH_GAL", "SLNSPP");
            else if (TheMemoryCard.CheckForExistingFiles(0, 0) == 3)
                JumpToGenericMessageScreen(37, "FEH_GAL", "SLNSPA");
            else
                JumpToGenericMessageScreen(37, "FEH_GAL", "SLONDP");
            break;
        default:
        case 1:
            SwitchToNewScreen(52);
            break;
        }
        InOptionsMenu = true;
        m_StartScreenTab = 7;
        recheckNumPhotos = true;
        bSavePhoto = false;
        break;
    }
    case 29:  // the card formatted
    {
        static bool8 bFormat;  // invented name
        if (!bFormat)
        {
            bFormat = true;
            break;
        }
        SelectedSlot = 0;
        if (TheMemoryCard.FormatCard(0) == MC_ERR_SUCCESS)
        {
            if (m_bStartUpFrontEndRequested)
                SwitchToNewScreen(SCR_SAVE_WARNING_SCR);
            else
                SwitchToNewScreen(40);
        }
        else if (m_bStartUpFrontEndRequested)
            JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "FESZ_FF");
        else
            JumpToGenericMessageScreen(37, "FEH_GAL", "FESZ_FF");
        bFormat = false;
        break;
    }
    case SCR_DELETE_WARNING:
    {
        static bool8 bDelete;  // invented name
        if (!bDelete)
        {
            bDelete = true;
            break;
        }
        uint8 bDeleted = false;
        TheMemoryCard.DeleteSlot(SelectedSlot, false);
        if (TheMemoryCard.GetError() == MC_ERR_SUCCESS)
        {
            TheMemoryCard.PopulateSlotInfo(0);
            bDeleted = true;
        }
        if (bDeleted == true)
        {
            SwitchToNewScreen(SCR_DELETE_SUCCESS);
            CurrentOption = 1;
        }
        else
            JumpToGenericMessageScreen(SCR_LOAD_INFO, "FES_DEL", "FES_DEE");
        bDelete = false;
        break;
    }
    case SCR_SAVE_WARNING_SCR:
    {
        static bool8 bSave;  // invented name
        int8 error = 0;
        if (!bSave)
        {
            bSave = true;
            break;
        }
        ProcessMemoryCardStatus();
        // a mission pack's game is saved only with its script on the card
        bool8 bScriptFound = true;
        if (CGame::bMissionPackGame > 0)
        {
            sprintf(gString, "SCR%d.SCM", CGame::bMissionPackGame);
            int32 file = McOpenFile(0, gString, SCE_RDONLY);
            if (file >= 0)
                McCloseFile(file);
            else
                bScriptFound = false;
        }
        if (bScriptFound || !CGame::bMissionPackGame)
        {
            TheMemoryCard.SaveSlot(SelectedSlot);
            error = TheMemoryCard.GetError();
        }
        if (error == MC_ERR_SUCCESS && (bScriptFound || !CGame::bMissionPackGame))
            SwitchToNewScreen(SCR_SAVE_SUCCESS);
        else if (CGame::bMissionPackGame > 0 && !bScriptFound)
            JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "FES_NIM");
        else
        {
            TheMemoryCard.SetErrorMessage();
            switch (TheMemoryCard.GetError())
            {
            case MC_ERR_SPACE:
            case MC_ERR_DELETE:
            case MC_ERR_WRITE_FULL:
                if (CGame::bMissionPackGame > 0)
                    JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "SLONDM");
                else if (TheMemoryCard.CheckForExistingFiles(0, 3) == false &&
                         TheMemoryCard.CheckForExistingFiles(0, 0) == 1)
                    JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "SLONPH");
                else
                    JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", TheMemoryCard.pErrorMessage);
                break;
            default:
                JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "FES_CMP");
                break;
            }
        }
        bSave = false;
        break;
    }
    case SCR_LOAD_WARNING:
    {
        static bool8 bLoad;  // invented name
        if (!bLoad)
        {
            bLoad = true;
            break;
        }
        TheMemoryCard.PopulateSlotInfo(0);
        if (CGenericGameStorage::CheckSlotDataValid(SelectedSlot))
        {
            FrontEndMenuManager.MessageScreen("FELD_WR", true, false);
            DoSettingsBeforeStartingAGame();
            m_bDontDrawFrontEnd = true;
            CGame::bMissionPackGame = 0;
            WantsToLoad = true;
        }
        else
            JumpToGenericMessageScreen(SCR_LOAD_INFO, "FET_LG", "FES_LCE");
        bLoad = false;
        break;
    }
    }
}

// The PS2's (0x23ED40): the pad's buttons. Outside the options (InOptionsMenu) the shoulders' and the d-pad's
// directions move between the eight pages (m_StartScreenTab, as DrawFrontEnd lays them out) and cross opens a page's
// options; inside them triangle goes back out, and the d-pad works the options
void CMenuManager::UserInput()
{
    Int32 LeftRight = 0;  // an int on the PS2 (0x23FBF4), passed on as a byte
    bool8 GoDownMenu;
    bool8 GoUpMenu = false;
    GoDownMenu = false;
    bool8 EnterMenuOption = false;

    if (!InOptionsMenu || (m_bStartUpFrontEndRequested && CurrentScreen == 32))
    {
        if (CPad::GetPad(0)->ButtonTriangleJustDown())
            m_bDontDrawFrontEnd = true;
    }
    else if (m_bStartUpFrontEndRequested && CPad::GetPad(0)->ButtonTriangleJustDown() && CurrentScreen != SCR_SAVE_WARNING_SCR &&
             CurrentScreen != 29 && GetNumberOfMenuOptions() > 1)
    {
        if (CurrentScreen != 32)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
        SwitchToNewScreen(32);
    }

    if (!InOptionsMenu)
    {
        if (m_bEnteredViaGallery)
        {
            m_bDontDrawFrontEnd = true;
            return;
        }
        m_bFakeEnteredViaGallery = false;
        if (CPad::GetPad(0)->ButtonCrossJustDown())
        {
            bool8 bEnter = false;
            if (CurrentScreen == SCR_GALLERY)
            {
                if (TheMemoryCard.PopulateSlotInfo(0) != 0 && CountGalleryPhotos() && !recheckNumPhotos)
                    bEnter = true;
            }
            else if (CurrentScreen == SCR_MAP)
            {
                if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
                {
                    bEnter = true;
                    m_bWaitingForMapStreaming = true;
                    m_bAllStreamingStuffLoaded = false;
                }
            }
            else if (CurrentScreen != SCR_BRIEF ||
                     (CurrentScreen == SCR_BRIEF &&
                      ((BriefDisplay < BRIEF_DISPLAY_MAX && CMessages::PreviousBriefs[BriefDisplay + 1].pMessage) ||
                       BriefDisplay > NUM_BRIEFS_SHOWN - 1)))
                bEnter = true;

            if (bEnter)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                AudioEngine.Service();
                InOptionsMenu = true;
                CurrentOption = 0;
                if (CurrentScreen == SCR_AUDIO)
                    AudioEngine.StartRadio(m_PrefsRadioStation, 0);
                if (CurrentScreen == SCR_MAP || CurrentScreen == SCR_GALLERY)
                    SwapTexturesRound(true);
            }
        }

        // the pages: four on the top row, four below
        bool8 bChanged = false;
        if (CheckFrontEndLeftInput())
        {
            if (!CPad::GetPad(0)->NewState.ButtonCross)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                switch (m_StartScreenTab)
                {
                case 1:
                    m_StartScreenTab = 4;
                    break;
                case 2:
                    m_StartScreenTab = 1;
                    break;
                case 3:
                    m_StartScreenTab = 2;
                    break;
                case 4:
                    m_StartScreenTab = 3;
                    break;
                case 5:
                    m_StartScreenTab = 8;
                    break;
                case 6:
                    m_StartScreenTab = 5;
                    break;
                case 7:
                    m_StartScreenTab = 6;
                    break;
                case 8:
                    m_StartScreenTab = 7;
                    break;
                }
                bChanged = true;
            }
        }
        if (CheckFrontEndRightInput())
        {
            if (!CPad::GetPad(0)->NewState.ButtonCross)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                switch (m_StartScreenTab)
                {
                case 1:
                    m_StartScreenTab = 2;
                    break;
                case 2:
                    m_StartScreenTab = 3;
                    break;
                case 3:
                    m_StartScreenTab = 4;
                    break;
                case 4:
                    m_StartScreenTab = 1;
                    break;
                case 5:
                    m_StartScreenTab = 6;
                    break;
                case 6:
                    m_StartScreenTab = 7;
                    break;
                case 7:
                    m_StartScreenTab = 8;
                    break;
                case 8:
                    m_StartScreenTab = 5;
                    break;
                }
                bChanged = true;
            }
        }
        if (CheckFrontEndUpInput() || CheckFrontEndDownInput())
        {
            if (!CPad::GetPad(0)->NewState.ButtonCross)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                switch (m_StartScreenTab)
                {
                case 1:
                    m_StartScreenTab = 5;
                    break;
                case 2:
                    m_StartScreenTab = 6;
                    break;
                case 3:
                    m_StartScreenTab = 7;
                    break;
                case 4:
                    m_StartScreenTab = 8;
                    break;
                case 5:
                    m_StartScreenTab = 1;
                    break;
                case 6:
                    m_StartScreenTab = 2;
                    break;
                case 7:
                    m_StartScreenTab = 3;
                    break;
                case 8:
                    m_StartScreenTab = 4;
                    break;
                }
                bChanged = true;
            }
        }
        if (bChanged && !m_bStartUpFrontEndRequested)
        {
            SwitchToNewScreen(SCR_STATS);
            switch (m_StartScreenTab)
            {
            case 1:
                CurrentScreen = SCR_GAME;
                break;
            case 2:
                CurrentScreen = SCR_BRIEF;
                break;
            case 3:
                CurrentScreen = SCR_MAP;
                break;
            case 4:
                CurrentScreen = SCR_STATS;
                break;
            case 5:
                CurrentScreen = 24;
                break;
            case 6:
                CurrentScreen = SCR_AUDIO;
                break;
            case 7:
                CurrentScreen = SCR_GALLERY;
                recheckNumPhotos = true;
                break;
            case 8:
                CurrentScreen = SCR_DISPLAY;
                break;
            }
        }
    }
    else
    {
        LeftRight = 0;
        bool8 bRight = false;
        bool8 bLeft = false;
        AdditionalOptionInput(&GoUpMenu, &GoDownMenu);

        // the sliders' sounds as the button's let go
        if (CPad::GetPad(0)->DPadLeftJustUp() || CPad::GetPad(0)->DPadRightJustUp() ||
            CPad::GetPad(0)->GetAnaloguePadLeftJustUp() || CPad::GetPad(0)->GetAnaloguePadRightJustUp())
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_PS2_SLIDER_SFXVOLUME:
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_NOISE_TEST, 0.0f, 1.0f);
                break;
            case MENUOPT_PS2_SLIDER_BRIGHTNESS:
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                break;
            }
        }

        if (CPad::GetPad(0)->ButtonCrossJustDown())
        {
            if (CurrentScreen == 33)
            {
                if (CurrentScreen != 32 && CurrentOption != 2)
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                SwitchToNewScreen(32);
            }
            else if (CurrentScreen == SCR_BRIEF && InOptionsMenu)
                EnterMenuOption = false;
            else if (CurrentScreen == SCR_SAVEGAMELIST)
            {
                if (CurrentOption != 9)
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                EnterMenuOption = true;
            }
            else if (CurrentScreen == SCR_LOADGAME || CurrentScreen == SCR_DELETEGAME)
                EnterMenuOption = true;
            else
            {
                switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
                {
                case 23:
                    EnterMenuOption = true;
                    break;
                case 8:
                case 11:
                case 12:
                case 28:
                case 13:
                case 36:
                case 7:
                case 17:
                case 30:
                    // the on/off options
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    ProcessOnOffMenuOptions();
                    break;
                case 4:
                    EnterMenuOption = true;
                    break;
                case 5:
                    EnterMenuOption = true;
                    break;
                case 35:
                case 19:
                case 29:
                case 31:
                    // the options with values: cross turns them on one
                    LeftRight = 1;
                case 2:
                case 15:
                case 16:
                case 14:
                    EnterMenuOption = false;
                    break;
                default:
                    EnterMenuOption = true;
                    break;
                }
            }
        }

        if (!m_bAdjustingScreenPosition)
        {
            if (CheckFrontEndDownInput())
                GoDownMenu = true;
            if (CheckFrontEndUpInput())
                GoUpMenu = true;
        }

        if (CPad::GetPad(0)->ButtonTriangleJustDown())
        {
            if (!m_bStartUpFrontEndRequested && !(CurrentScreen == SCR_GALLERY && InOptionsMenu) &&
                CurrentScreen != SCR_SAVE_WARNING_SCR && CurrentScreen != SCR_DELETE_WARNING &&
                CurrentScreen != SCR_LOAD_WARNING && CurrentScreen != 29 && CurrentScreen != 40 &&
                CurrentScreen != 42 && CurrentScreen != 43 && CurrentScreen != 41 && GetNumberOfMenuOptions() > 1 &&
                !AudioEngine.IsRadioRetuneInProgress())
            {
                InOptionsMenu = false;
                if (m_bEnteredViaGallery)
                    m_bDontDrawFrontEnd = true;
                m_StatsScrollSpeed = STATS_SCROLL_SPEED_NORMAL;
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                switch (CurrentScreen)
                {
                case SCR_MAP:
                    CRadar::RemoveRadarSections();
                case SCR_GALLERY:
                    InOptionsMenu = false;
                    SwapTexturesRound(false);
                    break;
                case SCR_STATS:
                case SCR_GAME:
                case SCR_BRIEF:
                case 24:
                case SCR_DISPLAY:
                    break;
                case SCR_AUDIO:
                    AudioEngine.StopRadio(NULL, false);
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
                    break;
                }
            }
        }

        // a slider moves while the d-pad's held, every MENU_KEY_REPEAT_TIME
        if (CPad::GetPad(0)->NewState.DPadLeft)
        {
            static UInt32 LastLeftTime;  // invented name
            if (CTimer::m_snTimeInMillisecondsPauseMode - LastLeftTime > MENU_KEY_REPEAT_TIME)
            {
                switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
                {
                case MENUOPT_PS2_SLIDER_MUSICVOLUME:
                case MENUOPT_PS2_SLIDER_SFXVOLUME:
                case MENUOPT_PS2_SLIDER_BRIGHTNESS:
                    bLeft = true;
                    break;
                }
                LastLeftTime = CTimer::m_snTimeInMillisecondsPauseMode;
            }
        }
        else if (CPad::GetPad(0)->NewState.DPadRight)
        {
            static UInt32 LastRightTime;  // invented name
            if (CTimer::m_snTimeInMillisecondsPauseMode - LastRightTime > MENU_KEY_REPEAT_TIME)
            {
                switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
                {
                case MENUOPT_PS2_SLIDER_MUSICVOLUME:
                case MENUOPT_PS2_SLIDER_SFXVOLUME:
                case MENUOPT_PS2_SLIDER_BRIGHTNESS:
                    bRight = true;
                    break;
                }
                LastRightTime = CTimer::m_snTimeInMillisecondsPauseMode;
            }
        }

        if (CheckFrontEndRightInput())
            bRight = true;
        if (CheckFrontEndLeftInput())
            bLeft = true;
        if (bRight)
            LeftRight++;
        if (bLeft)
            LeftRight--;

        if (LeftRight)
        {
            if (CurrentScreen == 24 || CurrentScreen == SCR_STATS || CurrentScreen == SCR_AUDIO ||
                CurrentScreen == SCR_DISPLAY)
            {
                switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
                {
                case MENUOPT_PS2_SLIDER_MUSICVOLUME:
                case MENUOPT_PS2_SLIDER_SFXVOLUME:
                case MENUOPT_PS2_SLIDER_BRIGHTNESS:
                case 37:
                case 19:
                    break;
                case 2:
                    // the stats' scroll: no sound once it's as fast as it goes
                    if (LeftRight > 0 && (m_StatsScrollSpeed != STATS_SCROLL_SPEED_FAST || !m_StatsScrollDirection))
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                    else if (LeftRight < 0 && (m_StatsScrollSpeed != STATS_SCROLL_SPEED_FAST || m_StatsScrollDirection))
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
                    break;
                default:
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    break;
                }
            }
        }
    }

    ProcessUserInput(GoDownMenu, GoUpMenu, EnterMenuOption, false, LeftRight);
}

void CMenuManager::SetFrontEndRenderStates()
{
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

// without PC's members, which the PS2's CMenuManager doesn't have (the user tracks, the resolution, the mouse and
// joystick settings)
void CMenuManager::SetDefaultPreferences(int8 ScreenToDefault)
{
    switch (ScreenToDefault)
    {
    case SCR_AUDIO:
        m_PrefsSfxVolume = VOLUME_MAX;
        m_PrefsMusicVolume = VOLUME_MAX;
        m_PrefsAudioOutputMode = AE_OUTPUT_MODE_STEREO;
        m_PrefsUseBass = true;
        m_PrefsAutoRetune = true;
        AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
        AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
        AudioEngine.SetBassEnhanceOnOff(FrontEndMenuManager.m_PrefsUseBass);
        AudioEngine.SetRadioAutoRetuneOnOff(FrontEndMenuManager.m_PrefsAutoRetune);
        break;
    case SCR_DISPLAY:
    case SCR_DISPLAY_ADVANCED:
        g_fx.SetFxQuality(FX_QUALITY_HIGH);
        m_PrefsBrightness = BRIGHTNESS_DEFAULT;
        gamma.setGamma(GAMMA_DEFAULT, true);
        m_PrefsLOD = LOD_DEFAULT;
        CRenderer::SetLodDistanceScale(m_PrefsLOD);
        m_PrefsFrameLimiter = true;
        m_PrefsDisplayHud = true;
        m_PrefsUseWideScreen = false;
        m_PrefsShowLegend = false;
        m_PrefsRadarMode = 0;
        for (int32 i = 0; i < NUM_MAP_LEGEND_GROUPS; i++)
            m_PrefsMapLegend[i] = true;
        m_PrefsShowSubtitles = false;
        break;
    case SCR_CONTROLLER_CONFIG_PC:
        MousePointerStateHelper.SetUpAndDownInverted(false);
        CVehicle::m_bEnableMouseSteering = false;
        CCamera::m_fMouseAccelHorzntl = MOUSE_ACCEL_DEFAULT;
        CCamera::m_bUseMouse3rdPerson = true;
        CVehicle::m_bEnableMouseFlying = true;
        break;
    }
}

// Android's CalculateMapLimits (MobileMenuMap.cpp), there a function of its own without the widescreen test. The
// parentheses decide the load order (without them on the first two, pLeft is loaded before the bottom's sum)
void CMenuManager::CalculateMapLimits(float *pTop, float *pBottom, float *pLeft, float *pRight)
{
    *pTop = (MAP_OFFSET_Y - NEW_MAP_SCALE);
    *pBottom = (MAP_OFFSET_Y + NEW_MAP_SCALE);
    *pLeft = (MAP_OFFSET_X - NEW_MAP_SCALE);
    *pRight = (MAP_OFFSET_X + NEW_MAP_SCALE);
}

bool8 CMenuManager::HasLanguageChanged()
{
    if (m_previousLanguage != m_PrefsLanguage)
    {
        m_previousLanguage = m_PrefsLanguage;
        return true;
    }
    return false;
}

void CMenuManager::ProcessStreaming(bool8 bLoadAllModels)
{
    if (m_bMenuActive && CurrentScreen == SCR_MAP && InOptionsMenu && !m_bWaitingForMapStreaming)
    {
        float SECTION_SCALE = NEW_MAP_SCALE / (RADAR_NUM_TILES / 2);

        float xxx = MAP_OFFSET_X - NEW_MAP_SCALE;
        float yyy = MAP_OFFSET_Y - NEW_MAP_SCALE;

        // stream in the map's sections (12x12) on screen or within three sections of it, and drop the others (as
        // Android's Menu_MapUpdate, with PC's screen edges)
        for (uint8 i = 0; i < RADAR_NUM_TILES; i++)
        {
            for (uint8 j = 0; j < RADAR_NUM_TILES; j++)
            {
                if (xxx + i * SECTION_SCALE > MAP_WINDOW_LEFT - SECTION_SCALE * MAP_STREAM_MARGIN &&
                    yyy + j * SECTION_SCALE > MAP_WINDOW_TOP - SECTION_SCALE * MAP_STREAM_MARGIN &&
                    xxx + (i + 1) * SECTION_SCALE < MAP_WINDOW_RIGHT + SECTION_SCALE * MAP_STREAM_MARGIN &&
                    yyy + (j + 1) * SECTION_SCALE < MAP_WINDOW_BOTTOM + SECTION_SCALE * MAP_STREAM_MARGIN)
                    CRadar::RequestMapSection(i, j);
                else
                    CRadar::RemoveMapSection(i, j);
            }
        }

        if (!bLoadAllModels)
            CStreaming::LoadRequestedModels();
        else
        {
            CStreaming::LoadAllRequestedModels(false);
            m_bAllStreamingStuffLoaded = false;
        }
    }
}

uint8 CMenuManager::GetNumberOfMenuOptions()
{
    static int32 oldCurrentScreen = FRONTEND_NONE;
    static uint8 num_options = 0;

    // the PS2's (0x23e440): the gallery is one of the screens of two options, and its actions are its own
    if (CurrentScreen == SCR_MAP || CurrentScreen == SCR_GALLERY || CurrentScreen == SCR_BRIEF)
        return 2;

    if (oldCurrentScreen != CurrentScreen)
    {
        num_options = 0;
        for (uint8 c = 0; c < NUM_MENU_ENTRIES; c++)
        {
            if (aScreens[CurrentScreen].m_aEntries[c].m_nAction == MENUOPT_NONE)
                break;
            if (aScreens[CurrentScreen].m_aEntries[c].m_nAction != MENU_PS2_SUBTITLE &&
                aScreens[CurrentScreen].m_aEntries[c].m_nAction != MENUOPT_PS2_SKIP)
                num_options++;
        }
        oldCurrentScreen = CurrentScreen;
    }
    return num_options;
}

// The parentheses round SetScaleLang's first argument decide where cl puts its `add esp, 8` (after the load of
// Rectangle.bottom without them)
void CMenuManager::DrawWindow(const CRect &Rectangle, char *Header, uint8 FadedAmount, CRGBA colour, uint8 swirls,
                              bool8 background)
{
    float pos;

    if (background)
        CSprite2d::DrawRect(Rectangle, colour);
    if (Header && Header[0])
    {
        CFont::SetWrapx(Rectangle.right);
        CFont::SetColor(CRGBA(225 - FadedAmount, 225 - FadedAmount, 225 - FadedAmount, 255));
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetEdge(2);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetFontStyle(FO_FONT_STYLE_BANK);
        CFont::SetScaleLang((DEFAULT_SCREEN_WIDTH / DEFAULT_HUD_WIDTH),
                            1.4f * (DEFAULT_SCREEN_HEIGHT / DEFAULT_HUD_HEIGHT));
        if (Rectangle.bottom < Rectangle.top)
            pos = Rectangle.bottom;
        else
            pos = Rectangle.top;
        CFont::PrintString(Rectangle.left + 10.0f * (DEFAULT_SCREEN_WIDTH / DEFAULT_HUD_WIDTH),
                           pos - 16.0f * (DEFAULT_SCREEN_HEIGHT / DEFAULT_HUD_HEIGHT), TheText.Get(Header));
    }
}

// The PS2's (0x23E650): the font scale and the box's 22-pixel margin in its fixed screen size, no StretchX/StretchY
void CMenuManager::DrawWindowedText(float x, float y, float width, char *Header, char *Body, uint8 align)
{
    CRect TextBox;

    CFont::SetWrapx(x + width - SCALE_HUD_X(10.0f));
    CFont::SetRightJustifyWrap(x - width + SCALE_HUD_X(10.0f));
    CFont::SetCentreSize(width - 2.0f * SCALE_HUD_X(10.0f));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetOrientation(align);
    CFont::SetScale(0.7f, 1.0f);
    CFont::GetTextRect(&TextBox, x, y, TheText.Get(Body));
    TextBox.left -= 4.0f;
    TextBox.bottom += 22.0f;
    CSprite2d::DrawRect(TextBox, CRGBA(0, 0, 0, 190));

    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetEdge(2);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetScaleLang(1.1f * (DEFAULT_SCREEN_WIDTH / DEFAULT_HUD_WIDTH),
                        1.4f * (DEFAULT_SCREEN_HEIGHT / DEFAULT_HUD_HEIGHT));
    CFont::SetWrapx(TextBox.right);
    if (Header && Header[0])
        CFont::PrintString(TextBox.left + 20.0f * (DEFAULT_SCREEN_WIDTH / DEFAULT_HUD_WIDTH),
                           TextBox.top - 16.0f * (DEFAULT_SCREEN_HEIGHT / DEFAULT_HUD_HEIGHT), TheText.Get(Header));

    if (Body && Body[0])
    {
        CFont::SetWrapx(x + width - SCALE_HUD_X(10.0f));
        CFont::SetRightJustifyWrap(x - width + SCALE_HUD_X(10.0f));
        CFont::SetCentreSize(width - 2.0f * SCALE_HUD_X(10.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetOrientation(align);
        CFont::SetScale(0.7f, 1.0f);
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::PrintString(x, 15.0f * (DEFAULT_SCREEN_HEIGHT / DEFAULT_HUD_HEIGHT) + y, TheText.Get(Body));
    }
}

// The PS2's (0x23E960): nothing on screen 6 in the options menu; the frame begun and ended with DoRWStuffStartOfFrame
// and DoRWStuffEndOfFrame (black when clearing) instead of the camera's update and the first DrawRect
void CMenuManager::MessageScreen(const char *pMsg, bool bClearScreen, bool bLoadingScreen)
{
    // the PS2's tests its screen 6, the gallery (0x23e964), where PC's tests SCR_NEWGAME (6 on PC)
    if (CurrentScreen == SCR_GALLERY && InOptionsMenu)
        return;
    if (!bLoadingScreen)
    {
        if (bClearScreen)
        {
            if (!DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255))
                return;
        }
        else if (!DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0))
            return;
    }
    CSprite2d::SetRecipNearClip();
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    CRect ScreenRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT);
    CRGBA ScreenColor(255, 255, 255, 255);
    if (bClearScreen)
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
    SmallMessageScreen(pMsg, false, false);
    RenderFontBuffer();
    if (!bLoadingScreen)
        DoRWStuffEndOfFrame();
}

// SCALE_HUD_X: libGTASA has the conversion, divide and multiply of each `10.0f` margin in
// DrawWindowedText at one column, a macro's

CMenuManager::~CMenuManager()
{
    UnloadTextures();
}

// The PS2's (0x23ead0): it renders the font buffer and clears the screen itself when m_bMenuActive is set, and draws the window before setting up the
// font; the window's far corner in whole pixels
void CMenuManager::SmallMessageScreen(const char *pMsg, bool bFlag2, bool bRenderFontBuffer)
{
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    if (m_bMenuActive)
    {
        if (bRenderFontBuffer)
        {
            RenderFontBuffer();
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, DEFAULT_SCREEN_WIDTH, DEFAULT_SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
        }
    }
    DrawWindow(CRect(95.0f, 125.0f, (float)(DEFAULT_SCREEN_WIDTH - 95), (float)(DEFAULT_SCREEN_HEIGHT - 165)), NULL, 0,
               CRGBA(0, 0, 0, 255), SWIRLS_NONE, true);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetCentreSize(430.0f);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
    CFont::SetDropShadowPosition(0);
    CFont::SetScale(0.56f, 1.0f);

    Int16 num_lines = CFont::GetNumberLines(320.0f, 135.0f, TheText.Get(pMsg));
    Int32 y_position;
    if (num_lines > 1) {
        float line_height = 9.0f; // the PS2 loads 9.0f after converting num_lines (0x23ec58)
        y_position = 200.0f - num_lines * line_height;
    } else
        y_position = 190;

    char *pMessageString = TheText.Get(pMsg);
    if (!TheText.IsBasicTextLoaded())
    {
        if (_stricmp("NOCD", pMsg) || _stricmp("OPENCD", pMsg) || _stricmp("WRONGCD", pMsg) ||
            _stricmp("CDERROR", pMsg))
            AsciiToGxtChar(TheText.GetLoadedCDErrorText(), pMessageString);
    }
    CFont::PrintString(320.0f, y_position, pMessageString);
}

#pragma auto_inline on
// The PS2's (0x23FDB0, invented name): the memory card's slot info (PopulateSlotInfo's result), read the first time
// and again once it's older than the interval (200ms for 0)
uint8 CMenuManager::PollMemoryCardSlotInfo(uint32 interval)
{
    static uint8 SlotInfoResult;
    static int8 bSlotInfoRead;
    static uint32 SlotInfoTime;

    if (!interval)
        interval = 200;
    if (!bSlotInfoRead)
    {
        SlotInfoResult = TheMemoryCard.PopulateSlotInfo(0);
        bSlotInfoRead = true;
    }
    if (CTimer::m_snTimeInMillisecondsPauseMode - SlotInfoTime > interval)
    {
        SlotInfoResult = TheMemoryCard.PopulateSlotInfo(0);
        SlotInfoTime = CTimer::m_snTimeInMillisecondsPauseMode;
    }
    return SlotInfoResult;
}

// The PS2's (0x23FE40, invented name): the screen the memory card's state calls for: with no card, the card screens'
// own (the pause menu's when m_bStartUpFrontEndRequested is set), and a message screen when the state changes
void CMenuManager::ProcessMemoryCardStatus()
{
    static int32 PreviousCardScreen = FRONTEND_NONE;

    switch (PollMemoryCardSlotInfo(0))
    {
    case MC_ERR_NONE:
        recheckNumPhotos = 1;
        if (m_bStartUpFrontEndRequested)
        {
            SwitchToNewScreen(33);
            break;
        }
        switch (CurrentScreen)
        {
        case SCR_DELETEGAME:
        case SCR_SURETODELETE:
            SwitchToNewScreen(36);
            break;
        case 46:
        case 47:
        case 45:
            SwitchToNewScreen(51);
            break;
        case 48:
            SwitchToNewScreen(49);
            break;
        case 38:
            SwapTexturesRound(false);
        case 54:
            SwitchToNewScreen(50);
            break;
        case 26:
            SwitchToNewScreen(50);
            break;
        case SCR_MISSIONPACKLIST:
        case SCR_LOADMISSION:
            SwitchToNewScreen(34);
            break;
        case SCR_LOADGAME:
        case SCR_SURETOLOAD:
        default:
            SwitchToNewScreen(35);
            break;
        }
    case MC_ERR_SPACE:
    case MC_ERR_WRITE_FULL:
        if (m_bStartUpFrontEndRequested && PreviousCardScreen != CurrentScreen)
            SwitchToNewScreen(30);
        break;
    case MC_ERR_DELETE:
        if (m_bStartUpFrontEndRequested && PreviousCardScreen != CurrentScreen)
            SwitchToNewScreen(31);
        break;
    case MC_ERR_NOFORMAT:
        if (m_bStartUpFrontEndRequested && CurrentScreen == SCR_SAVEGAMELIST)
            SwitchToNewScreen(25);
        break;
    }
    PreviousCardScreen = CurrentScreen;
}
#pragma auto_inline reset

// The PS2's (0x2408B0, invented name): the load's result (FES_LOC loaded, FES_LOE not), for a hundred frames
void CMenuManager::DisplayLoadResultMessage(bool8 bLoaded)
{
    DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);
    if (!CheckControllerDisconnected(true))
    {
        if (!bLoaded)
            MessageScreen("FES_LOE", true, false);
        else
            MessageScreen("FES_LOC", true, false);
    }
    RenderFontBuffer();
    DoRWStuffEndOfFrame();
    for (int32 i = 0; i < 100; i++)
    {
        if (!bLoaded)
            MessageScreen("FES_LOE", true, false);
        else
            MessageScreen("FES_LOC", true, false);
    }
}

// The PS2's (0x2409B0, invented name): main's check of the memory card at start-up. Without a card, or without room on
// it, a menu offers to go on without saving (FEM_RET) or to look again (FEM_YES)
void CMenuManager::CheckMemoryCardAtStartUp()
{
    static uint32 CardCheckTime = 200;

    const char *pMessage = NULL;
    LoadCodeOverlay("mc.pm", _overlay_load);
    bool8 bCardReady = false;
    uint8 result = 0;
    CFont::SetAlphaFade(255.0f);
    DefinedState2d();
    if (TheMemoryCard.CheckCardStateAtGameStartUp(0) != 0)
    {
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
        CRGBA white(255, 255, 255, 255);  // made and unused (0x240A54)
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, 640.0f, 448.0f), CRGBA(0, 0, 0, 255));
        SmallMessageScreen("MCDNCK", false, true);
        RenderFontBuffer();
        DoRWStuffEndOfFrame();
    }
    CTimer::Initialise();
    CTimer::StartUserPause();

    uint8 menu = CMenuSystem::CreateNewMenu(0, NULL, 170.0f, 310.0f, 300.0f, 1, 1, 1, 0);
    CMenuSystem::InsertMenu(menu, 0, NULL, "FEM_RET", "FEM_YES", NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                            NULL);
    while (result != 1 && !bCardReady)
    {
        CTimer::Update();
        CPad::UpdatePads();
        if (!CheckControllerDisconnected(true))
        {
            if (CTimer::GetCurrentTimeInMilleseconds() - CardCheckTime > 200 || result == 2)
            {
                switch (TheMemoryCard.CheckCardStateAtGameStartUp(0))
                {
                case 3:
                    pMessage = "MCDNSP";
                    break;
                case 0:
                    bCardReady = true;
                    break;
                case 1:
                    pMessage = "MCGNDP";
                    break;
                case 2:
                    pMessage = "MCGNDP";
                    break;
                }
                CardCheckTime = CTimer::GetCurrentTimeInMilleseconds();
                result = 0;
            }
            DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
            CRGBA white(255, 255, 255, 255);  // made and unused (0x240C68)
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, 640.0f, 448.0f), CRGBA(0, 0, 0, 255));
            if (!bCardReady && pMessage)
            {
                SmallMessageScreen(pMessage, false, true);
                CMenuSystem::Process(-99);
                DisplayHelperTextPS2(0, true);
                switch (CMenuSystem::CheckForAccept(menu))
                {
                case 1:
                    result = 1;
                    break;
                case 0:
                    result = 2;
                    break;
                case -99:  // nothing chosen yet
                    break;
                }
            }
        }
        else
            bCardReady = false;
        RenderFontBuffer();
        DoRWStuffEndOfFrame();
    }

    CTimer::EndUserPause();
    CTimer::Stop();
    CMenuSystem::SwitchOffMenu(menu);
    CPad::GetPad(0)->JustOutOfFrontEnd = 0;
    m_bActivateMenuNextFrame = false;
}

// The PS2's (0x240DB0): the mission pack's script (SCR<n>.SCM) has to be on the memory card. Without it a menu asks
// for the card (INSMCP) until the script is found, or the player picks the main game
bool8 CMenuManager::CheckMissionPackValidMenu()
{
    LoadCodeOverlay("mc.pm", _overlay_load);
    TheMemoryCard.PopulateSlotInfo(0);
    sprintf(gString, "SCR%d.SCM", CGame::bMissionPackGame);
    int32 file = McOpenFile(0, gString, SCE_RDONLY);
    if (file >= 0)
    {
        McCloseFile(file);
        ForgetCodeOverlay();
        return true;
    }

    uint8 state = 2;
    uint8 menu = CMenuSystem::CreateNewMenu(0, NULL, 170.0f, 310.0f, 300.0f, 1, 1, 1, 0);
    CMenuSystem::InsertMenu(menu, 0, NULL, "FEM_RET", "FEM_SNG", NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                            NULL);
    CTimer::StartUserPause();

    uint8 result;
    while ((result = state) == 2)
    {
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
        CRGBA white(255, 255, 255, 255);  // made and unused (0x240EF0)
        CRGBA black(0, 0, 0, 255);
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, 640.0f, 448.0f), black);
        SmallMessageScreen("INSMCP", false, true);
        CPad::UpdatePads();
        AudioEngine.Service();
        if (!CheckControllerDisconnected(false))
        {
            CMenuSystem::Process(-99);
            DisplayHelperTextPS2(0, true);
            TheMemoryCard.PopulateSlotInfo(0);
            sprintf(gString, "SCR%d.SCM", CGame::bMissionPackGame);
            file = McOpenFile(0, gString, SCE_RDONLY);
            if (file >= 0)
            {
                state = 1;
                McCloseFile(file);
            }
            if (state != 1)
            {
                switch (CMenuSystem::CheckForAccept(menu))
                {
                case 1:
                    CGame::bMissionPackGame = 0;
                    state = 0;
                    DoSettingsBeforeStartingAGame();
                    break;
                case 0:
                    state = 2;
                    break;
                case -99:  // nothing chosen yet
                    break;
                }
            }
        }
        RenderFontBuffer();
        DoRWStuffEndOfFrame();
    }

    CTimer::EndUserPause();
    CMenuSystem::SwitchOffMenu(menu);
    ForgetCodeOverlay();

    if (result == 0)
    {
        CGame::bMissionPackGame = 0;
        FrontEndMenuManager.MessageScreen("RESTART", true, false);
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);
        DoRWStuffEndOfFrame();
        FrontEndMenuManager.DoSettingsBeforeStartingAGame();
        m_bActivateMenuNextFrame = false;
        return false;
    }

    FrontEndMenuManager.MessageScreen("FELM_WR", true, false);
    DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);
    DoRWStuffEndOfFrame();
    m_bActivateMenuNextFrame = false;
    return true;
}

// the time of CheckControllerDisconnected's last timed check (0x665F88)
static uint32 ControllerCheckTime = 2000;
// the pads' disconnection, as CheckControllerDisconnected last found it (0x66B958, 0x66B95C)
static bool8 bPad1Disconnected;
static bool8 bPad2Disconnected;

// The PS2's (0x241130): the no controller messages; timed, the pads are checked every two seconds. Not on the screens
// that use the memory card (one test, so that they share the final return false, 0x241260)
bool8 CMenuManager::CheckControllerDisconnected(bool8 bTimed)
{
    bool8 bCheck = false;
    if (bTimed)
    {
        if (CTimer::m_snTimeInMillisecondsPauseMode - ControllerCheckTime > 2000)
        {
            ControllerCheckTime = CTimer::m_snTimeInMillisecondsPauseMode;
            bCheck = true;
        }
    }
    else
        bCheck = true;

    if (bCheck)
    {
        if (CPad::bPadNotConnected[0] || CPad::bPadLost[0])
            bPad1Disconnected = true;
        else
            bPad1Disconnected = false;
    }
    if (bCheck)
    {
        if (CPad::bPadNotConnected[1] || CPad::bPadLost[1])
            bPad2Disconnected = true;
        else
            bPad2Disconnected = false;
    }

    if (CurrentScreen != SCR_SAVE_WARNING_SCR && CurrentScreen != SCR_DELETE_WARNING &&
        CurrentScreen != SCR_LOAD_WARNING && CurrentScreen != 29 && CurrentScreen != 40 && CurrentScreen != 42 &&
        CurrentScreen != 43 && CurrentScreen != 41)
    {
        if (bPad1Disconnected)
        {
            MessageScreen("NOCONTE", true, false);
            return bPad1Disconnected;
        }
        if (bPad2Disconnected)
        {
            MessageScreen("NOCNT2E", true, false);
            return bPad2Disconnected;
        }
    }
    return false;
}

// The PS2's (0x241270): the settings go with the saves
void CMenuManager::SaveSettings()
{
}

// The PS2's (0x241280, invented name): the display position option's offsets, passed on
void CMenuManager::SetScreenPosition(int32 x, int32 y)
{
    SetDisplayOffset(x, y);
}

// The PS2's (0x241290): the button help under the menus. With bFlag, only the memory card check's two lines; on the
// map and the gallery with their options open, theirs (bShowSelect: the gallery's select line)
void CMenuManager::DisplayHelperTextPS2(bool8 bShowSelect, bool8 bFlag)
{
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetScaleLang(0.35f, 0.9f);
    CFont::SetEdge(1);
    CFont::SetWrapx(640.0f);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_GREY));
    CFont::SetOrientation(FO_LEFT);

    if (bFlag)
    {
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetScale(0.35f, 0.9f);
        CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
        CFont::PrintString(40.0f, 393.0f, TheText.Get("FE_HLPI"));
        RenderFontBuffer();
        return;
    }

    if (InOptionsMenu && CurrentScreen == 38)
    {
        CFont::PrintString(40.0f, 408.0f, TheText.Get("FE_HLPX"));
        CFont::SetOrientation(FO_RIGHT);
        CFont::PrintString(600.0f, 408.0f, TheText.Get("FE_HLPY"));
    }
    else if (InOptionsMenu && (CurrentScreen == SCR_MAP || CurrentScreen == SCR_GALLERY))
    {
        float x, y, y2;

        if (CurrentScreen == SCR_MAP)
        {
            if (m_SysMenu >= 0)
            {
                y = 393.0f;
                x = 40.0f;
                CFont::PrintString(x, y, TheText.Get("FE_HLPH"));
            }
            else
            {
                y = 393.0f;
                x = 40.0f;
                CFont::PrintString(x, y, TheText.Get("FE_HLPA"));
            }
        }
        else if (m_bEnteredViaGallery || m_bFakeEnteredViaGallery)
        {
            if (CurrentGallerySelected < CurrentMaxGalleryImages - 1)
            {
                y = 393.0f;
                x = 40.0f;
                CFont::PrintString(x, y, TheText.Get("FE_HLPU"));
            }
            else
            {
                y = 393.0f;
                x = 40.0f;
                CFont::PrintString(x, y, TheText.Get("FE_HLPW"));
            }
        }
        else
        {
            y = 393.0f;
            x = 40.0f;
            CFont::PrintString(x, y, TheText.Get("FE_HLPM"));
        }

        if (CurrentScreen == SCR_GALLERY && (m_bEnteredViaGallery || m_bFakeEnteredViaGallery))
        {
            y2 = 408.0f;
            CFont::PrintString(x, y2, TheText.Get("FE_HLPV"));
        }
        else
        {
            y2 = 408.0f;
            CFont::PrintString(x, y2, TheText.Get("FE_HLPE"));
        }

        CFont::SetOrientation(FO_RIGHT);
        if (CurrentScreen == SCR_GALLERY)
        {
            if (!m_bEnteredViaGallery && !m_bFakeEnteredViaGallery)
            {
                if (bShowSelect)
                    CFont::PrintString(600.0f, y, TheText.Get("FE_HLPS"));
                if (CurrentMaxGalleryImages > 1)
                    CFont::PrintString(600.0f, y2, TheText.Get("FE_HLPF"));
            }
            else
                CFont::PrintString(600.0f, y, TheText.Get("FE_HLPF"));
        }
        if (CurrentScreen == SCR_MAP)
        {
            if (m_SysMenu >= 0)
            {
                x = 600.0f;
                CFont::PrintString(x, y, TheText.Get("FE_HLPI"));
            }
            else
            {
                x = 600.0f;
                CFont::PrintString(x, y, TheText.Get("FE_HLPO"));
            }
            CFont::PrintString(x, y2, TheText.Get("FE_HLPT"));
        }

        CFont::SetOrientation(FO_LEFT);
        if (CurrentScreen == SCR_MAP)
        {
            if (m_SysMenu < 0)
            {
                CFont::PrintString(275.0f, y, TheText.Get("FE_HLPB"));
                if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
                    CFont::PrintString(275.0f, y2, TheText.Get("FE_HLPC"));
            }
        }
        else if (CurrentScreen == SCR_GALLERY)
        {
            if (CurrentMaxGalleryImages > 1)
            {
                CFont::PrintString(275.0f, y, TheText.Get("FE_HLPP"));
                CFont::PrintString(275.0f, y2, TheText.Get("FE_HLPQ"));
            }
        }
        return;
    }
    else
    {
        switch (CurrentScreen)
        {
        case SCR_GALLERY:
            if (CurrentMaxGalleryImages > 0 && !recheckNumPhotos)
                CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
            break;
        case SCR_MAP:
            if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
                CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
        case SCR_BRIEF:
            if (!InOptionsMenu &&
                ((BriefDisplay < BRIEF_DISPLAY_MAX && CMessages::PreviousBriefs[BriefDisplay + 1].pMessage) ||
                 BriefDisplay > NUM_BRIEFS_SHOWN - 1))
                CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
            break;
        case SCR_STATS:
            if (!InOptionsMenu)
                CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
            break;
        case SCR_AUDIO:
            if (!InOptionsMenu ||
                (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction != MENUOPT_PS2_SLIDER_MUSICVOLUME &&
                 aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction != MENUOPT_PS2_SLIDER_SFXVOLUME))
                CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
            break;
        case SCR_DISPLAY:
            if (!InOptionsMenu ||
                aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction != MENUOPT_PS2_SLIDER_BRIGHTNESS)
                CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
            break;
        default:
            CFont::PrintString(40.0f, 378.0f, TheText.Get("FE_HLPH"));
            break;
        }

        if (GetNumberOfMenuOptions() > 1 && !AudioEngine.IsRadioRetuneInProgress())
            CFont::PrintString(40.0f, 393.0f, TheText.Get("FE_HLPE"));

        CFont::SetOrientation(FO_RIGHT);
        if (InOptionsMenu && (CurrentScreen == 24 || CurrentScreen == SCR_AUDIO || CurrentScreen == SCR_DISPLAY))
        {
            if (CurrentScreen == SCR_DISPLAY && m_bAdjustingScreenPosition &&
                aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == 37)
            {
                CFont::PrintString(600.0f, 378.0f, TheText.Get("FE_HLPR"));
                return;
            }
            if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction != 37)
                CFont::PrintString(600.0f, 393.0f, TheText.Get("FE_HLPD"));
        }
        if (CurrentScreen == SCR_STATS && InOptionsMenu)
            CFont::PrintString(600.0f, 393.0f, TheText.Get("FE_HLPF"));

        switch (CurrentScreen)
        {
        case 16:
        case 20:
        case 21:
        case 22:
        case 23:
        case 27:
        case 28:
        case 30:
        case 31:
        case 33:
        case 35:
        case 34:
        case 36:
            break;
        default:
            if (InOptionsMenu)
            {
                if (GetNumberOfMenuOptions() > 1)
                    CFont::PrintString(600.0f, 378.0f, TheText.Get("FE_HLPI"));
            }
            else
                CFont::PrintString(600.0f, 378.0f, TheText.Get("FE_HLPG"));
            break;
        }
    }
}

// The PS2's (0x241E90, invented name): the gallery's photos on the card (its slots that aren't EMPTY)
int32 CMenuManager::CountGalleryPhotos()
{
    int32 count = 0;
    char tag[5];

    if (TheMemoryCard.PopulateSlotInfo(0) == 0)
        return 0;

    uint32 numSlots = TheMemoryCard.GetNumberOfGalleryPictures(0);
    McChangeDirectory(0, SAVE_CARD_DIRECTORY);
    TheMemoryCard.PopulateFileTable(0, "*.DAT");
    int32 file = McOpenFile(0, "GALLERY.DAT", SCE_RDONLY);
    if (file >= 0)
    {
        for (uint32 i = 0; i < numSlots; i++)
        {
            McSeek(file, i * MC_GALLERY_PICTURE_SIZE + MC_GALLERY_PICTURE_SIZE - 5, 0);
            McRead(file, tag, 5);
            if (strncmp(tag, "EMPTY", 5) != 0)
                count++;
        }
    }
    McCloseFile(file);
    return count;
}

// The PS2's (0x241FC0, invented name): the gallery's first EMPTY slot, or one past its slots (0 without a card)
uint32 CMenuManager::FindFreeGalleryPhotoSlot()
{
    char tag[5];

    if (TheMemoryCard.PopulateSlotInfo(0) == 0)
        return 0;

    uint32 numSlots = TheMemoryCard.GetNumberOfGalleryPictures(0);
    McChangeDirectory(0, SAVE_CARD_DIRECTORY);
    TheMemoryCard.PopulateFileTable(0, "*.DAT");
    int32 file = McOpenFile(0, "GALLERY.DAT", SCE_RDONLY);
    if (file >= 0)
    {
        for (uint32 i = 0; i < numSlots; i++)
        {
            McSeek(file, i * MC_GALLERY_PICTURE_SIZE + MC_GALLERY_PICTURE_SIZE - 5, 0);
            McRead(file, tag, 5);
            if (strncmp(tag, "EMPTY", 5) == 0)
            {
                McCloseFile(file);
                return i;
            }
        }
        McCloseFile(file);
    }
    return numSlots + 1;
}
