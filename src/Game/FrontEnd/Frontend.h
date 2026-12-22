// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Renderer/color.h"
#include "../Core/Timer.h"

// ahead of controllerconfig.h, which brings in windows.h's IsEqualGUID, CControllerConfig's constructor and its `??_H`
// (definition order fitted to the original's layout, untagged: maintainer's ruling 2026-11-28 12:43Z, PC #3750). The
// original's copy (574340) comes out among Frontend.obj's held functions, after SmallMessageScreen, so in Frontend.cpp
// its body sat below the precompiled CTimer::GetCurrentTimeInPauseMode (`.pch` 0xc02,
// docs/symptoms/2026-11-25-1428-*). After controllerconfig.h it was at 0x1214, in place. Frontend_PC.cpp, whose
// GETTIMEINMILLISECONDS callers the original has in place, reads Pad.h, a header it uses, first for that (PC #3751
// fea); Radar.cpp is built under the empty .pch (EMPTY_PCH_UNITS, rdx), where nothing holds them
inline UInt32 GETTIMEINMILLISECONDS()
{
    return CTimer::GetCurrentTimeInPauseMode();
}

#include "../Core/controllerconfig.h"
#include "../Renderer/sprite2d.h"
#include <rwcore.h>

class CRect;

// m_PrefsLanguage: PC's languages, Android's first five
enum LANGUAGE
{
    LANGUAGE_ENGLISH,
    LANGUAGE_FRENCH,
    LANGUAGE_GERMAN,
    LANGUAGE_ITALIAN,
    LANGUAGE_SPANISH,
};

// m_PrefsPlayMode: the user tracks' play modes (Android's)
enum
{
    AE_PLAY_MODE_RADIO,
    AE_PLAY_MODE_RANDOM,
    AE_PLAY_MODE_SEQUENTIAL,
    AE_NUM_PLAY_MODES,
};

// CurrentHelperMessage: the helper texts (Android's)
enum
{
    HELPER_NONE,
    HELPER_APPLY,
    HELPER_DEFAULTS,
    HELPER_ORIGINAL,
    HELPER_SCAN_FAILED,
    HELPER_SCAN_SUCCESS,
    HELPER_SAVED_STATS,
};

// RedefiningControls: which controls the redefine screen edits (Android's)
enum
{
    REDEFINE_FOOT,
    REDEFINE_CAR,
};

// MouseInBounds: what the mouse is over (Android's)
enum
{
    STANDARD_MENU_ITEM = 2,
    BACK_MENU_ITEM,
    GAME_SELECTION,
    GAME_CLICK_SELECTION,
    BRIGHTNESS_UP_MENU_ITEM,
    BRIGHTNESS_DN_MENU_ITEM,
    LOD_UP_MENU_ITEM,
    LOD_DN_MENU_ITEM,
    MUSVOL_UP_MENU_ITEM,
    MUSVOL_DN_MENU_ITEM,
    SFXVOL_UP_MENU_ITEM,
    SFXVOL_DN_MENU_ITEM,
    MS_SPD_UP_MENU_ITEM,
    MS_SPD_DN_MENU_ITEM,
    NO_SELECTION,
};

// libGTASA's DWARF, Frontend.h:80, as Android's Frontend.h has it (Frontend.cpp's AE_OUTPUT_MODE_STEREO)
enum eAudioOutputModes
{
    AE_OUTPUT_MODE_MONO,
    AE_OUTPUT_MODE_STEREO,
    AE_OUTPUT_MODE_PRO_LOGIC_II,
    AE_NUM_OUTPUT_MODES,
};

// DisplayWarningScreenForUnboundControls (Android's)
enum
{
    REDEFINE_ERROR_UNBOUND_OK,
    REDEFINE_ERROR_UNBOUND_FOOT,
    REDEFINE_ERROR_UNBOUND_VEHICLE,
    REDEFINE_ERROR_UNBOUND_GENERAL,
};

// DrawWindow's swirls (Android's anonymous enum, libGTASA's DWARF Frontend.h:154)
enum
{
    SWIRLS_NONE,
    SWIRLS_LEFT,
    SWIRLS_RIGHT,
    SWIRLS_BOTH,
};

// FrontEndSprites's indices (Android's): PC loads them from four TXDs, frontend1 (to SPRITEI_MENU_BACKGROUND2),
// frontend2 (to SPRITEI_MENU_BACKGROUND8_A), frontend3 (to SPRITEI_MOUSE_POINTER) and frontend_pc
enum
{
    SPRITEI_MENU_ARROW,
    SPRITEI_FE_RADIO_1,
    SPRITEI_FE_RADIO_2,
    SPRITEI_FE_RADIO_3,
    SPRITEI_FE_RADIO_4,
    SPRITEI_FE_RADIO_5,
    SPRITEI_FE_RADIO_6,
    SPRITEI_FE_RADIO_7,
    SPRITEI_FE_RADIO_8,
    SPRITEI_FE_RADIO_9,
    SPRITEI_FE_RADIO_10,
    SPRITEI_FE_RADIO_11,
    SPRITEI_FE_RADIO_MP3,
    SPRITEI_MENU_BACKGROUND2,
    SPRITEI_MENU_BACKGROUND3,
    SPRITEI_MENU_BACKGROUND4,
    SPRITEI_MENU_BACKGROUND5,
    SPRITEI_MENU_BACKGROUND6,
    SPRITEI_MENU_BACKGROUND7,
    SPRITEI_MENU_BACKGROUND8,
    SPRITEI_MAP,
    SPRITEI_MENU_BACKGROUND8_A,
    SPRITEI_MENU_BACKGROUND8_B,
    SPRITEI_MOUSE_POINTER,
    SPRITEI_MOUSE_POINTER_CROSSHAIR,
    SPRITEI_MAX_NUM,
};

// Real names unknown for all the defines below: Android has the literals (its menus are the mobile ones), and libGTASA's
// DWARF has no constants for them. Places and sizes are on the 640 x 448 screen that StretchX and StretchY scale from.

// the menus' layout: the screen's title, the subtitle (a MENU_SUBTITLE entry's text), where an entry with no position
// of its own goes (the first at MENU_OPTION_START_X, MENU_OPTION_START_Y, the next MENU_OPTION_SPACING below, or
// MENU_MPACK_OPTION_SPACING for mission packs), a save slot's x, the gap between an entry and its arrow, and the right
// margin of an entry's value
#define MENU_TITLE_X 40.0f  // real name unknown
#define MENU_TITLE_Y 28.0f  // real name unknown
#define MENU_TITLE_SCALE_X 1.3f  // real name unknown
#define MENU_TITLE_SCALE_Y 2.1f  // real name unknown
#define MENU_SUBTITLE_X 60.0f  // real name unknown
#define MENU_SUBTITLE_Y 97.0f  // real name unknown
#define MENU_OPTION_START_X 320  // real name unknown: the screen's centre
#define MENU_OPTION_START_Y 130  // real name unknown
#define MENU_OPTION_SPACING 30  // real name unknown
#define MENU_MPACK_OPTION_SPACING 20  // real name unknown
#define MENU_SLOT_X 80  // real name unknown
#define MENU_ARROW_GAP 40.0f  // real name unknown
#define MENU_VALUE_RIGHT_MARGIN 40.0f  // real name unknown

// the mission packs' first entry on the new game screen: MissionPack[entry - MENU_FIRST_MISSION_PACK_ENTRY]
#define MENU_FIRST_MISSION_PACK_ENTRY 2  // real name unknown

// the sliders (DisplaySlider, from DrawStandardMenus): their place and size, the width of each of their segments, and
// the height over which the mouse picks one; the music volume's slider is higher up its screen than the others
#define SLIDER_X 500.0f  // real name unknown
#define SLIDER_Y 125  // real name unknown
#define SLIDER_MUSIC_Y 95  // real name unknown
#define SLIDER_LENGTH 100.0f  // real name unknown
#define SLIDER_START_HEIGHT 4.0f  // real name unknown
#define SLIDER_END_HEIGHT 20.0f  // real name unknown
#define SLIDER_SEGMENT_WIDTH 3.0f  // real name unknown
#define SLIDER_HOVER_HEIGHT 25  // real name unknown

// the warning screens' times, in ms: the one for unbound controls stays UNBOUND_WARNING_TIME, or until escape after
// UNBOUND_WARNING_MIN_TIME; the user track scan's shows for at least USER_TRACK_SCAN_MIN_TIME
#define UNBOUND_WARNING_TIME 7000  // real name unknown
#define UNBOUND_WARNING_MIN_TIME 1000  // real name unknown
#define USER_TRACK_SCAN_MIN_TIME 3000  // real name unknown

// the front end's "none" (as menusystem.h's MENU_NONE, which m_SysMenu holds with no CMenuSystem menu open): no language
// yet (m_previousLanguage, so that HasLanguageChanged reports a change), and no screen or option seen yet (the statics
// that remember the last one)
#define FRONTEND_NONE (-99)  // real name unknown

// SwitchToNewScreen's screen for going back: PC's goes to the current screen's parent (aScreens's m_nParentScreen),
// the PS2's does nothing with it (its screens have no parent)
#define SCREEN_GO_BACK (-2)  // real name unknown

// m_ControlMethod's values; the menu shows the default (anything else) as the mouse
#define CONTROL_METHOD_MOUSE_KEYBOARD 0  // real name unknown
#define CONTROL_METHOD_JOYPAD 1  // real name unknown

// m_PrefsRadarMode's values, the radar's mode (MENUOPT_RADAR_MODE cycles through them): the map and blips, the blips only, off
#define RADAR_MODE_MAP_AND_BLIPS 0  // real name unknown
#define RADAR_MODE_BLIPS_ONLY 1  // real name unknown
#define RADAR_MODE_OFF 2  // real name unknown

// the settings' ranges. The brightness (m_PrefsBrightness) runs from 0 to BRIGHTNESS_MAX in steps of BRIGHTNESS_STEP, and the
// gamma is it / BRIGHTNESS_GAMMA_SCALE; the volumes from 0 to VOLUME_MAX in steps of VOLUME_STEP; the draw distance
// (m_PrefsLOD) from LOD_MIN to LOD_MAX in LOD_NUM_STEPS steps; the mouse's speed in MOUSE_ACCEL_NUM_STEPS steps of
// MAX_HORIZ_MOUSE_ACCEL
#define BRIGHTNESS_MAX 384.0f  // real name unknown
#define BRIGHTNESS_STEP 24.19f  // real name unknown
#define BRIGHTNESS_GAMMA_SCALE 512.0f  // real name unknown
#define VOLUME_MAX 64  // real name unknown
#define VOLUME_STEP 4  // real name unknown
#define LOD_MIN 0.925f  // real name unknown
#define LOD_MAX 1.8f  // real name unknown
#define LOD_NUM_STEPS 16.0f  // real name unknown
#define LOD_RANGE 0.875f  // real name unknown: LOD_MAX - LOD_MIN, which the slider divides by
#define MOUSE_ACCEL_NUM_STEPS 15.0f  // real name unknown

// the settings' defaults (SetDefaultPreferences): the brightness and its gamma (BRIGHTNESS_DEFAULT /
// BRIGHTNESS_GAMMA_SCALE), the draw distance and the mouse's speed
#define BRIGHTNESS_DEFAULT 256  // real name unknown
#define GAMMA_DEFAULT 0.5f  // real name unknown
#define LOD_DEFAULT 1.2f  // real name unknown
#define MOUSE_ACCEL_DEFAULT 0.0025f  // real name unknown

// the stats screen (PrintStats): its categories (CStats::ConstructStatLine's; with STATS_COUNT_LINES for its line it
// returns the category's number of lines), and the scroll: StretchY(STATS_SCROLL_STEP) / the speed (m_StatsScrollSpeed: the
// normal speed, the fast one, or 0 stopped) every STATS_SCROLL_TIME ms, from STATS_SCROLL_START
#define NUM_STATS_CATEGORIES 8  // real name unknown
#define STATS_COUNT_LINES 99999  // real name unknown
#define STATS_SCROLL_SPEED_NORMAL 150.0f  // real name unknown
#define STATS_SCROLL_SPEED_FAST 20.0f  // real name unknown
#define STATS_SCROLL_STEP 100.0f  // real name unknown
#define STATS_SCROLL_TIME 40  // real name unknown
#define STATS_SCROLL_START (-120.0f)  // real name unknown
// the stats' lines, centred on STATS_X STATS_LINE_SPACING apart, wrap round between STATS_TOP and the screen's bottom
// with STATS_GAP_LINES lines' gap; they are drawn above STATS_BOTTOM, fading in from STATS_FADE_IN_START to
// STATS_FADE_IN_END and out from STATS_FADE_OUT_START to STATS_FADE_OUT_END, STATS_FADE_RATE alpha a unit
#define STATS_X 450.0f  // real name unknown
#define STATS_LINE_SPACING 54.0f  // real name unknown
#define STATS_TOP 50.0f  // real name unknown
#define STATS_BOTTOM 360.0f  // real name unknown
#define STATS_GAP_LINES 7  // real name unknown
#define STATS_FADE_IN_START 80.0f  // real name unknown
#define STATS_FADE_IN_END 110.0f  // real name unknown
#define STATS_FADE_OUT_START 300.0f  // real name unknown
#define STATS_FADE_OUT_END 330.0f  // real name unknown
#define STATS_FADE_RATE 8.0f  // real name unknown

// the brief screen: BriefDisplay is the newest of the NUM_BRIEFS_SHOWN briefs shown, from NUM_BRIEFS_SHOWN - 1 to
// BRIEF_DISPLAY_MAX (CMessages::PreviousBriefs's last)
#define NUM_BRIEFS_SHOWN 4  // real name unknown
#define BRIEF_DISPLAY_MAX 19  // real name unknown
// the brief screen's arrows blink on and off every this many ms
#define BRIEF_ARROW_FLASH_TIME 700  // real name unknown

// the map's legend groups (m_PrefsMapLegend), which the legend's menu on the map switches on and off
#define NUM_MAP_LEGEND_GROUPS 5  // real name unknown
// the groups, by what Radar.cpp reads them for: the places' sprite blips (shops, services), the people's and gangs'
// sprite blips, the arrow blips, the other sprite blips, and the gang areas. Real names unknown: Android has the
// literals
#define MAP_LEGEND_GROUP_PLACES 0  // real name unknown
#define MAP_LEGEND_GROUP_PEOPLE 1  // real name unknown
#define MAP_LEGEND_GROUP_ARROWS 2  // real name unknown
#define MAP_LEGEND_GROUP_OTHERS 3  // real name unknown
#define MAP_LEGEND_GROUP_GANG_AREAS 4  // real name unknown

// the frontend map (NEW_MAP_SCALE is half its size, MAP_OFFSET_X and MAP_OFFSET_Y its centre). Its default centre is
// the screen's; zooming takes the scale from MAP_MIN_SCALE to MAP_MAX_SCALE in steps of MAP_ZOOM_STEP (MAP_ZOOM_STEP
// + MAP_ZOOM_STEP_WHEEL with the mouse wheel). Outside the options menu the map is drawn MAP_LIMIT_HALF_SIZE
// (Radar.h) about MAP_SMALL_CENTRE_Y, shrinking to MAP_SMALL_MIN_SCALE to show the player
#define MAP_CENTRE_X 320.0f  // real name unknown
#define MAP_CENTRE_Y 224.0f  // real name unknown
#define MAP_MIN_SCALE 300.0f  // real name unknown
#define MAP_MAX_SCALE 1100.0f  // real name unknown
#define MAP_ZOOM_STEP 7.0f  // real name unknown
#define MAP_ZOOM_STEP_WHEEL 21.0f  // real name unknown
#define MAP_SMALL_CENTRE_Y 206.0f  // real name unknown
#define MAP_SMALL_MIN_SCALE 70.0f  // real name unknown

// the map's window, inside the grey border: the map is clipped to it, the cursor kept MAP_CURSOR_MARGIN inside it,
// and the border is MAP_BORDER_SIZE wide
#define MAP_WINDOW_LEFT 60.0f  // real name unknown
#define MAP_WINDOW_TOP 60.0f  // real name unknown
#define MAP_WINDOW_RIGHT 580.0f  // real name unknown
#define MAP_WINDOW_BOTTOM 388.0f  // real name unknown
#define MAP_BORDER_SIZE 4.0f  // real name unknown
#define MAP_CURSOR_MARGIN 4  // real name unknown
// ProcessStreaming streams the map's sections (RADAR_NUM_TILES each way) in the window or within this many of it
#define MAP_STREAM_MARGIN 3.0f  // real name unknown

// moving the map's cursor: a key or a stick moves it MAP_AXIS_MAX (a full axis) / MAP_AXIS_MAX * MAP_SCROLL_STEP *
// the scroll speed (MAP_SCROLL_SPEED_KEYS, or MAP_SCROLL_SPEED_MOUSE with the mouse), at most every MAP_PRESS_TIME ms;
// the d-pad's axis is MAP_DPAD_SCALE of its value. Dragging the map with the mouse moves the cursor
// MAP_MOUSE_DRAG_STEP world units a step
#define MAP_AXIS_MAX 128.0f  // real name unknown
#define MAP_SCROLL_STEP 7  // real name unknown
#define MAP_SCROLL_SPEED_KEYS 2  // real name unknown
#define MAP_SCROLL_SPEED_MOUSE 50  // real name unknown
#define MAP_PRESS_TIME 20  // real name unknown
#define MAP_PRESS_DUE(last) (GETTIMEINMILLISECONDS() - (last) > MAP_PRESS_TIME)
#define MAP_DPAD_SCALE 0.6f  // real name unknown
#define MAP_MOUSE_DRAG_STEP 14.0f  // real name unknown

// the full map waits this long after the menu opens, with a message
#define MAP_SHOW_DELAY 400  // real name unknown

// the PC's settings file (gta_sa.set, SaveSettings and LoadSettings): three check bytes spread through it, which
// LoadSettings tests before taking the settings
#define SETTINGS_CHECK1 0x54  // real name unknown
#define SETTINGS_CHECK2 0x1d  // real name unknown
#define SETTINGS_CHECK3 0x5f  // real name unknown

// the anti-aliasing setting's highest level (m_PrefsAntiAliasingDisp, 1 for none), if the card has that many
#define ANTIALIASING_MAX_LEVEL 4  // real name unknown

// the mission packs, MissionPack's size: six on the PS2 (the list ProcessUserInput reads from the memory card's
// MPACK.DAT, 0x23A5A8; PC's are MPACK//MPACK<n>//MPACK.DAT, n below 25)
#define NUM_MISSION_PACKS 6  // real name unknown

// the redefine screen (DrawControllerBound and DrawControllerSetupScreen): its list's top and line heights (on foot
// with the mouse and keyboard or the joypad, in a car), the actions it lists (on foot, fewer with the mouse and
// keyboard, and in a car: ControllerActionsAvailableOnFoot's and InCar's sizes), its bindings' columns, the blink of
// the action being bound, and the list's entries for an action with no binding and for a combination
#define REDEFINE_LIST_Y 69  // real name unknown
#define REDEFINE_LINE_SIZE_FOOT 15  // real name unknown
#define REDEFINE_LINE_SIZE_FOOT_JOYPAD 11  // real name unknown
#define REDEFINE_LINE_SIZE_CAR 13  // real name unknown
#define NUM_REDEFINE_FOOT_ACTIONS 28  // real name unknown
#define NUM_REDEFINE_FOOT_ACTIONS_MOUSE 22  // real name unknown
#define NUM_REDEFINE_CAR_ACTIONS 25  // real name unknown
#define REDEFINE_COLUMN_WIDTH 75.0f  // real name unknown
#define REDEFINE_FLASH_TIME 150  // real name unknown
#define REDEFINE_NO_ACTION (-1)  // real name unknown
#define REDEFINE_COMBO (-2)  // real name unknown
// where the bindings' first column starts: DrawControllerBound's list, and DrawContollerScreenExtraText's line for the
// action being bound
#define REDEFINE_BINDINGS_X 270.0f  // real name unknown
#define REDEFINE_EXTRA_BINDINGS_X 240.0f  // real name unknown

// the redefine screen's up and down keys and the menus' left and right keys repeat at most every this many ms
#define MENU_KEY_REPEAT_TIME 200  // real name unknown
// key_pressed's size, and the slots RedefineScreenUserInput keeps for its up and down keys (the others are only
// cleared)
#define NUM_MENU_KEYS 5  // real name unknown
#define MENU_KEY_UP 2  // real name unknown
#define MENU_KEY_DOWN 3  // real name unknown

// the height below an entry's y over which the mouse picks it
#define MENU_OPTION_HOVER_HEIGHT 26  // real name unknown

// the helper text at the screen's bottom right (DisplayHelperText): its place, and its fade: it starts at
// HELPER_FADE_START (alpha, held at 255 until it drops below) and loses HELPER_FADE_STEP every HELPER_FADE_TIME ms
#define HELPER_TEXT_X 610.0f  // real name unknown
#define HELPER_TEXT_BOTTOM 10.0f  // real name unknown
#define HELPER_FADE_START 300  // real name unknown
#define HELPER_FADE_STEP 2  // real name unknown
#define HELPER_FADE_TIME 10  // real name unknown

// the frontend TXDs' sizes, for which LoadAllTextures and SwapTexturesRound make room in the streaming memory
#define FRONTEND1_TXD_SIZE 0x21000  // real name unknown
#define FRONTEND_PC_TXD_SIZE 0x3000  // real name unknown
#define FRONTEND2_TXD_SIZE 0x4c000  // real name unknown
#define FRONTEND3_TXD_SIZE 0x6800  // real name unknown

// Android's members in Android's order, at the offsets PC's code uses (Frontend_PC.cpp). PC has members Android
// doesn't (m_fieldNN) and lacks some of Android's mobile ones. A gap that is only the next member's alignment
// (0x01-0x03, 0xb9-0xbb) has no _pad member; the _padNN ones are bytes nothing declares yet.
// The PS2's layout up to m_SystemLanguage, from its constructor (233470: FrontEndMenuManager is at 6ffa40) and the
// members' readers (CPad::StartShake's m_PrefsUseVibration at 6ffa64, CFont::SetScaleLang's m_PrefsLanguage at
// 6ffacc, the map's NEW_MAP_SCALE/MAP_OFFSET_X/Y at 6ffab0-6ffab8). The members after it keep PC's order, unverified
class CMenuManager
{
public:
    // 0x00 on the PS2: JPEG.PM's BufferFillInputBuffer (0x8A1A80) reads it at FrontEndMenuManager+0 (0x6FFA40);
    // the constructor leaves it
    char *gallery_image_buffer;
    // names ours, from their use (were m_field0, m_field4)
    bool8 m_StatsScrollDirection;  // 0x04: the stats' scroll direction (ProcessMenuOptions)
    float m_StatsScrollSpeed;  // 0x08: the stats' scroll speed: 150, 20 faster, 0 stopped
    uint8 BriefDisplay;  // 0x0c: Android's name: PrintBrief and AdditionalOptionInput use it as Android's does
    // libGTASA's DWARF members between BriefDisplay and m_PrefsUseVibration, as Android's (Frontend.h; was _pad09).
    // The PS2 has as many bytes here, unverified
    int32 CurrentGallerySelected;  // 0x10
    int32 CurrentMaxGalleryImages;  // 0x14
    int32 CurrentMaxRealPhotos;  // 0x18
    int32 CurrentSelectedRealPhoto;  // 0x1c
    UInt32 ReloadImageTime;  // 0x20
    bool8 m_PrefsUseVibration;  // 0x24
    // libGTASA's DWARF name (0x19 there), the member after m_PrefsUseVibration as here: MENUOPT_HUD_MODE
    // toggles it and CHud::Draw tests it with CTheScripts::bDisplayHud, as Android's do (was m_field21)
    bool8 m_PrefsDisplayHud;  // 0x25: saved with the settings
    // name ours, as the save's copy (was m_field24)
    int32 m_PrefsRadarMode;  // 0x28: saved with the settings; MENUOPT_RADAR_MODE cycles it through 0-2
    uint8 _pad2c[0x30 - 0x2c];  // 0x2c: not declared yet
    // libGTASA's DWARF name, its member between m_PrefsDisplayHud and m_DisplayControllerOnFoot as here (was m_field2c)
    int32 waypoint_blip;  // 0x30: a blip, which DoSettingsBeforeStartingAGame clears
    Int8 m_SysMenu;  // 0x34: a CMenuSystem menu, MENU_NONE for none (SwitchMenuOnAndOff); name ours (was m_field30)
    // libGTASA's DWARF name; MENUOPT_ONOFF_CONTDISPLAY toggles it and the constructor clears it, as Android's (was
    // m_field31)
    bool8 m_DisplayControllerOnFoot;  // 0x35
    // names ours (were m_field32, m_field33): SwitchMenuOnAndOff switches the menu off for the first, on for the second
    bool8 m_bDontDrawFrontEnd;  // 0x36: MENUOPT_RESUME sets it
    bool8 m_bActivateMenuNextFrame;  // 0x37: PC's CGame::InitAfterLostFocus sets it (the PS2 has none)
    bool8 bPauseWhenInWidescreen;  // 0x38: lets the pause menu open while the camera is in widescreen (SwitchMenuOnAndOff)
    // libGTASA's DWARF names, the two members after bPauseWhenInWidescreen as here (were m_field35, m_fieldps2_3a):
    // CPostEffects sets the first as a photo is taken, and the gallery's code tests the two together.
    // With m_bActivateMenuNextFrame, SwitchMenuOnAndOff opens the menu without its start sound
    bool8 m_bEnteredViaGallery;  // 0x39
    // with m_bEnteredViaGallery, JumpToGenericMessageScreen's gallery message goes on to screen 44 (0x239eb8)
    bool8 m_bFakeEnteredViaGallery;  // 0x3a
    RwInt32 m_KeyPressedCode;  // 0x3c
    int32 m_PrefsBrightness;  // 0x40: LoadSettings sets the gamma to it / 512; name ours, as the save's copy (was m_field3c)
    float m_PrefsLOD;  // 0x44
    bool8 m_PrefsShowSubtitles;  // 0x48: the PS2's constructor sets it
    // name ours, as the save's copy m_MapLegend (was m_field45)
    bool8 m_PrefsMapLegend[NUM_MAP_LEGEND_GROUPS];  // 0x49: the legend's groups, which SetDefaultPreferences sets in a loop:
                         // CRadar::DisplayThisBlip reads 0, 1 and 3, CRadar::DrawCoordBlip 2 (normal blips on the
                         // frontend map) and CRadar::DrawRadarGangOverlay 4
    // libGTASA's DWARF name (0x2d there, between m_PrefsShowSubtitles and m_PrefsUseWideScreen as here, after PC's
    // legend groups): MENUOPT_ONOFF_LEGEND toggles it, SetDefaultPreferences clears it after m_PrefsUseWideScreen, as
    // Android's do (was m_field4a)
    bool8 m_PrefsShowLegend;  // 0x4e: saved with the settings
    bool8 m_PrefsUseWideScreen;  // 0x4f
    bool8 m_PrefsFrameLimiter;  // 0x50: by its place; the PS2's constructor clears it
    // PS2 only, names ours: the constructor sets 0x51 and 0x52, which DrawStandardMenus shows for its on/off options 9
    // and 10 (no menu has them), and clears 0x54, which nothing reads (were m_fieldps2_51-54)
    uint8 m_PrefsOnOffOption9;  // 0x51
    uint8 m_PrefsOnOffOption10;  // 0x52
    uint8 _padps2_53;  // 0x53
    uint8 m_bUnusedClearedFlag;  // 0x54
    bool8 m_PrefsAutoRetune;  // 0x55
    uint8 _padps2_56;  // 0x56: PS2 only, unknown
    Int8 m_PrefsAudioOutputMode;  // 0x57
    int8 m_PrefsSfxVolume;  // 0x58
    int8 m_PrefsMusicVolume;  // 0x59
    bool8 m_PrefsUseBass;  // 0x5a
    Int8 m_PrefsRadioStation;  // 0x5b
    // PS2 only, names ours: the constructor sets them to 1 and -1, and nothing reads them (were m_fieldps2_5c, 5d)
    uint8 m_bUnusedSetFlag;  // 0x5c
    int8 m_UnusedIndex;  // 0x5d
    // libGTASA's DWARF name, its member after m_PrefsRadioStation (was m_fieldps2_5e): set when the card's slot info finds
    // no card (0x23FEDC), and the gallery counts the card's photos again while it's set
    uint8 recheckNumPhotos;  // 0x5e
    Int32 CurrentOption;  // 0x60
    bool8 ExitToOS;  // 0x64
    bool8 DisplayingMap;  // 0x65: Android's name
    // names ours (were m_field5a-5c)
    bool8 m_bWaitingForMapStreaming;  // 0x66: set as the map opens, cleared once the map's models are in
    bool8 m_bAllStreamingStuffLoaded;  // 0x67: what Process passes ProcessStreaming
    bool8 m_bMenuActive;  // 0x68: PC's CGame::InitAfterLostFocus reads it
    bool8 m_WantsToRestartGame;  // 0x69
    int8 m_GameStateAfterRestart;  // 0x6a: WinMain's game state after a restart, 1 for the menu (name ours, was m_field5e)
    bool8 m_bIsSaveDone;  // 0x6b: the save script command sets it (name ours, was m_field5f)
    bool8 WantsToLoad;  // 0x6c
    float NEW_MAP_SCALE;  // 0x70: Android's name, as the next two
    float MAP_OFFSET_X;  // 0x74
    float MAP_OFFSET_Y;  // 0x78
    // names ours (were m_field70, m_field74): the map's cursor in the world, which the waypoint goes to
    float m_MapCursorX;  // 0x7c: set to the player's position with MAP_OFFSET_X by CRadar::SetMapCentreToPlayerCoords
    float m_MapCursorY;  // 0x80
    // libGTASA's DWARF name, the member ahead of the languages as here. InOptionsMenu: Initialise sets it between
    // CurrentScreen and oldMousePosX, and DrawStandardMenus tests it with SCR_MAP, the current option and the warning
    // screens, as Android's does (was m_field78). No OS_Language on the PS2 (PC's osw.cpp sets it from Windows)
    bool8 InOptionsMenu;  // 0x84: CRadar::LimitToMap reads it
    int32 m_PrefsKeyboardLanguage;  // 0x88: by its place; the PS2's constructor sets it to 1
    int8 m_PrefsLanguage;  // 0x8c: CFont::SetScaleLang reads it at 6ffacc
    int8 m_previousLanguage;  // 0x8d
    LANGUAGE m_SystemLanguage;  // 0x90
    // 0x94-0xf7 on the PS2: not mapped yet (PC's members from LoadedLanguage to bFrontEnd_ReloadObrTxtGxt, which the PS2's
    // constructor doesn't set, are kept past the PS2's members, for the PC code that names them)
    uint8 _pad94[0xf8 - 0x94];
public:
    // 0xf8: PS2 only, name ours (was m_fieldps2_f8): CPad::Update sets it when a pad goes missing (0x247A70), and
    // SwitchMenuOnAndOff then opens the menu
    bool8 m_bActivateMenuForPadLoss;
    // 0xfc, 0x100: libGTASA's DWARF names (were m_fieldps2_fc, m_fieldps2_100): the screen's position, which
    // SetScreenPosition (0x241280) takes; 0x3C7000 calls it with them unless both are -9999. MC.PM's
    // CSimpleVariablesSaveStructure saves them (0x893E30)
    int32 ScreenXOffset;
    int32 ScreenYOffset;
    // 0x104 on the PS2: the language option sets it, InitialiseChangedLanguageSettings tests it (0x233C7C)
    bool8 bFrontEnd_ReloadObrTxtGxt;
    uint8 _pad105[0x108 - 0x105];
    // 0x108, 0x10c: PS2 only, names ours (were m_fieldps2_108, 10c): SwitchMenuOnAndOff clears them as the menu closes
    // (0x23B054), and nothing reads them
    int32 m_UnusedResetOnClose1;
    int32 m_UnusedResetOnClose2;
    // 0x110: the PS2's constructor clears it between WantsToLoad and the map's scale, as PC's does its 0xf4. Name ours,
    // after libGTASA's m_bStartUpFrontEndRequestedForPads (was m_fieldf4)
    bool8 m_bStartUpFrontEndRequested;  // Initialise only goes back to the first screen when it's clear
private:
    // 23 on the PS2: the constructor's __construct_array at 0x114, and TexturesLoaded at 0x170 (CurrentScreen is 0x171:
    // ProcessStreaming, 0x23E24C)
    CSprite2d FrontEndSprites[SPRITEI_MOUSE_POINTER];  // no mouse pointers on the PS2
    bool8 TexturesLoaded;  // 0x170
    Int8 CurrentScreen;  // 0x171
    Int8 PreviousScreen;  // 0x172 (this and the members after it: by their place, unverified)
public:
    int8 SelectedSlot;  // the save slot chosen: Android's gMobileMenu.SelectedSlot (was m_field15f)
    // 0x174: PS2 only, name ours (was m_fieldps2_174): Initialise and DrawBackground clear it, DrawStandardMenus sets it
    // once the memory card's slot info is read
    uint8 m_bSlotInfoPopulated;
private:
    // 0x175 on the PS2: ProcessUserInput sets it from the pack list and starts the game with it (0x23A584, 0x23A914)
    uint8 CurrentSelectedMissionPack;

public:
    // PS2 only, name ours (was m_fieldps2_176): the display screen's position option (FED_POS) toggles it, the pad then
    // moves the screen; UnloadTextures clears it (0x233A04), the options' input and the helper text test it
    bool8 m_bAdjustingScreenPosition;
    uint8 _padps2_177;
    // PS2 only, name ours (was m_fieldps2_178): DrawFrontEnd opens the screen it picks (1-8, 0x233e2c) when no options
    // menu is up
    Int8 m_StartScreenTab;

    // 0x179 on the PS2, 0x101 bytes each: ProcessUserInput reads them from MPACK.DAT (0x23A5B0)
    struct MissionPackStruct
    {
        uint8 id;
        char name[256];
    };

private:
    MissionPackStruct MissionPack[NUM_MISSION_PACKS];
    // 0x780 on the PS2: Process and ProcessOnOffMenuOptions (0x239FE8, 0x23B560)
    uint32 TimeToStopPadShaking;

public:
    // 0x784-0x78f on the PS2: not mapped yet (no code found reads them). FrontEndMenuManager is 0x790 bytes, up
    // to the next variable (0x7001D0); PC's members after TimeToStopPadShaking (the mouse, the redefined controls,
    // the user tracks' play mode, the resolutions) aren't the PS2's
    uint8 _pad784[0x790 - 0x784];

public:
    CMenuManager();
    ~CMenuManager();
    void Initialise();
    void LoadAllTextures();
    void SwapTexturesRound(bool8 loadMap);
    void ScrollRadioStations(Int8 direction);
    void SetFrontEndRenderStates();
    bool8 HasLanguageChanged();
    // declared only: libGTASA's DWARF (Frontend.h:319) and Android's Frontend.h:265
    void ChangeLanguage(int8 newLang);
    void ProcessStreaming(bool8 bLoadAllModels);
    // the PS2's takes two more flags (MessageScreen passes false, false: 0x23EB2C); the second renders the font buffer
    // first when m_bMenuActive is set (0x23EB10)
    void SmallMessageScreen(const char *pMsg, bool bFlag2 = false, bool bRenderFontBuffer = false);
    // libGTASA DWARF: Frontend.cpp:1711 (was PrintRadioIcons, the label's name)
    void PrintRadioStationList();
    void PrintStats();
    void PrintMap();
    void PrintBrief();
    Int32 DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length, float Value,
                        int seg_size);
    void JumpToGenericMessageScreen(int8 NewScreen, const char *HeadingText, const char *ErrorText);
    void SwitchMenuOnAndOff();
    void ProcessMenuOptions(int8 LeftRight, bool8 *GoBackOneMenu, bool8 EnterMenuOption);
    void ProcessFileActions();
    void DrawWindowedText(float x, float y, float width, char *Header, char *Body, uint8 align);
    void DrawStandardMenus(bool8 DrawingCurrentScreen);
    void DrawBackground();
    void CalculateMapLimits(float *pTop, float *pBottom, float *pLeft, float *pRight);
    void DrawWindow(const CRect &Rectangle, char *Header, uint8 FadedAmount, CRGBA colour, uint8 swirls,
                    bool8 background);
    void DrawFrontEnd();
    void Process();
    void UnloadTextures();
    void MessageScreen(const char *pMsg, bool bClearScreen, bool bLoadingScreen);
    bool8 CheckMissionPackValidMenu();
    // the PS2's (invented names): the no controller messages (NOCONTE, NOCNT2E; 0x241130) and the help text under the
    // memory card menus (FE_HLPH...; 0x241290)
    bool8 CheckControllerDisconnected(bool8 bTimed);
    // unsigned: PrintGallery passes a negation unextended (0x2375B8)
    void DisplayHelperTextPS2(bool8 bShowSelect, bool8 bFlag);
    // the PS2's: the on/off options (0x23B3A0; reVC's name for VC's), and (invented names) the memory card's slot
    // info, read again when it's older than the interval (0x23FDB0), the load's result message (0x2408B0) and the
    // gallery's photos on the card and its first free one (0x241E90, 0x241FC0)
    void ProcessOnOffMenuOptions();
    uint8 PollMemoryCardSlotInfo(uint32 interval);
    void DisplayLoadResultMessage(bool8 bLoaded);
    int32 CountGalleryPhotos();
    uint32 FindFreeGalleryPhotoSlot();
    // the PS2's (invented name): the screen the memory card's state calls for (0x23FE40)
    void ProcessMemoryCardStatus();
    // the PS2's (invented name): moves the gallery's selection past its EMPTY slots (0x2365B0)
    void SkipEmptyGallerySlots(int8 direction);
    // the PS2's (invented name): the gallery's screen, its photos read off the memory card (0x236760)
    void PrintGallery();
    // the PS2's (invented name): the gallery's picture from the memory card (0x238320)
    void PrintGalleryPicture();
    // the PS2's (reVC's name for VC's): the pad's buttons (0x2400B0)
    void PrintController();
    // the PS2's (invented name): main's check of the memory card at start-up (0x2409B0)
    void CheckMemoryCardAtStartUp();
    void ProcessMissionPackNewGame();
    void UserInput();
    void DoSettingsBeforeStartingAGame();
    void AdditionalOptionInput(bool8 *pGoUpMenu, bool8 *pGoDownMenu);
    void ProcessUserInput(bool8 GoDownMenu, bool8 GoUpMenu, bool8 EnterMenuOption, bool8 GoBackOneMenu, Int8 LeftRight);
    float StretchX(float x);
    float StretchY(float y);
    void SwitchToNewScreen(Int8 newCurrentScreen);
    void CheckSliderMovement(int8 LeftRight);
    void InitialiseChangedLanguageSettings();  // the PS2's has no ReInitControls (0x233C70)
    uint8 GetNumberOfMenuOptions();
    void SaveSettings();
    // the PS2's (0x241280, invented name): the display option's screen position (ScreenXOffset, ScreenYOffset), passed
    // on to SetDisplayOffset (0x512340)
    void SetScreenPosition(int32 x, int32 y);
    // libGTASA's DWARF declares this (Frontend.h:458); no libGTASA unit defines it: a payment (PC #3499)
    void DoGameResume();
    void LoadSettings();
    // libGTASA's DWARF declares this (Frontend.h:322); no libGTASA unit defines it
    void ReinitControls();
    void SetDefaultPreferences(int8 ScreenToDefault);
    // libGTASA's DWARF declares this (Frontend.h:461 private); no libGTASA unit defines it. Taken for the PS2's page
    // headers (FEH_STA...; 0x2420F0), which DrawStandardMenus calls with DrawingCurrentScreen
private:
    void RenderHeadingOptionsMenu(bool8);
public:
    bool8 CheckFrontEndUpInput();
    bool8 CheckFrontEndDownInput();
    bool8 CheckFrontEndLeftInput();
    bool8 CheckFrontEndRightInput();
    bool8 CheckRedefineControlInput();
    bool8 ProcessPCMenuOptions(int8 LeftRight, bool8 EnterMenuOption);
    void DrawControllerSetupScreen();
    void DrawContollerScreenExtraText(int StartingYPos);
    void DrawControllerBound(uint16 StartingYPos, bool bOppositeScreen);
    void CheckCodesForControls(int WhereInputHasCameFrom);
    void RedefineScreenUserInput(bool8 *EnterMenuOption, bool8 *GoBackOneMenu);
    void SaveLoadFileError_SetUpErrorScreen();
    void CentreMousePointer();
    // real name unknown: named from what it does: MainWndProc's wait for the CD (PC only) (was sub_57C5E0)
    void DisplayNoCDScreen();
    void SetHelperText(int helper_type);
    void ResetHelperText();
    void DisplayHelperText(char *passedHelper);
    bool8 CheckHover(Int32 bleft, Int32 bright, Int32 btop, Int32 bbottom);
    void SaveStatsToFile();
    void DrawQuitGameScreen();
    // the copy at 52d1b0, which ControllerConfig.cpp's tests of m_bMenuActive call; Android's menu is another and nothing
    // names it, so the name follows PC #3299's rule and needs no tag (PC #2977)
    // real name unknown: named from what it does, after its member (was sub_52D1B0, then IsField5cSet)
    bool IsMenuActive() { return m_bMenuActive ? true : false; }
};

extern CMenuManager FrontEndMenuManager;
// the PS2's (0x512340, invented name): moves the GS display by (x, y) on top of the base offsets (0x66C86C, 0x66C870)
void SetDisplayOffset(int32 x, int32 y);
// Frontend.cpp's
extern bool gbModelViewer;
