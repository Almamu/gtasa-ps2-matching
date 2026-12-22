// The game's basic types.
#pragma once

typedef signed char Int8;
typedef signed char int8;
typedef short Int16;
typedef short int16;
typedef unsigned short Char16;
typedef unsigned short char16;
typedef int Int32;
typedef int int32;
typedef __int64 Int64;
typedef unsigned char UInt8;
typedef unsigned char uint8;
typedef unsigned char UINT8;
typedef unsigned short UInt16;
typedef unsigned short uint16;
typedef unsigned int UInt32;
typedef unsigned int uint32;
typedef unsigned __int64 UInt64;
typedef unsigned __int64 uint64;
typedef char Char;
typedef unsigned char Bool8;
typedef unsigned char bool8;
typedef unsigned short Bool16;
typedef unsigned short bool16;
typedef unsigned int bool32;
typedef uint32 Bool;
typedef Char16 GxtChar;

// An integer as wide as a pointer, for the game's integers that hold one (an id made from an address, a file handle):
// Android's arch64define.h's u_native and s_native, which the 64-bit port needs (PC #4421). The matching builds see
// macros, not typedefs: a typedef is one more symbol for cl 13 to number, and would move the count-fragile functions
// (docs/decompiling.md#count-fragile-functions). The macros give cl the types the game had, so the same bytes and names
#define u_native UInt32
#define s_native Int32

// ---- Shared helpers ----
// Named forms for code the game writes out at many sites: entity references, screen and HUD scaling, frame timing and
// the PC HUD's player-info layout (Almamu/gtasa-pc-matching#4892, Almamu/gtasa-android-matching#2909). The names are a
// community member's, written for that report: the original's are unknown. Both projects have this same section, with
// the same definitions, in Core/dma.h: change both together. They're here, not in a header of their own, because every
// unit already includes dma.h and a newly included file is one more symbol for PC's cl 13 to number, which moves the
// count-fragile functions (docs/decompiling.md#count-fragile-functions); a macro costs nothing. A site that doesn't fit
// a helper exactly stays written out. Every expression macro is bracketed whole and brackets each argument where it's
// used.

// Entity references (CEntity::RegisterReference and CEntity::CleanUpOldReference, references.cpp).
// TIDYREF: clean up the reference *ref holds to ent, if ent is set; ref is usually &ent, cast to CEntity ** where ent
// points to a derived class. REGREF: register *ref as a reference to ent, which must be set.
// TIDYREF is a statement, an `if` with its block, not do { } while (0): every literal is a symbol for cl 13, so the 0
// would move PC's count-fragile functions from each header inline that uses it. Don't put it before an `else`.
#define TIDYREF(ent, ref) \
    if (ent) \
    { \
        (ent)->CleanUpOldReference(ref); \
    }
#define REGREF(ent, ref) ((ent)->RegisterReference(ref))
// TIDYREF_NOTINWORLD: the same cleanup, named for a reference whose entity may have left the world (the report's
// definition: TIDYREF itself)
#define TIDYREF_NOTINWORLD(ent, ref) TIDYREF(ent, ref)

// Screen and HUD scaling. SCREEN_WIDTH/HEIGHT: the screen's size, as floats. DEFAULT_SCREEN_WIDTH/HEIGHT: the window
// RsInitialize opens before the video mode is chosen. DEFAULT_HUD_WIDTH/HEIGHT: the 640 x 448 screen the HUD, the front
// end and the scripts' coordinates are written for (name ours, not the report's: its DEFAULT_SCREEN_* are 640 x 480).
// HUD_MULT_X/Y: that screen scaled to this one. SCALE_HUD_X/Y: a size on it, scaled, the size first: PC's cl folds the
// two constants of `screenWidth / 640.0f * size` into one, which this order keeps apart. HUD_X/Y: a place measured from
// the left or top edge. HUD_RIGHT_X, HUD_BOTTOM_Y: a place measured from the right or bottom edge. HUD_CENTER_Y: a place
// above the screen's middle, whose half height is in whole pixels. Brackets are nodes for PC's cl scheduler
// (docs/decompiling.md#the-scheduler): HUD_MULT_X/Y spell their ratio out, as PC's SCREEN_SCALE_X/Y did, rather than
// going through SCREEN_WIDTH/HEIGHT, and PC's sites that write `(float)RsGlobal.screenWidth` keep it, since
// SCREEN_WIDTH's brackets moved CCamera::CalculateFrustumPlanes' code.
// The PS2's screen is always 640 x 448: its HUD and front end code has these sums worked out (CHud::DrawAreaName's
// PrintStringFromBottom at 608, 420: 2ad534; nothing outside RsInitialize and the video mode's setup reads
// RsGlobal.screenWidth or screenHeight), so the PS2's macros are constants and its scaling is none.
#define DEFAULT_SCREEN_WIDTH 640
#define DEFAULT_SCREEN_HEIGHT 448  // the PS2's: RsInitialize stores 0x1C0 (0x39B7EC)
#define SCREEN_WIDTH ((float)DEFAULT_SCREEN_WIDTH)
#define SCREEN_HEIGHT ((float)DEFAULT_SCREEN_HEIGHT)
#define DEFAULT_HUD_WIDTH 640.0f
#define DEFAULT_HUD_HEIGHT 448.0f
#define HUD_MULT_X 1.0f
#define HUD_MULT_Y 1.0f
#define SCALE_HUD_X(x) (x)
#define SCALE_HUD_Y(y) (y)
#define HUD_X(x) (SCALE_HUD_X(x))
#define HUD_Y(y) (SCALE_HUD_Y(y))
#define HUD_RIGHT_X(x) (SCREEN_WIDTH - SCALE_HUD_X(x))
#define HUD_BOTTOM_Y(y) (SCREEN_HEIGHT - SCALE_HUD_Y(y))
#define HUD_CENTER_Y(y) (DEFAULT_SCREEN_HEIGHT / 2 - SCALE_HUD_Y(y))
// HUD_480_Y: the PS2's text sizes and places down the screen are PC's scaled from a 480 line screen (the report's
// DEFAULT_SCREEN_HEIGHT) to its 448 lines, worked out: DrawAreaName's 1.9 is 1.7733333 (663da4), DrawBustedWastedMessage's
// 30 and 2.1 are 28 (2af57c) and 1.96 (663d8c), DrawMissionTitle's 115 and 1.3 are 107.33 (448 - 340.67 at 663dac) and
// 1.2133 (663da8), DrawOddJobMessage's 1.35 and 140 are 1.26 (663d6c) and 130.67 (663d70). Dividing by 480 / 448 is the
// one way of folding it that gives all of their last bits. The radar's and the player info's places aren't scaled
#define HUD_480_Y(y) ((y) / (480.0f / 448.0f))
// the camera's view window and aspect ratio before the game's settings change them (CameraSize)
#define DEFAULT_VIEWWINDOW 0.7f
#define DEFAULT_ASPECTRATIO (4.0f / 3.0f)

// Frame timing. EVERY_N_FRAMES: true one frame in n. FLASH_EVERY_N_FRAME: on for n frames, then off for n, for n a
// power of two: the frame counter's bit worth n. SHOULD_FLASH: by the game clock, off for `off` ms, then on for `on` ms.
// EVERY_N_FRAMES spells `% n == 0`, with a 0 that `!(m_FrameCounter & 7)` doesn't have, so PC's count-fragile units
// keep their written-out tests.
#define EVERY_N_FRAMES(n) ((CTimer::m_FrameCounter % (n)) == 0)
#define FLASH_EVERY_N_FRAME(n) (CTimer::m_FrameCounter & (n))
#define SHOULD_FLASH(on, off) (CTimer::GetTimeInMilliseconds() % ((on) + (off)) > (off))
// EACH_FRAME: a per-frame amount times 16, the report's definition (the flight-time stats add GetTimeStep() * 16)
#define EACH_FRAME(value) ((value) * 16)

// The PC HUD's player info (CHud::DrawPlayerInfo and the bars it draws): places and sizes on the 640 x 448 screen, the
// x's measured from the screen's right edge. Android's HUD is the touch widgets', which lay out on their own, so it has
// these and uses none. Player 1's armour, breath and health bars are BAR_HEIGHT apart plus a gap of 5, then 6;
// player 2's, below them in a co-op game, have gaps of 6 and 6.
#define HUD_PLAYERINFO_RIGHT_MARGIN 32.0f  // the clock's, the money's and the weapon icon's right edge
#define HUD_PLAYERINFO_CLOCK_Y 22.0f
#define HUD_PLAYERINFO_MONEY_Y 89.0f
#define HUD_PLAYERINFO_NUMBERS_SCALE_X 0.55f  // the clock's and the money's font scale
#define HUD_PLAYERINFO_NUMBERS_SCALE_Y 1.1f
#define HUD_PLAYERINFO_BAR_HEIGHT 9.0f  // the health, armour and breath bars'
#define HUD_PLAYERINFO_ARMOUR_X 94.0f
#define HUD_PLAYERINFO_ARMOUR_Y 48.0f
#define HUD_PLAYERINFO_BREATH_X 94.0f
#define HUD_PLAYERINFO_BREATH_Y (HUD_PLAYERINFO_ARMOUR_Y + HUD_PLAYERINFO_BAR_HEIGHT + 5.0f)
#define HUD_PLAYERINFO_HEALTH_X 141.0f
#define HUD_PLAYERINFO_HEALTH_Y (HUD_PLAYERINFO_BREATH_Y + HUD_PLAYERINFO_BAR_HEIGHT + 6.0f)
#define HUD_PLAYERINFO_HEALTH_BAR_WIDTH 109.0f  // at the default maximum health
#define HUD_PLAYERINFO_ARMOUR_BAR_WIDTH 62.0f
#define HUD_PLAYERINFO_BREATH_BAR_WIDTH 62.0f
#define HUD_PLAYERINFO_WEAPON_Y 20.0f  // the weapon icon's top
#define HUD_PLAYERINFO_WEAPON_ICON_WIDTH 47.0f
#define HUD_PLAYERINFO_WEAPON_ICON_HEIGHT HUD_480_Y(58.0f)  // the PS2's is scaled (54.13 at 663cf0)
#define HUD_PLAYERINFO_AMMO_Y_OFFSET 43.0f  // the ammo count, below the weapon icon's top
#define HUD_PLAYERINFO_PLAYER2_ARMOUR_Y 164.0f
#define HUD_PLAYERINFO_PLAYER2_BREATH_Y (HUD_PLAYERINFO_PLAYER2_ARMOUR_Y + HUD_PLAYERINFO_BAR_HEIGHT + 6.0f)
#define HUD_PLAYERINFO_PLAYER2_HEALTH_Y (HUD_PLAYERINFO_PLAYER2_BREATH_Y + HUD_PLAYERINFO_BAR_HEIGHT + 6.0f)
#define HUD_PLAYERINFO_PLAYER2_WEAPON_Y 138.0f
#define HUD_PLAYERINFO_PLAYER2_WEAPON_X_OFFSET 111.0f  // in pixels, unscaled
// the wanted stars, right to left from HUD_PLAYERINFO_WANTED_X. The PS2's place and x scale are scaled from 480 lines
// (CHud::DrawWanted's 663d00-663d08), and its y scale is 1.21 scaled twice, 2 bits over (so it's written out)
#define HUD_PLAYERINFO_WANTED_X 29.0f
#define HUD_PLAYERINFO_WANTED_Y HUD_480_Y(114.0f)
#define HUD_PLAYERINFO_WANTED_STAR_SPACING 18.0f
#define HUD_PLAYERINFO_WANTED_SCALE_X HUD_480_Y(0.605f)
#define HUD_PLAYERINFO_WANTED_SCALE_Y 1.0540446f
