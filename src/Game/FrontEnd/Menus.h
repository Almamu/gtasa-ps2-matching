// The menu screens' table (aScreens, the PS2's at 0x601640, PC's at 0x8ce008): 0xe0 bytes a screen on the PS2 (PC's
// 0xe2), twelve entries of 0x12 bytes from 8 (PC's 0xa), as Android's Menus.h lays the entries out (the member names
// are Android's, which are its own guesses).
#pragma once

#include "../Core/dma.h"

// the menu screens, aScreens's indices. PC's follow Android's up to SCR_QUITTING_TO_OS, less Android's SCR_GAMEOPT
// after SCR_QUIT. The PS2's are PC's up to SCR_SAVE_AND_CHEAT_SCR (23 here) with its SCR_GALLERY; the names after
// it are PC's (the PS2's 24 is the controller screen, and it has 56 screens)
enum
{
    SCR_STATS,
    SCR_GAME,
    SCR_BRIEF,
    SCR_AUDIO,
    SCR_DISPLAY,
    SCR_MAP,
    SCR_GALLERY,  // PS2 only (name ours): its title is FEH_GAL, and GetNumberOfMenuOptions treats it as SCR_MAP
    SCR_NEWGAME,
    SCR_MISSIONPACKLIST,
    SCR_LOADMISSION,
    SCR_LOADGAME,
    SCR_DELETEGAME,
    SCR_SURETOLOAD,
    SCR_SURETODELETE,
    SCR_LOAD_WARNING,
    SCR_DELETE_WARNING,
    SCR_DELETE_SUCCESS,
    SCR_SAVEGAMELIST,
    SCR_SAVEGAMEPROCEED,
    SCR_SAVE_WARNING_SCR,
    SCR_SAVE_SUCCESS,
    SCR_LOAD_INFO,
    SCR_SAVE_INFO,
    SCR_SAVE_AND_CHEAT_SCR,
    SCR_DEFAULT_DISPLAY,
    SCR_DEFAULT_AUDIO,
    SCR_DEFAULT_CONTROLS,
    SCR_AUDIO_MP3,
    SCR_DISPLAY_ADVANCED,
    SCR_LANGUAGE,
    SCR_ERRORDELETING,
    SCR_ERRORSAVE_PC,
    SCR_ERRORLOAD_PC,
    SCR_ERROR_LOAD_CORRUPT,
    SCR_OPTIONS,
    SCR_MAINMENU,
    SCR_QUIT,
    SCR_CONTROLLER_CONFIG_PC,
    SCR_REDEFINE_CHOICE,  // on foot or in a car (Android's name; aScreens's entry 37)
    SCR_CONTROLLER_REDEFINE,
    SCR_CONTROLLER_MOUSESETTINGS,
    SCR_CONTROLLER_JOYPADSETTINGS,
    SCR_PAUSEMENU,
    SCR_MAIN,
    SCR_QUITTING_TO_OS,
};

// a menu screen's entries, and the length of a screen's title and an entry's GXT key (JumpToGenericMessageScreen
// copies them with strncpy). Real names unknown: Android has the literals
#define NUM_MENU_ENTRIES 12  // real name unknown
#define MENU_TEXT_KEY_LENGTH 8  // real name unknown

// an entry's alignment (sMenuEntry's m_nAlign[0]): DrawStandardMenus draws it left-aligned, right-aligned or, for
// anything else, centred (the table's centred entries have 3). Real names unknown: Android has the literals
#define MENU_ALIGN_LEFT 1  // real name unknown
#define MENU_ALIGN_RIGHT 2  // real name unknown
#define MENU_ALIGN_CENTRE 3  // real name unknown

struct sMenuEntry
{
    uint8 m_nAction;  // what selecting it does
    char m_szName[MENU_TEXT_KEY_LENGTH];  // GXT key of its text
    int8 m_nTextType;  // signed on PC: ProcessUserInput's slot test is a signed compare
    int8 m_nTargetMenu;  // the screen it leads to
    uint8 _pad0b;  // 0 in every entry: the alignment of m_nX (was m_Unknown11)
    int16 m_nX;
    int16 m_nY;
    int8 m_nAlign[2];  // [0] the MENU_ALIGN_*, [1] 0 in every entry (was m_Unknown10; name ours)
};

// The PS2's screen is 0xe0 bytes: its title, then the entries at +8 (GetNumberOfMenuOptions, 0x23e440). It has none of
// PC's parent screen and option: going back isn't SwitchToNewScreen's (0x23b7b0)
typedef struct
{
    char m_szTitle[MENU_TEXT_KEY_LENGTH];
    sMenuEntry m_aEntries[NUM_MENU_ENTRIES];
} sMenuScreen;

// what a menu entry does (sMenuEntry's m_nAction): Android's, without its Russian, Japanese and Korean entries
// (ProcessPCMenuOptions's jump table), up to the last one PC's code shows
enum
{
    MENUOPT_NONE,
    MENU_SUBTITLE,
    MENUOPT_BACK,
    MENUOPT_YES,
    MENUOPT_NO,
    MENUOPT_JUMP,
    MENUOPT_SCAN,
    MENUOPT_JUMP_MOUSEJOYPAD,
    MENUOPT_JUMP_CONTROLS_FOOT,
    MENUOPT_JUMP_CONTROLS_CAR,
    MENUOPT_CHOOSE_NEWGAME,
    MENUOPT_CHOOSE_MISSIONPACK,
    MENUOPT_LOAD_MISSION,
    MENUOPT_SELECTGAMESLOT,
    MENUOPT_NEWGAME,
    MENUOPT_LEAVESAFEHOUSE,
    MENUOPT_SELECTLOADGAMES,
    MENUOPT_SELECTDELETEGAMES,
    MENUOPT_SELECTSAVESLOT,
    MENUOPT_SWITCHABLE_START,
    MENUOPT_SKIP,
    MENUOPT_SCROLL_STATS,
    MENUOPT_ONOFF_INVERT_CONTROLS,
    MENUOPT_ONOFF_CONTDISPLAY,
    MENUOPT_ONOFF_FRAME,
    MENUOPT_ONOFF_SUBTITLES,
    MENUOPT_ONOFF_WIDESCREEN,
    MENUOPT_SLIDER_BRIGHTNESS,
    MENUOPT_SLIDER_MUSICVOLUME,
    MENUOPT_SLIDER_SFXVOLUME,
    MENUOPT_ONOFF_BASS,
    MENUOPT_AUTO_RETUNE,
    MENUOPT_CHANNEL,
    MENUOPT_ONOFF_LEGEND,
    MENUOPT_RADAR_MODE,
    MENUOPT_HUD_MODE,
    MENUOPT_LANGUAGE,
    MENUOPT_LANGUAGE_ENGLISH,
    MENUOPT_LANGUAGE_FRENCH,
    MENUOPT_LANGUAGE_GERMAN,
    MENUOPT_LANGUAGE_ITALIAN,
    MENUOPT_LANGUAGE_SPANISH,
    MENUOPT_FX_QUALITY,
    MENUOPT_ONOFF_MIPMAP,
    MENUOPT_ANTIALIASING,
    MENUOPT_CONTROL_CONFIGURATOR,
    MENUOPT_ONOFF_MS_Y_INVERSION,
    MENUOPT_ONOFF_JOY_LEFT_X_INVERSION,
    MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION,
    MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION,
    MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION,
    MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION,
    MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION,
    MENUOPT_QUITGAME,
    MENUOPT_RESUME,
    MENUOPT_NOSELECTED,
    MENUOPT_RESOLUTION,
    MENUOPT_DEFAULT,
    MENUOPT_CONTROLMETHOD,
    MENUOPT_MOUSE_STEERING,
    MENUOPT_MOUSE_FLYING,
    MENUOPT_SLIDER_LOD,
    MENUOPT_SLIDER_MS_SPD_HORIZONTAL,
    MENUOPT_PLAY_MODE,
    MENUOPT_ONOFF_MP3_MEDIA_SCAN,
    MENUOPT_ONOFF_GALLERY,
};

// The PS2's actions aren't PC's (its table's yes and no are 4 and 5, its jumps 6). What its code shows, real names
// unknown: GetNumberOfMenuOptions doesn't count 3, the table's subtitles (the questions' lines), nor 1, which no entry
// has (PC's MENUOPT_SKIP, by its place in the test)
#define MENUOPT_PS2_SKIP 1  // real name unknown
#define MENU_PS2_SUBTITLE 3  // real name unknown
// the PS2's on/off options and sliders (ProcessOnOffMenuOptions, 0x23B3A0; CheckSliderMovement, 0x23B5C0), in PC's
// order with its motion blur, vibration and three more between the channel and the legend. Real names unknown
#define MENUOPT_PS2_ONOFF_INVERT_CONTROLS 7  // real name unknown
#define MENUOPT_PS2_ONOFF_CONTDISPLAY 8  // real name unknown
#define MENUOPT_PS2_ONOFF_BLUR 11  // real name unknown
#define MENUOPT_PS2_ONOFF_SUBTITLES 12  // real name unknown
#define MENUOPT_PS2_ONOFF_WIDESCREEN 13  // real name unknown
#define MENUOPT_PS2_SLIDER_BRIGHTNESS 14  // real name unknown
#define MENUOPT_PS2_SLIDER_MUSICVOLUME 15  // real name unknown
#define MENUOPT_PS2_SLIDER_SFXVOLUME 16  // real name unknown
#define MENUOPT_PS2_ONOFF_BASS 17  // real name unknown
#define MENUOPT_PS2_AUTO_RETUNE 18  // real name unknown
#define MENUOPT_PS2_ONOFF_LEGEND 28  // real name unknown
#define MENUOPT_PS2_HUD_MODE 30  // real name unknown
#define MENUOPT_PS2_ONOFF_VIBRATION 36  // real name unknown

// what a menu entry shows (sMenuEntry's m_nTextType): Android's up to the slots. PC has no SLOTAUTO and CP slots,
// so its TI_OPTION is 12 (ProcessUserInput)
enum
{
    TI_STRING,
    TI_SLOT1,
    TI_SLOT2,
    TI_SLOT3,
    TI_SLOT4,
    TI_SLOT5,
    TI_SLOT6,
    TI_SLOT7,
    TI_SLOT8,
    TI_MPACK,
    TI_MOUSEJOYPAD,
    TI_ENTER,
    TI_OPTION,
};

extern "C" sMenuScreen aScreens[];
