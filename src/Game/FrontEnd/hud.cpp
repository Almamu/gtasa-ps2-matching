// The PS2 compiled this file for size (-O4, not -O4,p): its code is -O4's
#pragma optimize_for_size on

#include "hud.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/garages.h"
#include "../Core/Debug.h"
#include "../Core/Game.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/Wanted.h"
#include "../Core/Clock.h"
#include "../Peds/PedIntelligence.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Camera.h"
#include "../Control/script.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "Frontend.h"
#include "Radar.h"
#include "menusystem.h"
#include "../Core/Pad.h"
#include "../Control/gamelogic.h"
#include "../Control/entryexits.h"
#include "../Control/gangwars.h"

// Was FAKEMATCH PC #2917; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on PC #3296.
// IsInRange10To15 is written as a free function with an invented name: nothing in the exe refers to
// it, so its class, name and parameters are unknown. Its copy heads hud.cpp's run of inline copies (fm7), so it's most
// likely a header inline that hud.cpp used, not a function of this file. It's defined here, ahead of user.h, as cl
// writes a function where its body is parsed: the original's run has onsctime.h's COnscreenCounterEntry::GetColourID
// (588820), CWeapon::GetWeaponAmmoInClip and CTaskSimpleUseGun::GetSkipAim after it (definition order fitted to the
// original's layout, untagged: maintainer's ruling 2026-11-28 12:43Z, PC #3750; PC #3751 wp5)
int IsInRange10To15(int n) // real name unknown: named from what it does; nothing calls it (was sub_588800)
{
    if (n >= 10 && n < 16)
        return 1;
    return 0;
}
#include "../Core/user.h"
#include "../Peds/PopCycle.h"
#include "../Core/zones.h"
#include "../Peds/PlayerPed.h"
#include "hud_colour.h"
#include "../Renderer/font.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Core/KeyGen.h"
#include "../Renderer/Sprite.h"
#include "../skeleton/skeleton.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Renderer/sprite2d.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Weapons/WeaponInfo.h"
#include "../Task/TaskAttack.h"
#include "../Audio/AudioEngine.h"
#include "../Peds/PedGroup.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Core/ModelIds.h"
#include "../Control/replay.h"

// Android has eight big-message rows where this build has seven (messages.h has BIG_MESSAGE_5 to 7): its BIG_MESSAGE_8
// is a row of its own (drawn at the top of the screen), while this build's row 6 is its BIG_MESSAGE_7 (value 6 in
// libGTASA's DWARF, messages.h:67, and drawn the same way at y 60). NUM_BIG_MESSAGE_ROWS follows BIG_MESSAGE_7 here,
// so it is 7 (messages.h)

#include "../Control/darkel.h"

// The file's .bss, defined last to first of the original's (baa388-bab213), as the precompiled header lays out the
// last defined first
CSprite2d CHud::Sprites[HUD_END];
Int16 OddJob2On;
bool8 CHud::bDrawingVitalStats;
Int16 CHud::m_ItemToFlash;
char *CHud::m_pZoneName;
char *CHud::m_pLastZoneName;
char *CHud::m_ZoneToPrint;
char CHud::m_Message[MAX_MESSAGE_LENGTH];
char CHud::m_BigMessage[NUM_BIG_MESSAGE_ROWS][HUD_BIG_MESSAGE_LENGTH];
char LastBigMessage[NUM_BIG_MESSAGE_ROWS][HUD_BIG_MESSAGE_LENGTH];
Int32 CHud::m_ZoneNameTimer;
Int32 CHud::m_ZoneFadeTimer;
Int32 CHud::m_ZoneState;
char CHud::m_HelpMessage[MAX_MESSAGE_LENGTH];
char CHud::m_LastHelpMessage[MAX_MESSAGE_LENGTH];
char CHud::m_HelpMessageToPrint[MAX_MESSAGE_LENGTH];
Int32 CHud::m_HelpMessageQuick;
Int32 CHud::m_HelpMessageTimer;
Int32 CHud::m_HelpMessageState;
bool8 CHud__HelpMessageSound;
UInt16 statid;
UInt16 nStatMaxValue; // real name unknown: named from its use in CHud::SetHelpMessageStatUpdate (was unk_baa46c)
float fStatValue; // real name unknown: named from its use in CHud::SetHelpMessageStatUpdate (was unk_baa468)
bool8 CHud__HelpMessagePermanence;
// PC only, with no names on Android: the labels' names, as are CHud__HelpMessageSound's and
// CHud__HelpMessagePermanence's
float CHud__HelpMessageDisplayTime;
bool CHud::m_Wants_To_Draw_Hud;
bool CHud::m_Wants_To_Draw_3dMarkers;
char *CHud::m_pVehicleName;
char *CHud::m_pLastVehicleName;
Int32 CHud::m_VehicleNameTimer;
Int32 CHud::m_VehicleFadeTimer;
Int32 CHud::m_VehicleState;
char *CHud::m_pVehicleNameToPrint;
Int32 CHud::m_LastTimeEnergyLost;
Int32 CHud::m_EnergyLostTimer;
Int32 CHud::m_EnergyLostFadeTimer;
Int32 CHud::m_EnergyLostState;
Int32 CHud::m_LastDisplayScore;
Int32 CHud::m_DisplayScoreTimer;
Int32 CHud::m_DisplayScoreFadeTimer;
Int32 CHud::m_DisplayScoreState;
Int32 CHud::m_LastWanted;
Int32 CHud::m_WantedTimer;
Int32 CHud::m_WantedFadeTimer;
Int32 CHud::m_WantedState;
Int32 CHud::m_LastWeapon;
Int32 CHud::m_WeaponTimer;
Int32 CHud::m_WeaponFadeTimer;
Int32 CHud::m_WeaponState;
Int32 CHud::m_ClockState;
UInt32 CHud::m_LastBreathTime;
bool8 CHud::bScriptDontDisplayRadar;
bool8 CHud::bScriptForceDisplayWithCounters;
bool8 CHud::bScriptDontDisplayVehicleName;
bool8 CHud::bScriptDontDisplayAreaName;
float BigMessageInUse[NUM_BIG_MESSAGE_ROWS];
float BigMessageX[NUM_BIG_MESSAGE_ROWS];
float BigMessageAlpha[NUM_BIG_MESSAGE_ROWS];
Int16 OddJob2Timer;
float OddJob2XOffset;
float OddJob2OffTimer;
bool8 CounterOnLastFrame[NUM_ONSCREEN_COUNTERS];
Int16 CounterFlashTimer[NUM_ONSCREEN_COUNTERS];
bool8 TimerOnLastFrame;
Int16 TimerFlashTimer;

// The HUD's places, sizes and timings are hud.h's HUD_* names (the player info's are Core/dma.h's HUD_PLAYERINFO_*).
// Left bare on purpose (PC #4452): CRGBA's components and 255 as full alpha; the sizes passed to CFont::SetEdge and
// SetDropShadowPosition and the periods passed to FLASH_EVERY_N_FRAME, which the calls name; percentages (`* 100.0f`)
// and conversions between seconds and milliseconds; CSprite::RenderOneXLUSprite's depth arguments; GetYPosBasedOnHealth's
// adjusters, each caller's own; IsInRange10To15's range, which its name says; and the stat key's digit tests in
// DrawHelpText
UInt16 textBoxWidth = HUD_HELP_BOX_WIDTH;  // a UInt16 on the PS2 (DrawHelpText's lhu, 0x2AE4AC)
float textBoxYOffset = HUD_HELP_BOX_Y_OFFSET;

void CHud::Shutdown()
{
    int32 hudTxdId;
    int32 i;

    for (i = 0; i < HUD_END; i++)
        Sprites[i].Delete();

    hudTxdId = CTxdStore::FindTxdSlot("hud");
    CTxdStore::RemoveTxdSlot(hudTxdId);
}

void CHud::ReInitialise()
{
    Int32 Counter;
    Int32 i;

    m_Wants_To_Draw_Hud = true;
    m_Wants_To_Draw_3dMarkers = true;

    m_ZoneNameTimer = 0;
    m_pZoneName = NULL;
    m_pLastZoneName = NULL;
    m_ZoneState = ZONE_OFF;

    // the PS2 clears the strings in loops (0x2A8E58), as SetHelpMessage does
    for (i = 0; i < MAX_MESSAGE_LENGTH; i++)
    {
        m_HelpMessage[i] = 0;
        m_LastHelpMessage[i] = 0;
        m_HelpMessageToPrint[i] = 0;
    }
    m_HelpMessageQuick = 0;
    m_HelpMessageTimer = 0;
    m_HelpMessageState = ZONE_OFF;
    CHud__HelpMessageSound = false;
    statid = 0;
    nStatMaxValue = STAT_CAPPED_MAX;
    fStatValue = 0.0f;
    CHud__HelpMessagePermanence = false;
    CHud__HelpMessageDisplayTime = 1.0f;
    textBoxWidth = HUD_HELP_BOX_WIDTH;

    m_pVehicleName = NULL;
    m_pLastVehicleName = NULL;
    m_pVehicleNameToPrint = NULL;

    m_VehicleNameTimer = 0;
    m_VehicleFadeTimer = 0;
    m_VehicleState = ZONE_OFF;

    for (i = 0; i < MAX_MESSAGE_LENGTH; i++)
        m_Message[i] = 0;

    for (i = 0; i < NUM_BIG_MESSAGE_ROWS; i++)
    {
        BigMessageInUse[i] = 0.0f;
        for (Counter = 0; Counter < HUD_BIG_MESSAGE_LENGTH; Counter++)
            m_BigMessage[i][Counter] = 0;
    }

    for (Counter = 0; Counter < NUM_ONSCREEN_COUNTERS; Counter++)
    {
        CounterOnLastFrame[Counter] = false;
        CounterFlashTimer[Counter] = 0;
    }
    TimerOnLastFrame = false;
    TimerFlashTimer = 0;

    bScriptDontDisplayRadar = false;
    bScriptForceDisplayWithCounters = false;
    bScriptDontDisplayVehicleName = false;
    bScriptDontDisplayAreaName = false;
    m_ItemToFlash = -1;

    textBoxYOffset = HUD_HELP_BOX_Y_OFFSET;

    OddJob2On = 0;
    OddJob2Timer = 0;
    OddJob2XOffset = 0.0f;
    OddJob2OffTimer = 0.0f;

    m_LastTimeEnergyLost = CWorld::Players[CWorld::PlayerInFocus].LastTimeEnergyLost;
    m_EnergyLostTimer = 0;
    m_EnergyLostFadeTimer = 0;
    m_EnergyLostState = ZONE_FORCE_ON;
    m_LastDisplayScore = CWorld::Players[CWorld::PlayerInFocus].DisplayScore;
    m_DisplayScoreTimer = 0;
    m_DisplayScoreFadeTimer = 0;
    m_DisplayScoreState = ZONE_FORCE_ON;
    m_LastWanted = 0;
    m_WantedTimer = 0;
    m_WantedFadeTimer = 0;
    m_WantedState = ZONE_FORCE_ON;
    m_LastWeapon = 0;
    m_WeaponTimer = 0;
    m_WeaponFadeTimer = 0;
    m_WeaponState = ZONE_FORCE_ON;
    m_ClockState = 1;
    m_LastBreathTime = 0;
}

void CHud::GetRidOfAllHudMessages(bool8 bIgnoreMissionTitle)
{
    Int32 Counter, Counter2;

    m_ZoneNameTimer = 0;
    m_pZoneName = NULL;
    m_ZoneState = ZONE_OFF;

    // one loop clears all three on the PS2 (0x2A9068)
    for (Counter = 0; Counter < MAX_MESSAGE_LENGTH; Counter++)
    {
        m_HelpMessage[Counter] = 0;
        m_LastHelpMessage[Counter] = 0;
        m_HelpMessageToPrint[Counter] = 0;
    }
    m_HelpMessageQuick = 0;
    m_HelpMessageTimer = 0;
    m_HelpMessageState = ZONE_OFF;
    CHud__HelpMessageSound = false;
    statid = 0;
    nStatMaxValue = STAT_CAPPED_MAX;
    fStatValue = 0.0f;
    CHud__HelpMessagePermanence = false;
    CHud__HelpMessageDisplayTime = 1.0f;

    m_pVehicleName = NULL;
    m_pVehicleNameToPrint = NULL;

    m_VehicleNameTimer = 0;
    m_VehicleFadeTimer = 0;
    m_VehicleState = ZONE_OFF;

    for (Counter = 0; Counter < MAX_MESSAGE_LENGTH; Counter++)
        m_Message[Counter] = 0;

    for (Counter = 0; Counter < NUM_BIG_MESSAGE_ROWS; Counter++)
    {
        if (BigMessageInUse[Counter] == 0.0f &&
            (!bIgnoreMissionTitle || (Counter != BIG_MESSAGE_TITLE && Counter != BIG_MESSAGE_5)))
        {
            for (Counter2 = 0; Counter2 < HUD_BIG_MESSAGE_LENGTH; Counter2++)
                m_BigMessage[Counter][Counter2] = 0;
        }
    }
}

bool8 CHud::HelpMessageShown()
{
    return m_HelpMessageState != ZONE_OFF;
}

float CHud::GetYPosBasedOnHealth(uint8 player, float initial_pos, int8 adjuster)
{
    float y_position = initial_pos;

    // with the default maximum health of 100 (CPlayerInfo's), the item moves up by the caller's adjuster

    if (CWorld::Players[player].MaxHealth < 101.0f)
        y_position -= adjuster;  // not scaled to the screen on the PS2 (0x2A9208)

    return y_position;
}

void CHud::SetZoneName(char *pZoneName, bool8 forced)
{
    if (forced || (CGame::currArea == AREA_MAIN_MAP && m_ZoneState == ZONE_OFF))
        m_pZoneName = pZoneName;
}

// the PS2's: no replay test, each test returning, the buffers cleared in one loop and the stores in another order
// (0x2A9260)
void CHud::SetHelpMessage(const char *pString, bool bQuick, bool bPermanent, bool bBrief)
{
    UInt16 i;

    if (m_BigMessage[BIG_MESSAGE_5][0])
        return;
    if (CGarages::MessageIDString[0])
        return;
    if (CCutsceneMgr::IsCutsceneRunning())
        return;

    for (i = 0; i < MAX_MESSAGE_LENGTH; i++)
    {
        m_HelpMessage[i] = 0;
        m_LastHelpMessage[i] = 0;
        m_HelpMessageToPrint[i] = 0;
    }
    CMessages::GxtStringCopy(m_HelpMessage, (char *)pString, MAX_MESSAGE_LENGTH);
    CMessages::InsertPlayerControlKeysInString(m_HelpMessage);

    if (m_HelpMessageState != ZONE_OFF && CMessages::GxtStringCompare(m_HelpMessage, m_HelpMessageToPrint, MAX_MESSAGE_LENGTH))
        return;

    for (i = 0; i < MAX_MESSAGE_LENGTH; i++)
        m_LastHelpMessage[i] = 0;
    if (pString == NULL)
    {
        m_HelpMessage[0] = 0;
        m_HelpMessageToPrint[0] = 0;
    }

    if (bPermanent)
    {
        m_HelpMessageState = ZONE_ON;
        CMessages::GxtStringCopy(m_HelpMessageToPrint, m_HelpMessage, MAX_MESSAGE_LENGTH);
        CMessages::GxtStringCopy(m_LastHelpMessage, m_HelpMessage, MAX_MESSAGE_LENGTH);
    }
    else
        m_HelpMessageState = ZONE_OFF;

    if (bBrief)
        CMessages::AddToPreviousBriefArray((char *)pString, -1, -1, -1, -1, -1, -1, NULL);

    CHud__HelpMessageSound = bQuick;
    CHud__HelpMessagePermanence = bPermanent;
    nStatMaxValue = STAT_CAPPED_MAX;
    statid = 0;
    fStatValue = 0.0f;
}

// as SetHelpMessage on the PS2 (0x2A9420)
void CHud::SetHelpMessageStatUpdate(bool8 bIncrement, UInt16 nStatID, float fValue, float fMaxValue)
{
    UInt16 i;

    if (m_BigMessage[BIG_MESSAGE_5][0])
        return;
    if (CGarages::MessageIDString[0])
        return;
    if (CCutsceneMgr::IsCutsceneProcessing())
        return;

    for (i = 0; i < MAX_MESSAGE_LENGTH; i++)
    {
        m_HelpMessage[i] = 0;
        m_LastHelpMessage[i] = 0;
        m_HelpMessageToPrint[i] = 0;
    }

    if (m_HelpMessageState != ZONE_OFF && CMessages::GxtStringCompare(m_HelpMessage, m_HelpMessageToPrint, MAX_MESSAGE_LENGTH))
        return;

    for (i = 0; i < MAX_MESSAGE_LENGTH; i++)
        m_LastHelpMessage[i] = 0;
    m_HelpMessageState = ZONE_OFF;
    CHud__HelpMessageSound = false;
    CHud__HelpMessagePermanence = false;
    statid = nStatID;
    fStatValue = fValue;
    nStatMaxValue = fMaxValue;
    if (bIncrement)
        strcpy(gString, "+");
    else
        strcpy(gString, "-");
    AsciiToGxtChar(gString, m_HelpMessage);
}

// real name unknown: named from what it does, after CHud::SetHelpMessage (PRINT_HELP_FOREVER_WITH_NUMBER's) (was sub_588e30)
void SetHelpMessageWithNumber(char *pText, Int32 Number, bool bQuick, bool bPermanent)
{
    // the PS2's (0x2A95B0): a 512 byte string, a return for each test, the last message cleared in a loop and the
    // flags stored as SetHelpMessage stores them
    char String[512];
    UInt16 i;

    if (CHud::m_BigMessage[BIG_MESSAGE_5][0])
        return;
    if (CGarages::MessageIDString[0])
        return;
    if (CCutsceneMgr::IsCutsceneProcessing())
        return;

    CMessages::InsertNumberInString(pText, Number, -1, -1, -1, -1, -1, String);
    CMessages::GetGxtStringLength(String);
    CMessages::GxtStringCopy(CHud::m_HelpMessage, String, MAX_MESSAGE_LENGTH);
    CMessages::InsertPlayerControlKeysInString(CHud::m_HelpMessage);

    for (i = 0; i < MAX_MESSAGE_LENGTH; i++)
        CHud::m_LastHelpMessage[i] = 0;
    if (bPermanent)
    {
        CHud::m_HelpMessageState = CHud::ZONE_ON;
        CMessages::GxtStringCopy(CHud::m_HelpMessageToPrint, CHud::m_HelpMessage, MAX_MESSAGE_LENGTH);
        CMessages::GxtStringCopy(CHud::m_LastHelpMessage, CHud::m_HelpMessage, MAX_MESSAGE_LENGTH);
    }
    else
        CHud::m_HelpMessageState = CHud::ZONE_OFF;

    CHud__HelpMessageSound = bQuick;
    CHud__HelpMessagePermanence = bPermanent;
    nStatMaxValue = STAT_CAPPED_MAX;
    statid = 0;
    fStatValue = 0.0f;
}

void CHud::SetVehicleName(char *pVehName)
{
    m_pVehicleName = pVehName;
}

void CHud::SetMessage(char *pMessage)
{
    UInt16 loop = 0;

    if (pMessage)
    {
        while (loop < MAX_MESSAGE_LENGTH && pMessage[loop] != 0)
        {
            m_Message[loop] = pMessage[loop];
            loop++;
        }
    }
    else
        m_Message[0] = 0;

    m_Message[loop] = 0;
}

void CHud::SetBigMessage(char *pMessage, UInt16 Row)
{
    if (BigMessageInUse[Row] == 0.0f)
    {
        UInt16 loop = 0;

        // a changed odd-job message restarts its slide-in
        if (Row == BIG_MESSAGE_6)
        {
            while (loop < HUD_BIG_MESSAGE_LENGTH && pMessage[loop] != 0)
            {
                if (pMessage[loop] != LastBigMessage[Row][loop])
                {
                    OddJob2OffTimer = 0.0f;
                    OddJob2On = 0;
                }

                m_BigMessage[Row][loop] = pMessage[loop];
                LastBigMessage[Row][loop] = pMessage[loop];
                loop++;
            }
        }
        else
        {
            while (loop < HUD_BIG_MESSAGE_LENGTH && pMessage[loop] != 0)
            {
                m_BigMessage[Row][loop] = pMessage[loop];
                loop++;
            }

            pMessage[0] = 0;
        }

        m_BigMessage[Row][loop] = 0;
        m_BigMessage[Row][loop] = 0;  // twice on the PS2 (0x2A9868)
        LastBigMessage[Row][loop] = 0;
    }
}

void CHud::ResetWastedText()
{
    BigMessageInUse[BIG_MESSAGE_WASTED] = 0.0f;
    m_BigMessage[BIG_MESSAGE_WASTED][0] = 0;

    BigMessageInUse[BIG_MESSAGE_COMPLETE] = 0.0f;
    m_BigMessage[BIG_MESSAGE_COMPLETE][0] = 0;
}

// the labels' names (CHud__PrintArmourForPlayer...): Android draws these with its widgets
void CHud::PrintArmourForPlayer(Int32 player, Int32 x, Int32 y)
{
    if ((m_ItemToFlash == HUD_FLASH_ARMOUR && FLASH_EVERY_N_FRAME(8)) || m_ItemToFlash != HUD_FLASH_ARMOUR)
    {
        if (CWorld::Players[player].pPed->m_nArmour > 1.0f)
        {
            CSprite2d::DrawBarChart(x, y, HUD_PLAYERINFO_ARMOUR_BAR_WIDTH * HUD_MULT_X,
                                    HUD_PLAYERINFO_BAR_HEIGHT * HUD_MULT_Y,
                                    CWorld::Players[player].pPed->m_nArmour / CWorld::Players[player].MaxArmour *
                                        100.0f,
                                    0, false, true, HudColour.GetRGBA(HUD_COLOUR_WHITE), CRGBA(0, 0, 0, 0));
        }
    }
}

void CHud::PrintBreathForPlayer(Int32 player, Int32 x, Int32 y)
{
    if ((m_ItemToFlash == HUD_FLASH_BREATH && FLASH_EVERY_N_FRAME(8)) || m_ItemToFlash != HUD_FLASH_BREATH)
    {
        float breath = CWorld::Players[player].pPed->GetPlayerData()->m_fBreath /
                       CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);

        CSprite2d::DrawBarChart(x, y, HUD_PLAYERINFO_BREATH_BAR_WIDTH * HUD_MULT_X,
                                HUD_PLAYERINFO_BAR_HEIGHT * HUD_MULT_Y, breath * 100.0f, 0,
                                false, true, HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE), CRGBA(0, 0, 0, 0));
    }
}

// PC-only stubs with no name or use in any source (was FAKEMATCH PC #2917; closed as unimprovable, maintainer
// 2026-11-19) nullsub_344 and nullsub_345 are written as free functions with their placeholder names: nothing in the
// exe refers to either, so their class, names and parameters are unknown, and only their addresses put them here.
void nullsub_344()
{
}

void CHud::PrintHealthForPlayer(Int32 player, Int32 x, Int32 y)
{
    // the PS2's tests (0x2A9B78): a flashing health bar also shows when the player in focus is low on health
    if ((m_ItemToFlash == HUD_FLASH_HEALTH && FLASH_EVERY_N_FRAME(8)) || m_ItemToFlash != HUD_FLASH_HEALTH ||
        ((Int16)CWorld::Players[CWorld::PlayerInFocus].pPed->m_nHealth < HUD_HEALTH_FLASH_LEVEL && FLASH_EVERY_N_FRAME(8)))
    {
        if ((Int16)CWorld::Players[player].pPed->m_nHealth >= HUD_HEALTH_FLASH_LEVEL ||
            ((Int16)CWorld::Players[player].pPed->m_nHealth < HUD_HEALTH_FLASH_LEVEL && FLASH_EVERY_N_FRAME(8)))
        {
            UInt16 width = CWorld::Players[player].MaxHealth * HUD_MULT_X *
                           HUD_PLAYERINFO_HEALTH_BAR_WIDTH / CStats::GetFatAndMuscleModifier(STAT_MODIFIER_MAX_HEALTH_LIMIT);
            float health = CWorld::Players[player].pPed->m_nHealth * 100.0f / CWorld::Players[player].MaxHealth;

            CSprite2d::DrawBarChart(x + (HUD_PLAYERINFO_HEALTH_BAR_WIDTH * HUD_MULT_X - width), y,
                                    width, HUD_PLAYERINFO_BAR_HEIGHT * HUD_MULT_Y, health, 0,
                                    false, true, HudColour.GetRGBA(HUD_COLOUR_RED), CRGBA(0, 0, 0, 0));
        }
    }
}

// The PS2 works the gift test out as a bool, then tests it (0x2AA27C): an inline function's. Name ours
inline bool IsGiftWeapon(eWeaponType type) { return type >= WEAPONTYPE_DILDO1 && type < WEAPONTYPE_GRENADE; }

void CHud::DrawWeaponAmmo(CPed *pPed, Int32 x, Int32 y, float fAlpha)
{
    Int32 nAmmo = pPed->GetWeapon()->m_nAmmoTotal;
    Int32 nClipSize =
        CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill())->m_nAmmo;

    // "spare-clip" for weapons with a real clip (the flamethrower's in tenths), else the total
    if (nClipSize > 1 && nClipSize < HUD_NO_CLIP_SIZE)
    {
        if (pPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_FLAMETHROWER)
            sprintf(gString, "%d-%d", MIN(HUD_MAX_AMMO_SHOWN, (nAmmo - pPed->GetWeapon()->GetWeaponAmmoInClip()) / HUD_FLAMETHROWER_AMMO_SCALE),
                    pPed->GetWeapon()->GetWeaponAmmoInClip() / HUD_FLAMETHROWER_AMMO_SCALE);
        else
            sprintf(gString, "%d-%d", MIN(HUD_MAX_AMMO_SHOWN, nAmmo - pPed->GetWeapon()->GetWeaponAmmoInClip()),
                    pPed->GetWeapon()->GetWeaponAmmoInClip());
    }
    else
    {
        sprintf(gString, "%d", nAmmo);
    }

    AsciiToGxtChar(gString, gGxtString);

    CFont::SetBackground(false, false);
    CFont::SetScale(HUD_SMALL_TEXT_SCALE_X * HUD_MULT_X,
                    HUD_SMALL_TEXT_SCALE_Y * HUD_MULT_Y);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(DEFAULT_HUD_WIDTH * HUD_MULT_X);
    CFont::SetProportional(true);
    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

    // no count for infinite ammo (9999 or more), in a frenzy, or for weapons without ammo
    if (CMaths::Min((float)HUD_MAX_AMMO_SHOWN, nAmmo - pPed->GetWeapon()->GetWeaponAmmoInClip()) != (float)HUD_MAX_AMMO_SHOWN && !CDarkel::FrenzyOnGoing() &&
        pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED &&
        pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_DETONATOR &&
        !IsGiftWeapon(pPed->GetWeapon()->m_eWeaponType) &&
        pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_PARACHUTE &&
        CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->m_eWeaponType, WEAPONSKILL_STD)->GetWeaponFireType() !=
            FIRETYPE_USE &&
        CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->m_eWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot > WEAPONSLOT_TYPE_MELEE)
    {
        CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_LIGHTBLUE, fAlpha));
        CFont::PrintString(x, y, gGxtString);
    }

    CFont::SetEdge(0);
}

// PC only (Android draws a CWidgetVitalStats): the stats window shown while the vital stats key is held
void CHud::DrawVitalStats()
{
    if (TheCamera.m_WideScreenOn)  // the PS2 has no replays
        return;

    eWeaponType CurrentWeaponType = FindPlayerPed()->GetWeapon()->m_eWeaponType;

    if (CurrentWeaponType == WEAPONTYPE_TEC9)
        CurrentWeaponType = WEAPONTYPE_MICRO_UZI;

    CFont::SetBackground(false, false);
    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetWrapx(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetProportional(true);

    Int16 nTextX = SCALE_HUD_X(HUD_STATS_TEXT_X) + HUD_STATS_X;
    Int16 nBarX = SCALE_HUD_X(HUD_STATS_BAR_X) + HUD_STATS_X;
    Int16 nBarOffsetY = SCALE_HUD_Y(HUD_STATS_BAR_Y_OFFSET);
    Int16 nY;

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedIntelligence()->GetTaskSwim() ||
        (CurrentWeaponType >= WEAPONTYPE_PISTOL && CurrentWeaponType <= WEAPONTYPE_TEC9))
    {
        FrontEndMenuManager.DrawWindow(CRect(HUD_STATS_X, HUD_STATS_TOP, SCALE_HUD_X(HUD_STATS_WIDTH) + HUD_STATS_X,
                                             HUD_STATS_TOP + SCALE_HUD_Y(HUD_STATS_HEIGHT)),
                                       "FEH_STA", 0, CRGBA(0, 0, 0, HUD_STATS_WINDOW_ALPHA), SWIRLS_NONE, true);
        nY = HUD_STATS_TOP + SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT);
    }
    else
    {
        FrontEndMenuManager.DrawWindow(CRect(HUD_STATS_X, HUD_STATS_TOP + SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT),
                                             SCALE_HUD_X(HUD_STATS_WIDTH) + HUD_STATS_X,
                                             HUD_STATS_TOP + SCALE_HUD_Y(HUD_STATS_HEIGHT)),
                                       "FEH_STA", 0, CRGBA(0, 0, 0, HUD_STATS_WINDOW_ALPHA), SWIRLS_NONE, true);
        nY = HUD_STATS_TOP + SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT) * 2;
    }

    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetScale(SCALE_HUD_X(HUD_STATS_TEXT_SCALE_X), SCALE_HUD_Y(HUD_STATS_TEXT_SCALE_Y));
    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetEdge(0);

    CFont::PrintString(nTextX, nY, TheText.Get("STAT068"));
    CSprite2d::DrawBarChart(nBarX, nY + nBarOffsetY, SCALE_HUD_X(HUD_STATS_BAR_WIDTH), SCALE_HUD_Y(HUD_STATS_BAR_HEIGHT),
                            100.0f * (CStats::GetStatValue(RESPECT_TOTAL) / STAT_CAPPED_MAX), 0, false, true,
                            CRGBA(200, 200, 200, 255), CRGBA(0, 0, 0, 0));
    nY += SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT);

    if (CWorld::Players[CWorld::PlayerInFocus].pPed->GetPedIntelligence()->GetTaskSwim())
    {
        CFont::PrintString(nTextX, nY, TheText.Get("STAT225"));
        CSprite2d::DrawBarChart(nBarX, nY + nBarOffsetY, SCALE_HUD_X(HUD_STATS_BAR_WIDTH), SCALE_HUD_Y(HUD_STATS_BAR_HEIGHT),
                                100.0f * (CStats::GetStatValue(UNDERWATER_BREATH_STAMINA) / STAT_CAPPED_MAX), 0, false, true,
                                CRGBA(200, 200, 200, 255), CRGBA(0, 0, 0, 0));
        nY += SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT);
    }
    else if (CurrentWeaponType >= WEAPONTYPE_PISTOL && CurrentWeaponType <= WEAPONTYPE_TEC9)
    {
        CFont::PrintString(nTextX, nY, TheText.Get("CURWSKL"));

        // the weapon's skill from the pistol's on: StatReactionValue holds each skill's time limit and increment
        Int32 nSkill = CWeaponInfo::GetSkillStatIndex(CurrentWeaponType) - WEAPONTYPE_PISTOL_SKILL;
        float fWeaponStatIncrement = CStats::StatReactionValue[nSkill + STAT_TIMELIMIT_PISTOL_SKILL] * CStats::StatReactionValue[nSkill + STAT_INC_PISTOL_SKILL];
        float fSkillRatio = CStats::GetStatValue(nSkill + WEAPONTYPE_PISTOL_SKILL);

        // a full skill (999, just under STAT_CAPPED_MAX) shows a full bar; otherwise the skill is rounded down to a
        // whole number of increments, a tenth of an increment early (0.001f is 1 / STAT_CAPPED_MAX). Bare, as Android's
        // WidgetVitalStats writes them
        // the PS2's (0x2AC070): an int 999, the floor kept, then scaled by the increment over 1000 (the floor's
        // argument still goes into $f12 directly here, where the PS2 moves it there: 2 instructions off)
        if (fSkillRatio > 999)
            fSkillRatio = 1.0f;
        else
        {
            fSkillRatio += CStats::StatReactionValue[nSkill + STAT_INC_PISTOL_SKILL] * 0.1f;
            fSkillRatio /= fWeaponStatIncrement;
            fSkillRatio = CMaths::Floor(fSkillRatio);
            fSkillRatio = fSkillRatio * (fWeaponStatIncrement / 1000.0f);
        }

        CSprite2d::DrawBarChart(nBarX, nY + nBarOffsetY, SCALE_HUD_X(HUD_STATS_BAR_WIDTH), SCALE_HUD_Y(HUD_STATS_BAR_HEIGHT), fSkillRatio * 100.0f, 0, false,
                                true, CRGBA(200, 200, 200, 255), CRGBA(0, 0, 0, 0));
        nY += SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT);
    }

    CFont::PrintString(nTextX, nY, TheText.Get("STAT022"));
    CSprite2d::DrawBarChart(nBarX, nY + nBarOffsetY, SCALE_HUD_X(HUD_STATS_BAR_WIDTH), SCALE_HUD_Y(HUD_STATS_BAR_HEIGHT),
                            100.0f * (CStats::GetStatValue(STAMINA) / STAT_CAPPED_MAX), 0, false, true,
                            CRGBA(200, 200, 200, 255), CRGBA(0, 0, 0, 0));
    nY += SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT);

    CFont::PrintString(nTextX, nY, TheText.Get("STAT023"));
    CSprite2d::DrawBarChart(nBarX, nY + nBarOffsetY, SCALE_HUD_X(HUD_STATS_BAR_WIDTH), SCALE_HUD_Y(HUD_STATS_BAR_HEIGHT),
                            100.0f * (CStats::GetStatValue(BODY_MUSCLE) / STAT_CAPPED_MAX), 0, false, true,
                            CRGBA(200, 200, 200, 255), CRGBA(0, 0, 0, 0));
    nY += SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT);

    CFont::PrintString(nTextX, nY, TheText.Get("STAT021"));
    CSprite2d::DrawBarChart(nBarX, nY + nBarOffsetY, SCALE_HUD_X(HUD_STATS_BAR_WIDTH), SCALE_HUD_Y(HUD_STATS_BAR_HEIGHT),
                            100.0f * (CStats::GetStatValue(FAT) / STAT_CAPPED_MAX), 0, false, true,
                            CRGBA(200, 200, 200, 255), CRGBA(0, 0, 0, 0));
    nY += SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT);

    CFont::PrintString(nTextX, nY, TheText.Get("STAT025"));
    CSprite2d::DrawBarChart(nBarX, nY + nBarOffsetY, SCALE_HUD_X(HUD_STATS_BAR_WIDTH), SCALE_HUD_Y(HUD_STATS_BAR_HEIGHT),
                            100.0f * (CStats::GetStatValue(SEX_APPEAL) / STAT_CAPPED_MAX), 0, false, true,
                            CRGBA(200, 200, 200, 255), CRGBA(0, 0, 0, 0));
    nY += SCALE_HUD_Y(HUD_STATS_LINE_HEIGHT) + SCALE_HUD_Y(HUD_STATS_DAY_GAP);

    CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetScale(SCALE_HUD_X(HUD_STATS_DAY_SCALE), SCALE_HUD_Y(HUD_STATS_DAY_SCALE));
    CFont::SetEdge(1);
    CFont::SetColor(CRGBA(200, 200, 200, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    sprintf(gString, "DAY_%d", CClock::CurrentDay);
    char *pDay = TheText.Get(gString);
    CFont::PrintString(SCALE_HUD_X(HUD_STATS_DAY_X) + HUD_STATS_X, nY, pDay);
}

// the label's name: Android has no such function
// The PS2's (0x2AC5E0): the icon is four mirrored quarters of its sprite around its centre, and its "SkipHigh" sprite
// flashes over it, on for 700 ms and off for 700 ms of the pause mode clock. Its places down the screen are scaled as the
// text's are (HUD_480_Y)
#define TRIP_SKIP_TOP (HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) - HUD_480_Y(HUD_TRIP_SKIP_ABOVE_RADAR))
#define TRIP_SKIP_CENTRE_Y (TRIP_SKIP_TOP + HUD_480_Y(HUD_TRIP_SKIP_SIZE) * 0.5f)
#define TRIP_SKIP_BOTTOM (TRIP_SKIP_TOP + HUD_480_Y(HUD_TRIP_SKIP_SIZE))
#define TRIP_SKIP_CENTRE_X (HUD_TRIP_SKIP_X + HUD_TRIP_SKIP_SIZE * 0.5f)
void drawTripSkipText()
{
    static UInt32 LastFlashTime;
    static bool8 bShowHigh = true;

    CHud::Sprites[HUD_SKIP_TRIP].Draw(CRect(HUD_TRIP_SKIP_X, TRIP_SKIP_TOP, TRIP_SKIP_CENTRE_X, TRIP_SKIP_CENTRE_Y),
                                      CRGBA(255, 255, 255, 255));
    CHud::Sprites[HUD_SKIP_TRIP].Draw(CRect(HUD_TRIP_SKIP_X + HUD_TRIP_SKIP_SIZE, TRIP_SKIP_TOP, TRIP_SKIP_CENTRE_X,
                                            TRIP_SKIP_CENTRE_Y),
                                      CRGBA(255, 255, 255, 255));
    CHud::Sprites[HUD_SKIP_TRIP].Draw(CRect(HUD_TRIP_SKIP_X, TRIP_SKIP_BOTTOM, TRIP_SKIP_CENTRE_X, TRIP_SKIP_CENTRE_Y),
                                      CRGBA(255, 255, 255, 255));
    CHud::Sprites[HUD_SKIP_TRIP].Draw(CRect(HUD_TRIP_SKIP_X + HUD_TRIP_SKIP_SIZE, TRIP_SKIP_BOTTOM, TRIP_SKIP_CENTRE_X,
                                            TRIP_SKIP_CENTRE_Y),
                                      CRGBA(255, 255, 255, 255));

    if (CTimer::m_snTimeInMillisecondsPauseMode - LastFlashTime > 700)
    {
        LastFlashTime = CTimer::m_snTimeInMillisecondsPauseMode;
        bShowHigh = !bShowHigh;
    }

    if (bShowHigh)
        CHud::Sprites[HUD_SKIP_TRIP_HIGH].Draw(CRect(90.0f, HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) - HUD_480_Y(60.0f), 106.0f,
                                                     HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) - HUD_480_Y(60.0f) +
                                                         HUD_480_Y(16.0f)),
                                               CRGBA(255, 255, 255, 255));

    CFont::SetBackground(false, false);
    CFont::SetScale(SCALE_HUD_X(HUD_SMALL_TEXT_SCALE_X), SCALE_HUD_Y(HUD_SMALL_TEXT_SCALE_Y));
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(SCREEN_WIDTH);
    CFont::SetProportional(true);
    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
    CFont::PrintString(TRIP_SKIP_CENTRE_X, TRIP_SKIP_BOTTOM - SCALE_HUD_Y(2.0f), TheText.Get("FEC_TSK"));
}

// (f58, 2026-11-16) Matches with three invented forms, accepted below (PC #2776, PC #3296): the disc's brackets (region
// cuts), the
// roll angle split (wl13b: a float local with one use is folded into it past the vector constructor, so the matrix
// reads are stored ahead of `??_H` and the fpatan comes after it) and the altimeter thumb's y written out twice
// (wl13b: cl then shares the one CMaths::Min call and works out the inlined CRect's left first). libGTASA's DWARF
// declares i as an int32 and angle ahead of verts (solo22); Android's own DrawRadar is the touch widget's.
// (fm-2776b, 2026-11-18) Still no natural form. The disc's node counts (3 ahead of the second quarter's `fmul 0.5`, 5
// in the next region) also match with the fourth quarter's halves bracketed like the others, and with every half plus
// the far edges (`(SCALE_HUD_X(RADAR_LEFT) + SCALE_HUD_X(RADAR_WIDTH) + SCALE_HUD_X(4.0f))`, the far tops) bracketed instead of the near lefts; with
// all halves bracketed these are the only two placements that fit. `(SCALE_HUD_X(RADAR_LEFT) + SCALE_HUD_X(RADAR_WIDTH)) + SCALE_HUD_X(4.0f)` and a
// bracketed `(HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM))` grow the function by 0x10. The angle as one statement (`-ATan2(...)
// - PI / 4.0f` ahead of verts, assigned after it, or `- PI / 4.0f` or a named sum in the loop) is 0x6f6 bytes and does
// the fpatan before `??_H`. An fThumbY local is 0x700, and the thumb's CRect set field by field 4 bytes longer.
void CHud::DrawRadar()
{
    if (CEntryExitManager::GetEnterState() == EE_ENTERING || CEntryExitManager::GetEnterState() == EE_CAMERA_FADE)
        return;

    // the menu's radar mode
    if (FrontEndMenuManager.m_PrefsRadarMode == RADAR_MODE_OFF)
        return;

    // flashing
    if (!((m_ItemToFlash == HUD_FLASH_RADAR && FLASH_EVERY_N_FRAME(8)) || m_ItemToFlash != HUD_FLASH_RADAR))
        return;

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

    CRadar::DrawMap();

    if (FrontEndMenuManager.m_PrefsRadarMode != RADAR_MODE_BLIPS_ONLY)
    {
        // a square round the radar, turned with the plane's roll (not the Vortex, 539)
        if (FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_PLANE &&
            FindPlayerVehicle()->GetModelIndex() != MODEL_VORTEX)
        {
            // the PS2's (0x2AC98C): CRadar::DrawRotatingRadarSprite's sums, about the radar's centre
            float angle = -CMaths::ATan2(-FindPlayerVehicle()->GetMatrix().GetRight().z,
                                         FindPlayerVehicle()->GetMatrix().GetUp().z);
            CVector2D verts[4];
            CVector2D temp(0.0f, 1.0f);
            angle -= PI / 4.0f;

            for (int32 i = 0; i < 4; i++)
            {
                verts[i].x = (SCALE_HUD_X(RADAR_LEFT) + SCALE_HUD_X(RADAR_WIDTH) * 0.5f) +
                             (SCALE_HUD_X(RADAR_WIDTH) - SCALE_HUD_X(HUD_AVIATION_RADAR_INSET)) *
                                 (CMaths::Cos(angle + i * HALFPI) * temp.x + CMaths::Sin(angle + i * HALFPI) * temp.y);
                verts[i].y = (HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT) * 0.5f) +
                             (SCALE_HUD_Y(RADAR_HEIGHT) - SCALE_HUD_Y(HUD_AVIATION_RADAR_INSET)) *
                                 (-CMaths::Sin(angle + i * HALFPI) * temp.x + CMaths::Cos(angle + i * HALFPI) * temp.y);
            }

            Sprites[HUD_AVIATION_RADAR].Draw(verts[1].x, verts[1].y, verts[0].x, verts[0].y, verts[2].x, verts[2].y,
                                             verts[3].x, verts[3].y, CRGBA(255, 255, 255, 255));
        }

        // the altimeter beside the radar, in an aircraft other than the Vortex or with the parachute: the scale runs
        // to 200, or 950 above 200
        if ((FindPlayerVehicle() &&
             (FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_PLANE ||
              FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_HELI) &&
             FindPlayerVehicle()->GetModelIndex() != MODEL_VORTEX) ||
            FindPlayerPed()->GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE)
        {
            CSprite2d::DrawRect(CRect(SCALE_HUD_X(RADAR_LEFT) - SCALE_HUD_X(HUD_ALTIMETER_LEFT), HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM),
                                      SCALE_HUD_X(RADAR_LEFT) - SCALE_HUD_X(HUD_ALTIMETER_RIGHT),
                                      HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT)),
                                CRGBA(10, 10, 10, 100));

            float fCurrentHeight = FindPlayerVehicle() ? FindPlayerVehicle()->GetPosition().z
                                                                : FindPlayerPed()->GetPosition().z;
            float fBar;
            if (fCurrentHeight > HUD_ALTIMETER_LOW_RANGE)
                fBar = SCALE_HUD_Y(RADAR_HEIGHT) * (fCurrentHeight / HUD_ALTIMETER_HIGH_RANGE);
            else
                fBar = SCALE_HUD_Y(RADAR_HEIGHT) * (fCurrentHeight / HUD_ALTIMETER_LOW_RANGE);

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

            // Accepted as the original's (PC-only, class B and P1, PC #3296, maintainer 2026-11-20; was FAKEMATCH
            // PC #2776). The thumb's y written out twice (cl shares the one Min call), no local
            CSprite2d::DrawRect(
                CRect(SCALE_HUD_X(RADAR_LEFT) - SCALE_HUD_X(HUD_ALTIMETER_THUMB_LEFT),
                      HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT) - CMaths::Min(SCALE_HUD_Y(RADAR_HEIGHT), fBar),
                      SCALE_HUD_X(RADAR_LEFT) - HUD_ALTIMETER_THUMB_RIGHT,
                      HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT) - CMaths::Min(SCALE_HUD_Y(RADAR_HEIGHT), fBar) + 2.0f),
                CRGBA(200, 200, 200, 200));
        }

        // the disc round the radar, a quarter at a time
        // Accepted as the original's (PC-only, class B and P1, PC #3296, maintainer 2026-11-20; was FAKEMATCH
        // PC #2776). The brackets round the half sizes and the first and third quarters' lefts are invented.
        // They are #615 nodes that cut the block's scheduler regions where the original's are: three more nodes ahead
        // of the second quarter's `fmul 0.5` and exactly five more in the next region (four, six or seven fail) put
        // the second and fourth quarters' CRGBA pushes where the original has them
        Sprites[HUD_RADAR_DISC].Draw(CRect((SCALE_HUD_X(RADAR_LEFT) - SCALE_HUD_X(HUD_RADAR_DISC_BORDER)),
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) - SCALE_HUD_Y(HUD_RADAR_DISC_BORDER),
                                           SCALE_HUD_X(RADAR_LEFT) + (SCALE_HUD_X(RADAR_WIDTH) * 0.5f),
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + (SCALE_HUD_Y(RADAR_HEIGHT) * 0.5f)),
                                     CRGBA(0, 0, 0, 255));
        Sprites[HUD_RADAR_DISC].Draw(CRect(SCALE_HUD_X(RADAR_LEFT) + SCALE_HUD_X(RADAR_WIDTH) + SCALE_HUD_X(HUD_RADAR_DISC_BORDER),
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) - SCALE_HUD_Y(HUD_RADAR_DISC_BORDER),
                                           SCALE_HUD_X(RADAR_LEFT) + (SCALE_HUD_X(RADAR_WIDTH) * 0.5f),
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + (SCALE_HUD_Y(RADAR_HEIGHT) * 0.5f)),
                                     CRGBA(0, 0, 0, 255));
        Sprites[HUD_RADAR_DISC].Draw(CRect((SCALE_HUD_X(RADAR_LEFT) - SCALE_HUD_X(HUD_RADAR_DISC_BORDER)),
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT) + SCALE_HUD_Y(HUD_RADAR_DISC_BORDER),
                                           SCALE_HUD_X(RADAR_LEFT) + (SCALE_HUD_X(RADAR_WIDTH) * 0.5f),
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + (SCALE_HUD_Y(RADAR_HEIGHT) * 0.5f)),
                                     CRGBA(0, 0, 0, 255));
        Sprites[HUD_RADAR_DISC].Draw(CRect(SCALE_HUD_X(RADAR_LEFT) + SCALE_HUD_X(RADAR_WIDTH) + SCALE_HUD_X(HUD_RADAR_DISC_BORDER),
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT) + SCALE_HUD_Y(HUD_RADAR_DISC_BORDER),
                                           SCALE_HUD_X(RADAR_LEFT) + SCALE_HUD_X(RADAR_WIDTH) * 0.5f,
                                           HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT) * 0.5f),
                                     CRGBA(0, 0, 0, 255));
    }

    CRadar::DrawBlips();
}

void nullsub_345()
{
}

void CHud::DrawAreaName()
{
    if (m_pZoneName)
    {
        // A new name: fade it in, or first fade out the one on screen (ZONE_FADEOUT_NEW_WAITING, which then shows
        // m_pLastZoneName, the new one). A zone name coming up fades the vehicle name out.
        if (m_pZoneName != m_pLastZoneName)
        {
            switch (m_ZoneState)
            {
            case ZONE_OFF:
                if ((!CTheScripts::bPlayerIsOffTheMap && CTheScripts::bDisplayHud) ||
                    CEntryExitManager::GetEnterState() == EE_ENTERING || CEntryExitManager::GetEnterState() == EE_CAMERA_FADE)
                {
                    m_ZoneState = ZONE_FADEIN;
                    m_ZoneNameTimer = 0;
                    m_ZoneFadeTimer = 0;
                    m_ZoneToPrint = m_pZoneName;

                    if (m_VehicleState == ZONE_ON || m_VehicleState == ZONE_FADEIN)
                        m_VehicleState = ZONE_FADEOUT;
                }
                break;
            case ZONE_ON:
                m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                m_ZoneNameTimer = 0;
                break;
            case ZONE_FADEIN:
                m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                m_ZoneNameTimer = 0;
                break;
            case ZONE_FADEOUT:
                m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                m_ZoneNameTimer = 0;
                break;
            case ZONE_FADEOUT_NEW_WAITING:
                m_ZoneNameTimer = 0;
                break;
            }

            m_pLastZoneName = m_pZoneName;
        }

        float ZoneTextAlpha = 255.0f;

        // One second to fade in, three seconds shown (m_ZoneNameTimer only runs while the name is drawn), one second to
        // fade out. The fades wait while the camera fades, a black screen hides the name, and a message or a big
        // title or wasted message on screen fades it out.
        if (m_ZoneState != ZONE_OFF)
        {
            switch (m_ZoneState)
            {
            case ZONE_FADEIN:
                if (!TheCamera.GetFading() && TheCamera.GetScreenFadeStatus() != DARK_SCREEN)
                    m_ZoneFadeTimer += CTimer::GetTimeElapsedInMilliseconds();

                if (m_ZoneFadeTimer > HUD_FADE_TIME)
                {
                    m_ZoneFadeTimer = HUD_FADE_TIME;
                    m_ZoneState = ZONE_ON;
                }

                if (TheCamera.GetScreenFadeStatus() == DARK_SCREEN)
                {
                    m_ZoneState = ZONE_FADEOUT;
                    m_ZoneFadeTimer = HUD_FADE_TIME;
                    ZoneTextAlpha = 255.0f;
                }
                else
                    ZoneTextAlpha = 255.0f * (m_ZoneFadeTimer / HUD_FADE_TIME);
                break;
            case ZONE_FADEOUT:
                if (!TheCamera.GetFading() && TheCamera.GetScreenFadeStatus() != DARK_SCREEN)
                    m_ZoneFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_ZoneFadeTimer < 0.0f)
                {
                    m_ZoneFadeTimer = 0;
                    m_ZoneState = ZONE_OFF;
                }

                if (TheCamera.GetScreenFadeStatus() == DARK_SCREEN)
                {
                    m_ZoneFadeTimer = HUD_FADE_TIME;
                    ZoneTextAlpha = 255.0f;
                }
                else
                    ZoneTextAlpha = 255.0f * (m_ZoneFadeTimer / HUD_FADE_TIME);
                break;
            case ZONE_FADEOUT_NEW_WAITING:
                m_ZoneFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_ZoneFadeTimer < 0.0f)
                {
                    m_ZoneFadeTimer = 0;
                    m_ZoneState = ZONE_FADEIN;
                    m_ZoneToPrint = m_pLastZoneName;
                }

                ZoneTextAlpha = 255.0f * (m_ZoneFadeTimer / HUD_FADE_TIME);
                break;
            case ZONE_ON:
                ZoneTextAlpha = 255.0f;
                m_ZoneFadeTimer = HUD_FADE_TIME;

                if (m_ZoneNameTimer > HUD_NAME_SHOW_TIME)
                {
                    m_ZoneState = ZONE_FADEOUT;
                    m_ZoneFadeTimer = HUD_FADE_TIME;
                }
                break;
            }

            if (!m_Message[0] && BigMessageInUse[BIG_MESSAGE_TITLE] == 0.0f &&
                BigMessageInUse[BIG_MESSAGE_WASTED] == 0.0f)
            {
                m_ZoneNameTimer += CTimer::GetTimeElapsedInMilliseconds();

                CFont::SetProportional(true);
                CFont::SetBackground(false, false);
                CFont::SetScaleLang(SCALE_HUD_X(HUD_ZONE_NAME_SCALE_X), SCALE_HUD_Y(HUD_ZONE_NAME_SCALE_Y));
                CFont::SetEdge(2);
                CFont::SetOrientation(FO_RIGHT);
                CFont::SetRightJustifyWrap(SCALE_HUD_X(HUD_ZONE_NAME_WRAP));
                CFont::SetDropColor(CRGBA(0, 0, 0, ZoneTextAlpha));
                CFont::SetFontStyle(FO_FONT_STYLE_BANK);

                if (CGangWars::bGangWarsActive && CPopCycle::m_pCurrZoneInfo && CPopCycle::m_pCurrZoneInfo->RadarRed &&
                    CPopCycle::m_pCurrZoneInfo->RadarGreen && CPopCycle::m_pCurrZoneInfo->RadarBlue)
                    CFont::SetColor(CRGBA(CPopCycle::m_pCurrZoneInfo->RadarRed, CPopCycle::m_pCurrZoneInfo->RadarGreen,
                                          CPopCycle::m_pCurrZoneInfo->RadarBlue, ZoneTextAlpha));
                else
                    CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_LIGHTBLUE, ZoneTextAlpha));

                CFont::PrintStringFromBottom(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN),
                                             HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + SCALE_HUD_Y(RADAR_HEIGHT), m_ZoneToPrint);
                CFont::SetSlant(0.0f);
            }
            else
                m_ZoneState = ZONE_FADEOUT;
        }
    }
}

void CHud::DrawVehicleName()
{
    float VehicleNameTextAlpha;

    if (m_pVehicleName == NULL)
    {
        m_VehicleState = ZONE_OFF;
        m_VehicleNameTimer = 0;
        m_VehicleFadeTimer = 0;
        m_pLastVehicleName = NULL;
    }
    else
    {
        // a vehicle name coming up fades the zone name out
        if (m_pVehicleName != m_pLastVehicleName)
        {
            switch (m_VehicleState)
            {
            case ZONE_OFF:
                m_VehicleState = ZONE_FADEIN;
                m_VehicleNameTimer = 0;
                m_VehicleFadeTimer = 0;
                m_pVehicleNameToPrint = m_pVehicleName;

                if (m_ZoneState == ZONE_ON || m_ZoneState == ZONE_FADEIN)
                    m_ZoneState = ZONE_FADEOUT;
                break;
            case ZONE_ON:
            case ZONE_FADEIN:
            case ZONE_FADEOUT:
            case ZONE_FADEOUT_NEW_WAITING:
                m_VehicleState = ZONE_FADEOUT_NEW_WAITING;
                m_VehicleNameTimer = 0;
                break;
            }

            m_pLastVehicleName = m_pVehicleName;
        }

        if (m_VehicleState != ZONE_OFF)
        {
            switch (m_VehicleState)
            {
            case ZONE_FADEIN:
                m_VehicleFadeTimer += CTimer::GetTimeElapsedInMilliseconds();

                if (m_VehicleFadeTimer > HUD_FADE_TIME)
                {
                    m_VehicleFadeTimer = HUD_FADE_TIME;
                    m_VehicleState = ZONE_ON;
                }

                VehicleNameTextAlpha = 255.0f * (m_VehicleFadeTimer / HUD_FADE_TIME);
                break;
            case ZONE_FADEOUT:
                m_VehicleFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_VehicleFadeTimer < 0)
                {
                    m_VehicleFadeTimer = 0;
                    m_VehicleState = ZONE_OFF;
                }

                VehicleNameTextAlpha = 255.0f * (m_VehicleFadeTimer / HUD_FADE_TIME);
                break;
            case ZONE_FADEOUT_NEW_WAITING:
                m_VehicleFadeTimer -= CTimer::GetTimeElapsedInMilliseconds();

                if (m_VehicleFadeTimer < 0)
                {
                    m_VehicleFadeTimer = 0;
                    m_VehicleNameTimer = 0;
                    m_VehicleState = ZONE_FADEIN;
                    m_pVehicleNameToPrint = m_pLastVehicleName;
                }

                VehicleNameTextAlpha = 255.0f * (m_VehicleFadeTimer / HUD_FADE_TIME);
                break;
            case ZONE_ON:
                if (m_VehicleNameTimer > HUD_NAME_SHOW_TIME)
                {
                    m_VehicleState = ZONE_FADEOUT;
                    m_VehicleFadeTimer = HUD_FADE_TIME;
                }

                VehicleNameTextAlpha = 255.0f;
                break;
            }

            if (!m_Message[0])
            {
                m_VehicleNameTimer += CTimer::GetTimeElapsedInMilliseconds();

                CFont::SetProportional(true);
                CFont::SetBackground(false, false);
                CFont::SetScaleLang(HUD_MULT_X, SCALE_HUD_Y(HUD_VEHICLE_NAME_SCALE_Y));
                CFont::SetOrientation(FO_RIGHT);
                CFont::SetRightJustifyWrap(0.0f);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(2);
                CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_GREEN, VehicleNameTextAlpha));
                CFont::SetDropColor(CRGBA(0, 0, 0, VehicleNameTextAlpha));

                if (CTheScripts::bDisplayHud)
                    CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN), HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM),
                                       m_pVehicleNameToPrint);

                CFont::SetSlant(0.0f);
            }
        }
    }
}

// From the asm (PC only: Android draws its timers with a widget). cl only emits the inline copy of
// COnscreenCounterEntry::GetColourID (588820) for this function.
// Three things the code doesn't show at a glance (2026-11-13-0617): the counters' loop index is 16 bits, as the first
// loop's is (two walking pointers and a count of 4 kept apart from the index, where an int gives scaled indexing and
// `cmp edi, 4`); the entry has a reference of its own (the order of the two pointers' increments); and each key's text
// is fetched into a local first, as DrawScriptText does (the original calls CText::Get before any of PrintString's
// other arguments, where a call in the argument list has part of the x sum worked out ahead of it).
// The PS2's (0x2ADA50): its places down the screen are scaled from 480 lines, both loops share one index, the timer is
// read through a pointer and the flash timers are incremented, then read back.
void CHud::DrawMissionTimers()
{
    char string[HUD_STRING_LENGTH];
    UInt16 i;

    if (m_BigMessage[BIG_MESSAGE_5][0] && !bScriptForceDisplayWithCounters)
        return;

    if (CGarages::MessageIDString[0])
        return;

    float TimerY = GetYPosBasedOnHealth(1, GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_TIMER_Y), 12), 12);
    float CounterY =
        GetYPosBasedOnHealth(1, GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_TIMER_Y + HUD_COUNTER_SPACING), 12), 12);

    if (CWorld::Players[1].pPed)
    {
        TimerY += SCALE_HUD_Y(HUD_TIMER_PLAYER2_SHIFT);
        CounterY += SCALE_HUD_Y(HUD_TIMER_PLAYER2_SHIFT);
    }

    CFont::SetProportional(true);
    CFont::SetBackground(false, false);
    CFont::SetScale(SCALE_HUD_X(0.5f), HUD_MULT_Y);
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetWrapx(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
    CFont::SetEdge(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));

    if (CWorld::Players[1].pPed && !CUserDisplay::OnscnTimer.TimerEntry[0].Clock)
        TimerOnLastFrame = false;

    for (i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
    {
        if (!CUserDisplay::OnscnTimer.CounterEntry[i].Counter)
            CounterOnLastFrame[i] = false;
    }

    if (CUserDisplay::OnscnTimer.ClockOrCountersToDisplay == true)
    {
        COnscreenTimerEntry *pTimer = &CUserDisplay::OnscnTimer.TimerEntry[0];
        if (pTimer->Clock == true)
        {
            if (!TimerOnLastFrame)
                TimerFlashTimer = 1;

            TimerOnLastFrame = true;

            if (TimerFlashTimer != 0)
            {
                TimerFlashTimer++;
                if (TimerFlashTimer > HUD_COUNTER_FLASH_FRAMES)
                    TimerFlashTimer = 0;
            }

            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));

            if (FLASH_EVERY_N_FRAME(4) || TimerFlashTimer == 0)
            {
                AsciiToGxtChar(pTimer->ClockString, string);
                CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN), TimerY, string);

                if (pTimer->ClockTextKey[0])
                {
                    char *pString = TheText.Get(pTimer->ClockTextKey);
                    CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN) - SCALE_HUD_X(HUD_TIMER_LABEL_X), TimerY, pString);
                }
            }
        }
        else
        {
            CounterY = GetYPosBasedOnHealth(1, GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_TIMER_Y), 12), 12);

            if (CWorld::Players[1].pPed)
                CounterY += SCALE_HUD_Y(HUD_TIMER_PLAYER2_SHIFT);
        }

        for (i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
        {
            COnscreenCounterEntry &entry = CUserDisplay::OnscnTimer.CounterEntry[i];
            if (entry.Counter == true)
            {
                if (!CounterOnLastFrame[i] && entry.bFlashWhenFirstDisplayed == true)
                    CounterFlashTimer[i] = 1;

                CounterOnLastFrame[i] = true;

                if (CounterFlashTimer[i] != 0)
                {
                    CounterFlashTimer[i]++;
                    if (CounterFlashTimer[i] > HUD_COUNTER_FLASH_FRAMES)
                        CounterFlashTimer[i] = 0;
                }

                if (FLASH_EVERY_N_FRAME(4) || CounterFlashTimer[i] == 0)
                {
                    CFont::SetColor(HudColour.GetRGBA(entry.GetColourID()));

                    float y = CounterY + HUD_480_Y(HUD_COUNTER_SPACING) * i;

                    if (entry.CounterDisplayMethod != COUNTER_DISPLAY_BAR)
                    {
                        AsciiToGxtChar(entry.CounterString, string);
                        CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN), y, string);
                    }
                    else
                    {
                        Int16 value = atoi(entry.CounterString);

                        CSprite2d::DrawBarChart(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN) - SCALE_HUD_X(HUD_COUNTER_BAR_WIDTH), SCALE_HUD_Y(HUD_COUNTER_BAR_Y_OFFSET) + y,
                                                SCALE_HUD_X(HUD_COUNTER_BAR_WIDTH), SCALE_HUD_Y(HUD_COUNTER_BAR_HEIGHT), 100.0f * (value / 100.0f), 0, false, true,
                                                HudColour.GetRGBA(entry.GetColourID()),
                                                CRGBA(0, 0, 0, 0));
                    }

                    if (entry.CounterTextKey[0])
                    {
                        char *pString = TheText.Get(entry.CounterTextKey);
                        CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN) - SCALE_HUD_X(HUD_TIMER_LABEL_X), y, pString);
                    }
                }
            }
        }
    }
}


// From the asm (PC only: Android draws its help text with a widget). What closed it (ch15 and ch17, 2026-11-13):
// - fAlpha goes straight to CRGBA and to the four GetRGB calls, with no `alpha` local: cl makes the one conversion a
//   temporary of its own (`xor ebx, ebx; mov bl, al`, then the pushes of ebx). As a named local it had four
//   registers free and was kept off ebx by the zero's range, which had only ebx. The temporary is a byte that lives
//   across calls, so it has only ebx free itself and, coloured first, takes it; the zero then comes out as two
//   ranges, ebx for case ZONE_OFF and ebp from the second switch on, with `mov al, [x]; test al, al` for every flag
//   (docs/symptoms/2026-11-13-0922-a-named-byte-local-*).
// - The fade is `200.0f * (m_HelpMessageTimer * 0.001f)`, as DrawFadeState writes its own: without the brackets cl
//   folds the two constants into one 0.2f, and the original multiplies twice.
// - Accepted as the original's (PC-only brackets, class B, PC #3296, maintainer 2026-11-20; was FAKEMATCH PC #1766):
//   libGTASA's DrawHelpText is only a CWidgetHelpText call, so no column can exist here. The brackets round the bar
//   charts' `((155.0f - textBoxYOffset) * 0.6f)` leave the one more pseudo-instruction the scheduler needs in the cycle
//   of `fmul 28.0` and `push eax`, so that the GREEN arm's `faddp` comes ahead of its `push ecx` as in the original
//   (without them 3 bytes when ch17 matched it, 47 instructions from +86 under today's precompiled header; the RED arm
//   has them too, as one would write both alike). A (float) cast there does the same; brackets round the whole sum,
//   round the difference or round SCALE_HUD_Y(28.0f), the product's or the sum's terms the other way round and a
//   double 0.6 don't.
// The PS2's (0x2ADF50): the box's top is scaled from 480 lines (26.13), the fade divides by 1000, the comparison's byte
// is masked (`== false`), the widescreen drop is added, the bars' values are divided by the maximum and textBoxWidth is
// a UInt16.
void CHud::DrawHelpText()
{
    if (m_HelpMessage[0])
    {
        if (CMessages::GxtStringCompare(m_HelpMessage, m_LastHelpMessage, MAX_MESSAGE_LENGTH) == false)
        {
            switch (m_HelpMessageState)
            {
            case ZONE_OFF:
                m_HelpMessageState = ZONE_FADEIN;
                m_HelpMessageQuick = 0;
                m_HelpMessageTimer = 0;
                CMessages::GxtStringCopy(m_HelpMessageToPrint, m_HelpMessage, MAX_MESSAGE_LENGTH);
                CFont::SetOrientation(FO_LEFT);
                CFont::SetJustify(false);
                CFont::SetWrapx(SCALE_HUD_X(HUD_HELP_BOX_X) + SCALE_HUD_X(HUD_HELP_BOX_WIDTH) - SCALE_HUD_X(HUD_HELP_BOX_MARGIN));
                CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
                CFont::SetBackground(true, true);
                CFont::SetDropShadowPosition(0);
                CHud__HelpMessageDisplayTime =
                    CFont::GetNumberLines(SCALE_HUD_X(HUD_HELP_BOX_X), HUD_480_Y(HUD_HELP_BOX_Y), m_HelpMessageToPrint) + HUD_HELP_EXTRA_SECONDS;
                CFont::SetWrapx(DEFAULT_SCREEN_WIDTH);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_DISPLAY_INFO, 0.0f, 1.0f);
                break;
            case ZONE_ON:
                m_HelpMessageState = ZONE_FADEOUT_NEW_WAITING;
                m_HelpMessageQuick = HUD_TIMER_RESTART;
                break;
            case ZONE_FADEIN:
                m_HelpMessageState = ZONE_FADEOUT_NEW_WAITING;
                m_HelpMessageQuick = HUD_TIMER_RESTART;
                break;
            case ZONE_FADEOUT:
                m_HelpMessageState = ZONE_FADEOUT_NEW_WAITING;
                m_HelpMessageQuick = HUD_TIMER_RESTART;
                break;
            case ZONE_FADEOUT_NEW_WAITING:
                m_HelpMessageState = ZONE_FADEOUT_NEW_WAITING;
                m_HelpMessageQuick = HUD_TIMER_RESTART;
                break;
            }

            CMessages::GxtStringCopy(m_LastHelpMessage, m_HelpMessage, MAX_MESSAGE_LENGTH);
        }

        float fAlpha = HUD_HELP_ALPHA;

        if (m_HelpMessageState == ZONE_OFF)
            return;

        switch (m_HelpMessageState)
        {
        case ZONE_FADEIN:
            if (!TheCamera.m_WideScreenOn)
            {
                m_HelpMessageTimer += 2 * CTimer::GetTimeElapsedInMilliseconds();
                if (m_HelpMessageTimer > 0.0f)
                {
                    m_HelpMessageTimer = 0;
                    m_HelpMessageState = ZONE_ON;
                }
                fAlpha = HUD_HELP_ALPHA * (m_HelpMessageTimer / 1000.0f);
            }
            break;
        case ZONE_FADEOUT:
            m_HelpMessageTimer -= 2 * CTimer::GetTimeElapsedInMilliseconds();
            if (m_HelpMessageTimer < 0.0f || TheCamera.m_WideScreenOn)
            {
                m_HelpMessageTimer = 0;
                m_HelpMessageState = ZONE_OFF;
            }
            fAlpha = HUD_HELP_ALPHA * (m_HelpMessageTimer / 1000.0f);
            break;
        case ZONE_FADEOUT_NEW_WAITING:
            m_HelpMessageTimer -= 2 * CTimer::GetTimeElapsedInMilliseconds();
            if (m_HelpMessageTimer < 0.0f)
            {
                m_HelpMessageTimer = 0;
                m_HelpMessageState = ZONE_FADEIN;
                CMessages::GxtStringCopy(m_HelpMessageToPrint, m_LastHelpMessage, MAX_MESSAGE_LENGTH);
            }
            fAlpha = HUD_HELP_ALPHA * (m_HelpMessageTimer / 1000.0f);
            break;
        case ZONE_ON:
            fAlpha = HUD_HELP_ALPHA;
            m_HelpMessageTimer = HUD_HELP_FADE_TIME;
            if (!CHud__HelpMessagePermanence)
            {
                if (m_HelpMessageQuick > CHud__HelpMessageDisplayTime * 1000.0f ||
                    (CHud__HelpMessageSound && m_HelpMessageQuick > HUD_HELP_QUICK_TIME))
                {
                    m_HelpMessageState = ZONE_FADEOUT;
                    m_HelpMessageTimer = HUD_HELP_FADE_TIME;
                }
            }
            break;
        }

        if (CCutsceneMgr::IsCutsceneRunning())
            return;

        m_HelpMessageQuick += CTimer::GetTimeElapsedInMilliseconds();
        CFont::SetAlphaFade(fAlpha);
        CFont::SetProportional(true);
        CFont::SetScaleLang(SCALE_HUD_X(HUD_HELP_SCALE_X), HUD_480_Y(HUD_HELP_SCALE_Y));

        if (!statid)
        {
            if (!m_BigMessage[BIG_MESSAGE_COMPLETE][0] && !m_BigMessage[BIG_MESSAGE_5][0] &&
                !CGarages::MessageIDString[0])
            {
                CFont::SetOrientation(FO_LEFT);
                CFont::SetJustify(false);
                if (SCALE_HUD_X(textBoxWidth) != SCALE_HUD_X(HUD_HELP_BOX_WIDTH))
                    CFont::SetWrapx(SCALE_HUD_X(HUD_HELP_BOX_X) + SCALE_HUD_X(textBoxWidth) - SCALE_HUD_X(HUD_HELP_BOX_MARGIN));
                else
                    CFont::SetWrapx(SCALE_HUD_X(HUD_HELP_BOX_X) + SCALE_HUD_X(HUD_HELP_BOX_WIDTH) - SCALE_HUD_X(HUD_HELP_BOX_MARGIN));
                CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
                CFont::SetBackground(true, true);
                CFont::SetDropShadowPosition(0);
                CFont::SetBackgroundColor(CRGBA(0, 0, 0, fAlpha));
                CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));

                uint8 nWideScreenOffset = 0;
                if (TheCamera.m_WideScreenOn && !FrontEndMenuManager.m_PrefsUseWideScreen)
                    nWideScreenOffset += HUD_HELP_WIDESCREEN_DROP;

                // 150 is HUD_HELP_BOX_Y_OFFSET, written as an int: the original adds it to the byte offset before the
                // float
                CFont::PrintString(SCALE_HUD_X(HUD_HELP_BOX_X),
                                   HUD_480_Y(HUD_HELP_BOX_Y) + SCALE_HUD_Y((150 + nWideScreenOffset - textBoxYOffset) * HUD_HELP_BOX_OFFSET_SCALE),
                                   m_HelpMessageToPrint);
                CFont::SetWrapx(DEFAULT_SCREEN_WIDTH);
            }
        }
        else if (!TheCamera.m_WideScreenOn)
        {
            // the stat's name key, its number in three digits
            if (statid < 10)
                sprintf(gString, "STAT00%d", statid);
            else if (statid < 100)
                sprintf(gString, "STAT0%d", statid);
            else
                sprintf(gString, "STAT%d", statid);

            CFont::SetOrientation(FO_LEFT);
            CFont::SetJustify(false);
            CFont::SetWrapx(DEFAULT_SCREEN_WIDTH);
            CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
            CFont::SetBackground(true, true);
            CFont::SetDropShadowPosition(0);

            CFont::SetBackgroundColor(CRGBA(0, 0, 0, fAlpha));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));

            float fTextWidth = SCALE_HUD_X(HUD_HELP_BOX_X) + CFont::GetStringWidth(TheText.Get(gString), true, false) + SCALE_HUD_X(HUD_STAT_NAME_GAP);
            CFont::SetWrapx(fTextWidth + SCALE_HUD_X(HUD_STAT_WRAP));
            CFont::PrintString(SCALE_HUD_X(HUD_HELP_BOX_X), HUD_480_Y(HUD_HELP_BOX_Y) + SCALE_HUD_Y((HUD_HELP_BOX_Y_OFFSET - textBoxYOffset) * HUD_HELP_BOX_OFFSET_SCALE),
                               TheText.Get(gString));
            AsciiToGxtChar("+", gGxtString);

            float fValue;
            if (statid != GANG_MEMBER_COUNT)
                fValue = CStats::GetStatValue(statid);
            else
                fValue = CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup]
                             .GetGroupMembership()
                             ->CountMembersExcludingLeader();

            if (m_HelpMessageToPrint[0] == gGxtString[0])
                CSprite2d::DrawBarChart(fTextWidth, ((HUD_STAT_BAR_Y - textBoxYOffset) * HUD_HELP_BOX_OFFSET_SCALE) + HUD_480_Y(HUD_HELP_BOX_Y), SCALE_HUD_X(HUD_STAT_BAR_WIDTH),
                                        SCALE_HUD_Y(HUD_STAT_BAR_HEIGHT), CMaths::Max(fValue / nStatMaxValue * 100.0f, 2.0f),
                                        CMaths::Max(fStatValue / nStatMaxValue * 100.0f, 3.0f), false, false,
                                        HudColour.GetRGB(HUD_COLOUR_WHITE, fAlpha), HudColour.GetRGB(HUD_COLOUR_GREEN, fAlpha));
            else
                CSprite2d::DrawBarChart(fTextWidth, ((HUD_STAT_BAR_Y - textBoxYOffset) * HUD_HELP_BOX_OFFSET_SCALE) + HUD_480_Y(HUD_HELP_BOX_Y), SCALE_HUD_X(HUD_STAT_BAR_WIDTH),
                                        SCALE_HUD_Y(HUD_STAT_BAR_HEIGHT), CMaths::Max(fValue / nStatMaxValue * 100.0f, 2.0f),
                                        CMaths::Max(fStatValue / nStatMaxValue * 100.0f, 3.0f), false, false,
                                        HudColour.GetRGB(HUD_COLOUR_WHITE, fAlpha), HudColour.GetRGB(HUD_COLOUR_RED, fAlpha));

            CFont::PrintString(fTextWidth + SCALE_HUD_X(HUD_STAT_TEXT_X), HUD_480_Y(HUD_HELP_BOX_Y) + SCALE_HUD_Y((HUD_HELP_BOX_Y_OFFSET - textBoxYOffset) * HUD_HELP_BOX_OFFSET_SCALE),
                               m_HelpMessageToPrint);
            CFont::SetWrapx(DEFAULT_SCREEN_WIDTH);
        }

        CFont::SetAlphaFade(255.0f);
    }
    else
        m_HelpMessageState = ZONE_OFF;
}

void CHud::DrawScriptText(Bool8 bBeforeFade)
{
    char TempString[MAX_MESSAGE_LENGTH];

    CTheScripts::DrawScriptSpritesAndRectangles(bBeforeFade);

    for (uint16 loop = 0; loop < NUM_INTRO_TEXT_LINES; loop++)
    {
        if (CTheScripts::IntroTextLines[loop].ScriptTextLabel[0])
        {
            if (CTheScripts::IntroTextLines[loop].ScriptTextBeforeFade == bBeforeFade)
            {
                CFont::SetScale(CTheScripts::IntroTextLines[loop].ScriptTextXScale *
                                    HUD_MULT_X,
                                CTheScripts::IntroTextLines[loop].ScriptTextYScale *
                                    HUD_MULT_Y * 0.5f);
                CFont::SetColor(CTheScripts::IntroTextLines[loop].ScriptTextColor);

                CFont::SetJustify(CTheScripts::IntroTextLines[loop].ScriptTextJustify);

                if (CTheScripts::IntroTextLines[loop].ScriptTextRightJustify)
                    CFont::SetOrientation(FO_RIGHT);
                else if (CTheScripts::IntroTextLines[loop].ScriptTextCentre)
                    CFont::SetOrientation(FO_CENTRE);
                else
                    CFont::SetOrientation(FO_LEFT);

                CFont::SetWrapx(CTheScripts::IntroTextLines[loop].ScriptTextWrapX *
                                HUD_MULT_X);
                CFont::SetCentreSize(CTheScripts::IntroTextLines[loop].ScriptTextCentreSize *
                                     HUD_MULT_X);
                CFont::SetBackground(CTheScripts::IntroTextLines[loop].ScriptTextBackgrnd, false);
                CFont::SetBackgroundColor(CTheScripts::IntroTextLines[loop].ScriptTextBackgrndColor);
                CFont::SetProportional(CTheScripts::IntroTextLines[loop].ScriptTextProportional);
                CFont::SetDropColor(CTheScripts::IntroTextLines[loop].ScriptTextDropShadowColour);

                if (CTheScripts::IntroTextLines[loop].ScriptTextEdge)
                    CFont::SetEdge(CTheScripts::IntroTextLines[loop].ScriptTextEdge);
                else
                    CFont::SetDropShadowPosition(CTheScripts::IntroTextLines[loop].ScriptTextDropShadow);

                CFont::SetFontStyle(CTheScripts::IntroTextLines[loop].ScriptTextFontStyle);

                char *pString = TheText.Get(CTheScripts::IntroTextLines[loop].ScriptTextLabel);

                CMessages::InsertNumberInString(pString, CTheScripts::IntroTextLines[loop].NumberToInsert1,
                                                CTheScripts::IntroTextLines[loop].NumberToInsert2, -1, -1, -1, -1,
                                                TempString);
                // no InsertPlayerControlKeysInString on the PS2 (0x2AEE0C)

                CFont::PrintString(
                    DEFAULT_SCREEN_WIDTH - (DEFAULT_HUD_WIDTH - CTheScripts::IntroTextLines[loop].ScriptTextAtX) *
                                               HUD_MULT_X,
                    DEFAULT_SCREEN_HEIGHT - (DEFAULT_HUD_HEIGHT - CTheScripts::IntroTextLines[loop].ScriptTextAtY) *
                                                HUD_MULT_Y,
                    TempString);

                CFont::SetEdge(0);
            }
        }
    }
}

// The message's width and centre are scaled as Android's source writes them, with no brackets round the product. The
// scheduler issues two instructions a cycle and a bracket's pseudo-instruction takes one of the two places, so a
// bracket pair more or less moves the integer instructions around it by one place (the `sched cycle` lines of
// tools/logging-cl.py show it): that was the 43 bytes this was off by, with SCALE_HUD_X/SCALE_HUD_Y at each of the three sites.
void CHud::DrawSubtitles()
{
    if (m_Message[0] && (!m_BigMessage[BIG_MESSAGE_WASTED][0] || CGameLogic::IsCoopGameGoingOn()))
    {
        if (m_VehicleState != ZONE_OFF)
            m_VehicleState = ZONE_FADEOUT;
        if (m_ZoneState != ZONE_OFF)
            m_ZoneState = ZONE_FADEOUT;

        CFont::SetBackground(false, false);
        CFont::SetBackgroundColor(CRGBA(0, 0, 0, 128));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetProportional(true);
        CFont::SetDropShadowPosition(0);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetColor(CRGBA(225, 225, 225, 255));
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        static bool8 AreWeInCutScene = false;

        if (TheCamera.m_WideScreenOn)
        {
            AreWeInCutScene = true;

            if (FrontEndMenuManager.m_PrefsShowSubtitles || !CCutsceneMgr::IsCutsceneRunning())
            {
                CFont::SetCentreSize(HUD_RIGHT_X(HUD_SUBTITLE_CUTSCENE_MARGIN));
                // the scale spelled out as Android's hud.cpp writes every screen scale (it has no SCALE_HUD_X/SCALE_HUD_Y):
                // the macros' outer brackets would each add a scheduler node here (PC #2268)
                CFont::SetScale(HUD_SUBTITLE_SCALE_X * HUD_MULT_X,
                                HUD_SUBTITLE_CUTSCENE_SCALE_Y * HUD_MULT_Y);
                CFont::PrintString(DEFAULT_SCREEN_WIDTH / 2, HUD_BOTTOM_Y(HUD_SUBTITLE_CUTSCENE_Y), m_Message);
            }
        }
        else
        {
            if (AreWeInCutScene)
                m_Message[0] = 0;

            AreWeInCutScene = false;

            CFont::SetScaleLang(SCALE_HUD_X(HUD_SUBTITLE_SCALE_X), SCALE_HUD_Y(HUD_SUBTITLE_SCALE_Y));

            if (CTheScripts::bUseMessageFormatting)
            {
                CFont::SetCentreSize(CTheScripts::MessageWidth * HUD_MULT_X);
                CFont::PrintString(CTheScripts::MessageCentre * HUD_MULT_X,
                                   HUD_BOTTOM_Y(HUD_SUBTITLE_Y) - SCALE_HUD_Y(2.0f), m_Message);
            }
            else if (bDrawingVitalStats)
            {
                CFont::SetScaleLang(SCALE_HUD_X(HUD_SUBTITLE_SCALE_X) * HUD_SUBTITLE_VITAL_STATS_SCALE, SCALE_HUD_Y(HUD_SUBTITLE_SCALE_Y));
                CFont::SetCentreSize(
                    (HUD_RIGHT_X(HUD_SUBTITLE_RIGHT_MARGIN) - SCALE_HUD_X(HUD_SUBTITLE_PADDING) - (SCALE_HUD_X(HUD_SUBTITLE_LEFT) + SCALE_HUD_X(HUD_SUBTITLE_PADDING))) * HUD_SUBTITLE_VITAL_STATS_SCALE);
                // Accepted as the original's (PC-only brackets, class B, PC #3296, maintainer 2026-11-20;
                // was FAKEMATCH PC #1766): libGTASA's DrawSubtitles has no vital stats branch, so no
                // column can exist here. The brackets round the other branch's x keep its sum ahead of
                // SCALE_HUD_X(HUD_SUBTITLE_VITAL_STATS_SHIFT), as the original adds them; without them cl adds the 40 first
                // and shares the last fadd with the other branch
                CFont::PrintString(
                    ((HUD_RIGHT_X(HUD_SUBTITLE_RIGHT_MARGIN) - SCALE_HUD_X(HUD_SUBTITLE_PADDING) - (SCALE_HUD_X(HUD_SUBTITLE_LEFT) + SCALE_HUD_X(HUD_SUBTITLE_PADDING))) * 0.5f +
                        (SCALE_HUD_X(HUD_SUBTITLE_LEFT) + SCALE_HUD_X(HUD_SUBTITLE_PADDING))) +
                        SCALE_HUD_X(HUD_SUBTITLE_VITAL_STATS_SHIFT),
                    HUD_BOTTOM_Y(HUD_SUBTITLE_Y) - SCALE_HUD_Y(2.0f), m_Message);
            }
            else
            {
                CFont::SetCentreSize(HUD_RIGHT_X(HUD_SUBTITLE_RIGHT_MARGIN) - SCALE_HUD_X(HUD_SUBTITLE_PADDING) -
                                     (SCALE_HUD_X(HUD_SUBTITLE_LEFT) + SCALE_HUD_X(HUD_SUBTITLE_PADDING)));
                CFont::PrintString(
                    (HUD_RIGHT_X(HUD_SUBTITLE_RIGHT_MARGIN) - SCALE_HUD_X(HUD_SUBTITLE_PADDING) - (SCALE_HUD_X(HUD_SUBTITLE_LEFT) + SCALE_HUD_X(HUD_SUBTITLE_PADDING))) * 0.5f +
                        (SCALE_HUD_X(HUD_SUBTITLE_LEFT) + SCALE_HUD_X(HUD_SUBTITLE_PADDING)),
                    HUD_BOTTOM_Y(HUD_SUBTITLE_Y) - SCALE_HUD_Y(2.0f), m_Message);
            }
        }

        CFont::SetDropShadowPosition(0);
    }
}

void CHud::DrawSuccessFailedMessage()
{
    static float complete_y_position = HUD_CENTER_Y(HUD_COMPLETE_Y);

    // BigMessageInUse is 0 until the message starts, then counts frames: the message fades in while BigMessageX
    // runs to the right edge, stays 120 frames, then fades out and clears itself
    if (m_BigMessage[BIG_MESSAGE_COMPLETE][0])
    {
        // `!`: the PS2 loads the value first (0x2AF12C)
        if (!BigMessageInUse[BIG_MESSAGE_COMPLETE])
        {
            BigMessageX[BIG_MESSAGE_COMPLETE] = -HUD_BIG_MESSAGE_START_X;
            BigMessageInUse[BIG_MESSAGE_COMPLETE] = 1.0f;
            BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 0.0f;

            if (m_BigMessage[BIG_MESSAGE_4][0] || m_BigMessage[BIG_MESSAGE_6][0])
                complete_y_position = HUD_CENTER_Y(HUD_COMPLETE_Y) + SCALE_HUD_Y(HUD_COMPLETE_LOWER);
            else if (!m_BigMessage[BIG_MESSAGE_WASTED][0] &&
                     CFont::GetNumberLines(DEFAULT_SCREEN_WIDTH / 2, HUD_CENTER_Y(HUD_COMPLETE_Y),
                                           m_BigMessage[BIG_MESSAGE_COMPLETE]) > 1)
                complete_y_position = HUD_CENTER_Y(HUD_COMPLETE_Y) - SCALE_HUD_Y(HUD_COMPLETE_HIGHER);
            else
                complete_y_position = HUD_CENTER_Y(HUD_COMPLETE_Y);
        }
        else
        {
            CFont::SetBackground(false, false);
            CFont::SetScale(SCALE_HUD_X(HUD_COMPLETE_SCALE_X), SCALE_HUD_Y(HUD_COMPLETE_SCALE_Y));
            CFont::SetProportional(true);
            CFont::SetJustify(false);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetCentreSize(SCALE_HUD_X(HUD_COMPLETE_CENTRE_SIZE));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_COMPLETE]));
            // the PS2 copies the colour once more (0x2AF2EC)
            CFont::SetColor(CRGBA(HudColour.GetRGB(HUD_COLOUR_YELLOW, BigMessageAlpha[BIG_MESSAGE_COMPLETE])));

            if (BigMessageX[BIG_MESSAGE_COMPLETE] < SCREEN_WIDTH - HUD_BIG_MESSAGE_END_MARGIN)
            {
                BigMessageX[BIG_MESSAGE_COMPLETE] += CTimer::GetTimeElapsedInMilliseconds() * HUD_BIG_MESSAGE_SPEED;
                BigMessageAlpha[BIG_MESSAGE_COMPLETE] += CTimer::GetTimeElapsedInMilliseconds() * HUD_COMPLETE_FADE_RATE;

                if (BigMessageAlpha[BIG_MESSAGE_COMPLETE] > 255.0f)
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 255.0f;
            }
            else
            {
                BigMessageInUse[BIG_MESSAGE_COMPLETE] += CTimer::ms_fTimeStep;

                if (BigMessageInUse[BIG_MESSAGE_COMPLETE] >= HUD_BIG_MESSAGE_SHOW_FRAMES)
                {
                    BigMessageInUse[BIG_MESSAGE_COMPLETE] = HUD_BIG_MESSAGE_SHOW_FRAMES;
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] -= CTimer::GetTimeElapsedInMilliseconds() * HUD_COMPLETE_FADE_RATE;
                }

                if (BigMessageAlpha[BIG_MESSAGE_COMPLETE] <= 0.0f)
                {
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 0.0f;
                    m_BigMessage[BIG_MESSAGE_COMPLETE][0] = 0;
                }
            }

            CFont::PrintString(DEFAULT_SCREEN_WIDTH / 2, complete_y_position, m_BigMessage[BIG_MESSAGE_COMPLETE]);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_COMPLETE] = 0.0f;
}

void CHud::DrawBustedWastedMessage()
{
    if (m_BigMessage[BIG_MESSAGE_WASTED][0])
    {
        static float wasted_y_position = HUD_CENTER_Y(HUD_WASTED_Y);

        if (BigMessageInUse[BIG_MESSAGE_WASTED] == 0.0f)
        {
            BigMessageInUse[BIG_MESSAGE_WASTED] = 1.0f;
            BigMessageAlpha[BIG_MESSAGE_WASTED] = 0.0f;

            if (m_VehicleState != ZONE_OFF)
                m_VehicleState = ZONE_OFF;
            if (m_ZoneState != ZONE_OFF)
                m_ZoneState = ZONE_OFF;

            // the original tests the mission-complete message and does the same either way
            if (m_BigMessage[BIG_MESSAGE_COMPLETE][0])
                wasted_y_position = HUD_CENTER_Y(HUD_WASTED_Y);
            else
                wasted_y_position = HUD_CENTER_Y(HUD_WASTED_Y);
        }
        else
        {
            BigMessageAlpha[BIG_MESSAGE_WASTED] += CTimer::GetTimeElapsedInMilliseconds() * HUD_WASTED_FADE_RATE;
            if (BigMessageAlpha[BIG_MESSAGE_WASTED] > 255.0f)
                BigMessageAlpha[BIG_MESSAGE_WASTED] = 255.0f;

            CFont::SetBackground(false, false);
            CFont::SetScale(SCALE_HUD_X(HUD_WASTED_SCALE_X), SCALE_HUD_Y(HUD_WASTED_SCALE_Y));
            CFont::SetProportional(true);
            CFont::SetJustify(false);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetFontStyle(FO_FONT_STYLE_BANK);
            CFont::SetEdge(3);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_WASTED]));
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_WHITE, BigMessageAlpha[BIG_MESSAGE_WASTED]));

            CFont::PrintStringFromBottom(SCREEN_WIDTH / 2, wasted_y_position, m_BigMessage[BIG_MESSAGE_WASTED]);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_WASTED] = 0.0f;
}

void CHud::Draw()
{
    // no replay test on the PS2, and a return for each test (0x2B009C)
    if (CWeapon::ms_bTakePhoto)
        return;
    if (FrontEndMenuManager.m_bActivateMenuNextFrame)
        return;
    if (gbCineyCamProcessedOnFrame == CTimer::m_FrameCounter)
        return;

    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    // no alpha test function on the PS2 (0x2B0154)

    if (!TheCamera.m_WideScreenOn)
    {
        DrawCrossHairs();

        if (FrontEndMenuManager.m_PrefsDisplayHud && CTheScripts::bDisplayHud)
        {
            DrawPlayerInfo();
            DrawWanted();
        }

        nullsub_344();  // the PS2 calls it here (0x2B01AC)

        if (!bScriptDontDisplayVehicleName)
            DrawVehicleName();

        DrawMissionTimers();
    }

    // the PS2 shows the trip skip without its help message (0x2B0270)
    if (!bScriptDontDisplayRadar && !TheCamera.m_WideScreenOn)
    {
        if (CPad::GetPad(0)->GetDisplayVitalStats(FindPlayerPed()))
        {
            if (!FindPlayerVehicle())
                bDrawingVitalStats = true;
            else
                bDrawingVitalStats = false;
        }
        else
            bDrawingVitalStats = false;

        if (bDrawingVitalStats)
            DrawVitalStats();
        else
            DrawRadar();

        if (CGameLogic::SkipCanBeActivated() && !bDrawingVitalStats)
            drawTripSkipText();
    }

    if (m_Wants_To_Draw_3dMarkers == true && !TheCamera.m_WideScreenOn)
        CRadar::Draw3dMarkers();

    if (CTimer::m_UserPause)
        return;

    if (!m_BigMessage[BIG_MESSAGE_COMPLETE][0])
    {
        if (CMenuSystem::NumMenusInUse())
            CMenuSystem::Process(FRONTEND_NONE);

        DrawScriptText(true);
    }

    if (CTheScripts::bDrawSubtitlesBeforeFade)
        DrawSubtitles();

    DrawHelpText();
    DrawOddJobMessage(true);
    DrawSuccessFailedMessage();
    DrawBustedWastedMessage();
}

void CHud::DrawOddJobMessage(Bool8 bBeforeFade)
{
    if (bBeforeFade == CTheScripts::bDrawOddJobTitleBeforeFade)
    {
        if (!m_BigMessage[BIG_MESSAGE_TITLE][0] && m_BigMessage[BIG_MESSAGE_5][0])
        {
            CFont::SetBackground(false, false);
            CFont::SetJustify(false);
            CFont::SetScaleLang(SCALE_HUD_X(HUD_ODDJOB_SCALE_X), SCALE_HUD_Y(HUD_ODDJOB_SCALE_Y));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(SCALE_HUD_X(HUD_ODDJOB_5_CENTRE_SIZE));
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
            CFont::PrintStringFromBottom(DEFAULT_SCREEN_WIDTH / 2, SCALE_HUD_Y(HUD_ODDJOB_5_Y), m_BigMessage[BIG_MESSAGE_5]);
        }
    }

    if (bBeforeFade)
    {
        if (m_BigMessage[BIG_MESSAGE_7][0])
        {
            CFont::SetBackground(false, false);
            CFont::SetJustify(false);
            CFont::SetScaleLang(HUD_MULT_X, SCALE_HUD_Y(HUD_ODDJOB_7_SCALE_Y));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(SCALE_HUD_X(HUD_ODDJOB_CENTRE_SIZE));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
            CFont::PrintString(DEFAULT_SCREEN_WIDTH / 2, SCALE_HUD_Y(HUD_ODDJOB_7_Y), m_BigMessage[BIG_MESSAGE_7]);
        }

        if (m_BigMessage[BIG_MESSAGE_4][0])
        {
            CFont::SetBackground(false, false);
            CFont::SetJustify(false);
            CFont::SetScaleLang(SCALE_HUD_X(HUD_ODDJOB_SCALE_X), SCALE_HUD_Y(HUD_ODDJOB_SCALE_Y));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(SCALE_HUD_X(HUD_ODDJOB_CENTRE_SIZE));
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
            CFont::PrintString(DEFAULT_SCREEN_WIDTH / 2, SCALE_HUD_Y(HUD_ODDJOB_4_Y), m_BigMessage[BIG_MESSAGE_4]);
        }

        if (OddJob2OffTimer > 0.0f)
            OddJob2OffTimer -= CTimer::GetTimeElapsedInMilliseconds();

        if (m_BigMessage[BIG_MESSAGE_6][0] && OddJob2OffTimer <= 0.0f)
        {
            // the message slides in from the right, stays, slides out to the left and then rests (OddJob2On counts the
            // four steps); each frame it moves a sixth of the way in, or a fifth of the way out, as Android writes them
            switch (OddJob2On)
            {
            case 0:
                OddJob2XOffset = HUD_ODDJOB_SLIDE_OFFSET;
                OddJob2On = 1;
                break;
            case 1:
                if (OddJob2XOffset > 2.0f)
                {
                    float MoveAmount = OddJob2XOffset / 6.0f;
                    if (MoveAmount > HUD_ODDJOB_SLIDE_IN_STEP)
                        MoveAmount = HUD_ODDJOB_SLIDE_IN_STEP;
                    OddJob2XOffset -= MoveAmount;
                }
                else
                {
                    OddJob2On = 2;
                    OddJob2Timer = 0;
                }
                break;
            case 2:
                OddJob2Timer += CTimer::GetTimeElapsedInMilliseconds();

                if (OddJob2Timer > HUD_ODDJOB_STAY_TIME)
                    OddJob2On = 3;
                break;
            case 3:
            {
                float MoveAmount = OddJob2XOffset / 5.0f;
                if (MoveAmount < HUD_ODDJOB_SLIDE_OUT_STEP)
                    MoveAmount = HUD_ODDJOB_SLIDE_OUT_STEP;
                OddJob2XOffset -= MoveAmount;

                if (OddJob2XOffset < -HUD_ODDJOB_SLIDE_OFFSET)
                {
                    OddJob2On = 0;
                    OddJob2OffTimer = HUD_ODDJOB_REST_TIME;
                }
                break;
            }
            }

            if (!m_BigMessage[BIG_MESSAGE_TITLE][0])
            {
                CFont::SetBackground(false, false);
                CFont::SetScaleLang(SCALE_HUD_X(HUD_ODDJOB_SCALE_X), SCALE_HUD_Y(HUD_ODDJOB_SCALE_Y));
                CFont::SetOrientation(FO_CENTRE);
                CFont::SetProportional(true);
                CFont::SetCentreSize(SCALE_HUD_X(HUD_ODDJOB_CENTRE_SIZE));

                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(2);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));

                CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
                CFont::PrintString(DEFAULT_SCREEN_WIDTH / 2, SCALE_HUD_Y(HUD_ODDJOB_6_Y), m_BigMessage[BIG_MESSAGE_6]);
            }
        }
    }
}

void CHud::DrawMissionTitle()
{
    if (m_BigMessage[BIG_MESSAGE_TITLE][0])
    {
        if (BigMessageInUse[BIG_MESSAGE_TITLE] == 0.0f)
        {
            BigMessageX[BIG_MESSAGE_TITLE] = -HUD_BIG_MESSAGE_START_X;
            BigMessageInUse[BIG_MESSAGE_TITLE] = 1.0f;

            m_ZoneState = ZONE_OFF;
            m_ZoneFadeTimer = 0;

            SetHelpMessage(NULL, true, false, false);
        }
        else
        {
            CFont::SetBackground(false, false);

            CFont::SetProportional(true);

            CFont::SetRightJustifyWrap(0.0f);
            CFont::SetOrientation(FO_RIGHT);
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);

            CFont::SetScale(HUD_MULT_X, SCALE_HUD_Y(HUD_TITLE_SCALE_Y));

            if (BigMessageX[BIG_MESSAGE_TITLE] < SCREEN_WIDTH - HUD_BIG_MESSAGE_END_MARGIN)
            {
                BigMessageX[BIG_MESSAGE_TITLE] += HUD_BIG_MESSAGE_SPEED * CTimer::GetTimeElapsedInMilliseconds();
                BigMessageAlpha[BIG_MESSAGE_TITLE] = 255.0f;
            }
            else
            {
                BigMessageInUse[BIG_MESSAGE_TITLE] += CTimer::ms_fTimeStep;

                if (BigMessageInUse[BIG_MESSAGE_TITLE] >= HUD_BIG_MESSAGE_SHOW_FRAMES)
                {
                    BigMessageInUse[BIG_MESSAGE_TITLE] = HUD_BIG_MESSAGE_SHOW_FRAMES;
                    BigMessageAlpha[BIG_MESSAGE_TITLE] -= CTimer::GetTimeElapsedInMilliseconds();
                }

                if (BigMessageAlpha[BIG_MESSAGE_TITLE] <= 0.0f)
                {
                    BigMessageAlpha[BIG_MESSAGE_TITLE] = 0.0f;
                    m_BigMessage[BIG_MESSAGE_TITLE][0] = 0;
                    BigMessageInUse[BIG_MESSAGE_TITLE] = 0.0f;
                }
            }

            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_TITLE]));

            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, BigMessageAlpha[BIG_MESSAGE_TITLE]));

            CFont::PrintStringFromBottom(HUD_RIGHT_X(HUD_TITLE_RIGHT_MARGIN), HUD_BOTTOM_Y(HUD_TITLE_Y),
                                         m_BigMessage[BIG_MESSAGE_TITLE]);
            CFont::SetEdge(0);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_TITLE] = 0.0f;
}

void CHud::DrawAfterFade()
{
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);

    // no replay test on the PS2, and a return for each test (0x2B0364)
    if (CTimer::m_UserPause)
        return;
    if (CWeapon::ms_bTakePhoto)
        return;

    if ((!FindPlayerVehicle() || (FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_PLANE &&
                                           FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_HELI)) &&
        !CCutsceneMgr::IsCutsceneProcessing() && !FrontEndMenuManager.m_bMenuActive && !TheCamera.m_WideScreenOn &&
        !bScriptDontDisplayAreaName)
        DrawAreaName();

    if (!m_BigMessage[BIG_MESSAGE_COMPLETE][0])
        DrawScriptText(false);

    if (!CTheScripts::bDrawSubtitlesBeforeFade)
        DrawSubtitles();

    DrawMissionTitle();

    DrawOddJobMessage(false);
}

void CHud::DrawWeaponIcon(CPed *pPed, Int32 x, Int32 y, float fAlpha)
{
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);

    if (pWeaponInfo->m_modelId > 0)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pWeaponInfo->m_modelId);
        RwTexDictionary *pTxd = CTxdStore::GetTxd(pModelInfo->GetTexDictionary());

        if (pTxd)
        {
            RwTexture *pTexture = RwTexDictionaryFindHashNamedTexture(
                pTxd, CKeyGen::AppendStringToKey(pModelInfo->GetHashKey(), "ICON"));

            if (pTexture)
            {
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));

                CSprite::RenderOneXLUSprite(x + SCALE_HUD_X(HUD_PLAYERINFO_WEAPON_ICON_WIDTH) * 0.5f, y + SCALE_HUD_Y(HUD_PLAYERINFO_WEAPON_ICON_HEIGHT) * 0.5f, 1.0f,
                                            SCALE_HUD_X(HUD_PLAYERINFO_WEAPON_ICON_WIDTH) * 0.5f, SCALE_HUD_Y(HUD_PLAYERINFO_WEAPON_ICON_HEIGHT) * 0.5f, 255, 255, 255, 255, 1.0f, 255, 0,
                                            0);

                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
            }
        }
    }
    else
    {
        Sprites[HUD_FIST].Draw(CRect(x, y, x + SCALE_HUD_X(HUD_PLAYERINFO_WEAPON_ICON_WIDTH), y + SCALE_HUD_Y(HUD_PLAYERINFO_WEAPON_ICON_HEIGHT)), CRGBA(255, 255, 255, fAlpha));
    }
}

void CHud::DrawWanted()
{
    // the stars are hidden for the frame the wanted level changes in
    static bool8 wait_frame;
    float fTextX;
    float alpha;

    Int32 nWantedLevel = FindPlayerWanted()->m_WantedLevel;
    Int32 nWantedParole = FindPlayerWanted()->m_WantedLevelBeforeParole;

    if (m_LastWanted != nWantedLevel)
    {
        alpha = DrawFadeState(DS_WANTED, true);
        m_LastWanted = nWantedLevel;
        wait_frame = false;
    }
    else
    {
        alpha = DrawFadeState(DS_WANTED, false);
        wait_frame = true;
    }

    if (m_WantedState == ZONE_OFF)
        return;

    CFont::SetBackground(false, false);
    CFont::SetScale(SCALE_HUD_X(HUD_PLAYERINFO_WANTED_SCALE_X), SCALE_HUD_Y(HUD_PLAYERINFO_WANTED_SCALE_Y));
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);  // the PS2's (0x2AA46C)

    char TempString[HUD_WANTED_STRING_LENGTH];
    char GxtTempString[HUD_WANTED_STRING_LENGTH];

    TempString[0] = ']';  // the font's star
    TempString[1] = '\0';
    AsciiToGxtChar(TempString, GxtTempString);

    fTextX = HUD_RIGHT_X(HUD_PLAYERINFO_WANTED_X);

    if ((nWantedLevel > 0 && wait_frame) || nWantedParole > 0)
    {
        // right to left: the wanted level's stars in yellow (flashing for 2 seconds after a change), the stars the
        // level drops back to after parole in a flashing dim yellow, and the rest as black outlines (the dimming, the
        // outline's alpha and size are bare, one-off tuning)
        for (Int32 ndxStar = 0; ndxStar < HUD_NUM_WANTED_STARS; ndxStar++)
        {
            CFont::SetEdge(1);
            CFont::SetDropColor(CRGBA(0, 0, 0, alpha));
            CFont::SetScale(SCALE_HUD_X(HUD_PLAYERINFO_WANTED_SCALE_X), SCALE_HUD_Y(HUD_PLAYERINFO_WANTED_SCALE_Y));

            if (nWantedLevel > ndxStar &&
                (CTimer::GetTimeInMilliseconds() > FindPlayerWanted()->m_LastTimeWantedLevelChanged + HUD_WANTED_FLASH_TIME ||
                 FLASH_EVERY_N_FRAME(4)))
            {
                CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, alpha));
                CFont::PrintString(fTextX, GetYPosBasedOnHealth(CWorld::PlayerInFocus, SCALE_HUD_Y(HUD_PLAYERINFO_WANTED_Y), 12),
                                   GxtTempString);
            }
            else if (nWantedParole > ndxStar && FLASH_EVERY_N_FRAME(4))
            {
                CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_YELLOW].red * 0.8f,
                                      HudColour.value[HUD_COLOUR_YELLOW].green * 0.8f,
                                      HudColour.value[HUD_COLOUR_YELLOW].blue * 0.8f, alpha));
                CFont::PrintString(fTextX, GetYPosBasedOnHealth(CWorld::PlayerInFocus, SCALE_HUD_Y(HUD_PLAYERINFO_WANTED_Y), 12),
                                   GxtTempString);
            }
            else if (nWantedLevel <= ndxStar)
            {
                CFont::SetEdge(0);
                CFont::SetColor(CRGBA(0, 0, 0, alpha * 0.7f));
                CFont::SetScale(SCALE_HUD_X(HUD_PLAYERINFO_WANTED_SCALE_X) * 1.2f, SCALE_HUD_Y(HUD_PLAYERINFO_WANTED_SCALE_Y) * 1.2f);
                CFont::PrintString(fTextX,
                                   GetYPosBasedOnHealth(CWorld::PlayerInFocus, SCALE_HUD_Y(HUD_PLAYERINFO_WANTED_Y), 12) - SCALE_HUD_Y(2.0f),
                                   GxtTempString);
            }

            fTextX -= SCALE_HUD_X(HUD_PLAYERINFO_WANTED_STAR_SPACING);
        }

        CFont::SetEdge(0);
    }
}

// The HUD items that fade (the wanted level, health lost, the money, the weapon), each with its own state and timers
// (ZONE_* states): a change fades the item in over a second, it stays ten seconds, then fades out. ZONE_FORCE_ON keeps
// the item on, untimed.
float CHud::DrawFadeState(DRAW_FADE_STATE flag, RwBool change)
{
    int32 state;
    int32 timer, fadeTimer;
    float alpha = 255.0f;

    switch (flag)
    {
    case DS_WANTED:
        state = m_WantedState;
        timer = m_WantedTimer;
        fadeTimer = m_WantedFadeTimer;
        break;
    case DS_ENERGY_LOST:
        state = m_EnergyLostState;
        timer = m_EnergyLostTimer;
        fadeTimer = m_EnergyLostFadeTimer;
        break;
    case DS_DISPLAY_SCORE:
        state = m_DisplayScoreState;
        timer = m_DisplayScoreTimer;
        fadeTimer = m_DisplayScoreFadeTimer;
        break;
    case DS_WEAPON:
        state = m_WeaponState;
        timer = m_WeaponTimer;
        fadeTimer = m_WeaponFadeTimer;
        break;
    }

    if (change)
    {
        switch (state)
        {
        case ZONE_OFF:
            fadeTimer = 0;
            // fall through
        case ZONE_ON:
        case ZONE_FADEOUT:
            state = ZONE_FADEIN;
            timer = HUD_TIMER_RESTART;
            break;
        }
    }

    // an if, not a switch: the PS2 fills the compares' delay slots with the next constant (0x2B0500)
    if (state != ZONE_OFF && state != ZONE_FORCE_ON)
    {
        switch (state)
        {
        case ZONE_FADEIN:
            fadeTimer += CTimer::GetTimeElapsedInMilliseconds();
            if (fadeTimer > HUD_FADE_TIME)
            {
                fadeTimer = HUD_FADE_TIME;
                state = ZONE_ON;
            }
            alpha = 255.0f * (fadeTimer / HUD_FADE_TIME);
            break;
        case ZONE_FADEOUT:
            fadeTimer -= CTimer::GetTimeElapsedInMilliseconds();
            if (fadeTimer < 0.0f)
            {
                fadeTimer = 0;
                state = ZONE_OFF;
            }
            alpha = 255.0f * (fadeTimer / HUD_FADE_TIME);
            break;
        case ZONE_ON:
            fadeTimer = HUD_FADE_TIME;
            alpha = 255.0f;
            if (timer > HUD_SHOW_TIME)
            {
                state = ZONE_FADEOUT;
                fadeTimer = HUD_FADE_OUT_START;
            }
            break;
        }
        timer += CTimer::GetTimeElapsedInMilliseconds();
    }

    switch (flag)
    {
    case DS_WANTED:
        m_WantedState = state;
        m_WantedTimer = timer;
        m_WantedFadeTimer = fadeTimer;
        break;
    case DS_ENERGY_LOST:
        m_EnergyLostState = state;
        m_EnergyLostTimer = timer;
        m_EnergyLostFadeTimer = fadeTimer;
        break;
    case DS_DISPLAY_SCORE:
        m_DisplayScoreState = state;
        m_DisplayScoreTimer = timer;
        m_DisplayScoreFadeTimer = fadeTimer;
        break;
    case DS_WEAPON:
        m_WeaponState = state;
        m_WeaponTimer = timer;
        m_WeaponFadeTimer = fadeTimer;
        break;
    }

    if (alpha < 0.0f)
        alpha = 0.0f;
    if (alpha > 255.0f)
        alpha = 255.0f;
    return alpha;
}

// Matched (ch15, 2026-11-13) from the 26-byte draft, with three things read off the asm and the logs:
// - The four `screen / 2 + half size + offset` sums add the half size (a temporary of C2's) ahead of the offset, which
//   the offsets only allow with a symbol number in the first pool of 31; and the offsets sit below both half sizes in
//   the frame, which takes 7 references to each where one zero store gives 6. See the FAKEMATCH notes below.
// - GetWeaponInfo's argument through GetWeaponType(), as DrawWeaponIcon has it: the getter's result is one more live
//   range in that block, which lifts the block's weight from 10 to 12 and the model id's priority from 28 to 32, past
//   the txd index's 28, so the model info takes eax and the index ecx (docs/symptoms/2026-11-13-0922-an-inline-getters-*).
// - The third branch's sizes need no brackets round SCALE_HUD_X/SCALE_HUD_Y.
// rgn's finding stays: the M16 branch's block is cut into 80-instruction scheduler regions (2026-11-13-0353), and the
// third CRect's left store only lands after the pushes with six bracket pseudo-instructions ahead of the second Draw.
// cl emits the inline copy of CTaskSimpleUseGun::GetSkipAim (588840) for this function (2026-11-11-1551).
void CHud::DrawCrossHairs()
{
    CPlayerPed *pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

    bool bOrig1stPersonMode = false;
    bool bExtraCrossHairMode = false;
    // Accepted as the original's: ME, mobile edited the function here
    // (maintainer, 2026-11-20, PC #3296; was FAKEMATCH PC #2197).
    // Android declares the offsets in the sprite branch; up here they are numbered ahead of the first two branches'
    // locals, which is what orders the sums in the four sprite calls. No initialisers: the PS2 has no zero for them
    float fOffsetx, fOffsety;

    // RV (PC #3296): no CameraMode local (libGTASA's, Android's): PC reads the active camera's mode again at each test,
    // and the local gives other bytes (rvn, 2026-11-21)
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
    {
        // the Hydra (520) and the Hunter (425) aim from first person
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON && FindPlayerVehicle() &&
            (FindPlayerVehicle()->GetModelIndex() == MODEL_HYDRA ||
             FindPlayerVehicle()->GetModelIndex() == MODEL_HUNTER))
            bOrig1stPersonMode = true;

        if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_1STPERSON && pPlayerPed &&
            !pPlayerPed->GetWeapon()->IsTypeMelee())
            bOrig1stPersonMode = true;
    }

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT)
        bExtraCrossHairMode = true;

    // libGTASA's DWARF has it as a constant 0; the PS2 sets it and tests it with the player (0x2AAAC4, 0x2AAB14)
    bool bDoFreeAimTarget = false;

    if (!pPlayerPed->GetWeaponLockOnTarget() && pPlayerPed->GetPlayerData()->m_bFreeAiming &&
        (!pPlayerPed->GetPedIntelligence()->GetTaskUseGun() ||
         !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetSkipAim()))
        bDoFreeAimTarget = true;

    if (pPlayerPed && bDoFreeAimTarget)
    {
        if ((TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON ||
             TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR ||
             TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_ATTACHED) &&
            pPlayerPed->GetPedState() != PED_ENTER_CAR && pPlayerPed->GetPedState() != PED_CARJACK &&
            ((pPlayerPed->GetWeapon()->m_eWeaponType >= WEAPONTYPE_PISTOL &&
              pPlayerPed->GetWeapon()->m_eWeaponType <= WEAPONTYPE_M4) ||
             pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_TEC9 ||
             pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_COUNTRYRIFLE ||
             pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_MINIGUN ||
             pPlayerPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_FLAMETHROWER))
        {
            // stored as 1 first and cleared (0x2AABE0)
            bExtraCrossHairMode = true;
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON &&
                TheCamera.m_uiTransitionState != CCamera::TRANS_NONE)
                bExtraCrossHairMode = false;
        }
    }

    if (bOrig1stPersonMode || bExtraCrossHairMode || CTheScripts::bDrawCrossHair != SCRIPT_CROSSHAIR_OFF)
    {
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

        if (bExtraCrossHairMode && (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON ||
                                    TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR ||
                                    TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_ATTACHED))
        {
            float f3rdPersonAimX = DEFAULT_SCREEN_WIDTH * CCamera::m_f3rdPersonCHairMultX;
            float f3rdPersonAimY = DEFAULT_SCREEN_HEIGHT * CCamera::m_f3rdPersonCHairMultY;
            float fScopeSizeMult = 0.5f; // the PS2 tests the player here (0x2AACB0)
            if (pPlayerPed)
                fScopeSizeMult = pPlayerPed->GetWeaponRadiusOnScreen();

            if (fScopeSizeMult == PLAYER_MIN_WEAPON_RADIUS_ON_SCREEN)
                CSprite2d::DrawRect(
                    CRect(f3rdPersonAimX - 1.0f, f3rdPersonAimY - 1.0f, f3rdPersonAimX + 1.0f, f3rdPersonAimY + 1.0f),
                    CRGBA(255, 255, 255, 255));

            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH PC #2197, PC #1766).
            // the brackets round SCALE_HUD_X/SCALE_HUD_Y here and in the next branch only move the
            // scheduler's region breaks, and ch_pos_x/ch_pos_y subtract the size's expression where Android has
            // ch_size_x/ch_size_y (that keeps the size on the x87 stack after its store)
            float ch_size_x = (SCALE_HUD_X(HUD_CROSSHAIR_SIZE)) * fScopeSizeMult;
            float ch_size_y = (SCALE_HUD_Y(HUD_CROSSHAIR_SIZE)) * fScopeSizeMult;

            // the crosshair sprite is one quarter, drawn four times mirrored around the aim point; the halves are
            // divisions on the PS2 (0x2AAD48), here and in the sprite branch
            float ch_pos_x = f3rdPersonAimX + ch_size_x / 2.0f - (SCALE_HUD_X(HUD_CROSSHAIR_SIZE)) * fScopeSizeMult;
            float ch_pos_y = f3rdPersonAimY + ch_size_y / 2.0f - (SCALE_HUD_Y(HUD_CROSSHAIR_SIZE)) * fScopeSizeMult;

            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x, ch_pos_y, ch_pos_x + ch_size_x / 2.0f, ch_pos_y + ch_size_y / 2.0f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x + ch_size_x, ch_pos_y, ch_pos_x + ch_size_x / 2.0f, ch_pos_y + ch_size_y / 2.0f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x / 2.0f, ch_pos_y + ch_size_y / 2.0f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y + ch_size_y,
                                                       ch_pos_x + ch_size_x / 2.0f, ch_pos_y + ch_size_y / 2.0f),
                                                 CRGBA(255, 255, 255, 255));
        }
        else if (CTheScripts::bDrawCrossHair != SCRIPT_CROSSHAIR_CAMERA &&
                 (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON))
        {
            float ch_size_x = SCALE_HUD_X(HUD_CROSSHAIR_SIZE);
            float ch_size_y = SCALE_HUD_Y(HUD_CROSSHAIR_SIZE);

            float ch_pos_x = (DEFAULT_SCREEN_WIDTH / 2 - (SCALE_HUD_X(HUD_CROSSHAIR_SIZE) * 0.5f));
            float ch_pos_y = (DEFAULT_SCREEN_HEIGHT / 2 - (SCALE_HUD_Y(HUD_CROSSHAIR_SIZE) * 0.5f));

            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x + ch_size_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(
                CRect(ch_pos_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y + ch_size_y,
                                                       ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                                                 CRGBA(255, 255, 255, 255));
        }
        else
        {
            float fSizex, fSizey;
            RwTexture *pTexture = NULL;

            RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

            if (FindPlayerPed()->GetWeapon()->m_eWeaponType == WEAPONTYPE_CAMERA ||
                FindPlayerPed()->GetWeapon()->m_eWeaponType == WEAPONTYPE_SNIPERRIFLE ||
                CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
            {
                if (FindPlayerPed()->GetWeapon()->m_eWeaponType == WEAPONTYPE_CAMERA ||
                    CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
                {
                    fSizex = SCALE_HUD_X(HUD_CAMERA_SCOPE_WIDTH);
                    fSizey = SCALE_HUD_Y(HUD_CAMERA_SCOPE_HEIGHT);
                    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH PC #2197).
                    // zeroed in each arm, not once after them: cl merges the two copies, but
                    // only after the frame is packed, and the original's frame has 7 references to each offset
                    fOffsetx = fOffsety = 0.0f;
                }
                else
                {
                    fSizex = SCALE_HUD_X(HUD_SNIPER_SCOPE_SIZE);
                    fSizey = SCALE_HUD_Y(HUD_SNIPER_SCOPE_SIZE);
                    fOffsetx = fOffsety = 0.0f;
                }

                CWeaponInfo *pWeaponInfo =
                    CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);

                if (pWeaponInfo->m_modelId > 0)
                {
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pWeaponInfo->m_modelId);
                    RwTexDictionary *pTxd = CTxdStore::GetTxd(pModelInfo->GetTexDictionary());

                    if (pTxd)
                        pTexture = RwTexDictionaryFindHashNamedTexture(
                            pTxd, CKeyGen::AppendStringToKey(pModelInfo->GetHashKey(), "CROSSHAIR"));
                }
            }
            else if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
                     TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON ||
                     TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
                     TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                     TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
            {
                fSizex = SCALE_HUD_X(HUD_ROCKET_CROSSHAIR_SIZE);
                fSizey = SCALE_HUD_Y(HUD_ROCKET_CROSSHAIR_SIZE);
                fOffsetx = SCALE_HUD_X(HUD_ROCKET_CROSSHAIR_OFFSET);
                fOffsety = SCALE_HUD_Y(HUD_ROCKET_CROSSHAIR_OFFSET);
                pTexture = Sprites[HUD_ROCKET_CROSSHAIR].mpTexture;
            }

            if (pTexture)
            {
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
                RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(pTexture));

                CSprite::RenderOneXLUSprite(DEFAULT_SCREEN_WIDTH / 2 - fSizex / 2.0f - fOffsetx,
                                            DEFAULT_SCREEN_HEIGHT / 2 - fSizey / 2.0f - fOffsety, 1.0f,
                                            fSizex / 2.0f, fSizey / 2.0f, 255, 255, 255, 255, 0.01f, 255, false,
                                            false);
                CSprite::RenderOneXLUSprite(DEFAULT_SCREEN_WIDTH / 2 + fSizex / 2.0f + fOffsetx,
                                            DEFAULT_SCREEN_HEIGHT / 2 - fSizey / 2.0f - fOffsety, 1.0f,
                                            fSizex / 2.0f, fSizey / 2.0f, 255, 255, 255, 255, 0.01f, 255, true,
                                            false);
                CSprite::RenderOneXLUSprite(DEFAULT_SCREEN_WIDTH / 2 - fSizex / 2.0f - fOffsetx,
                                            DEFAULT_SCREEN_HEIGHT / 2 + fSizey / 2.0f + fOffsety, 1.0f,
                                            fSizex / 2.0f, fSizey / 2.0f, 255, 255, 255, 255, 0.01f, 255, false,
                                            true);
                CSprite::RenderOneXLUSprite(DEFAULT_SCREEN_WIDTH / 2 + fSizex / 2.0f + fOffsetx,
                                            DEFAULT_SCREEN_HEIGHT / 2 + fSizey / 2.0f + fOffsety, 1.0f,
                                            fSizex / 2.0f, fSizey / 2.0f, 255, 255, 255, 255, 0.01f, 255, true,
                                            true);

                RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
            }
        }

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    }
}

// the PS2's places down the screen are scaled from 480 lines (0x663CC4-0x663CFC)
void CHud::DrawPlayerInfo()
{
    CPed *pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;
    float alpha;

    char TempString[HUD_STRING_LENGTH];
    char GxtTempString[HUD_STRING_LENGTH];

    if (m_ClockState == 1)
    {
        CFont::SetBackground(false, false);
        CFont::SetScale(SCALE_HUD_X(HUD_PLAYERINFO_NUMBERS_SCALE_X), HUD_480_Y(HUD_PLAYERINFO_NUMBERS_SCALE_Y));
        CFont::SetProportional(false);
        CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        sprintf(TempString, "%02d:%02d", CClock::GetGameClockHours(), CClock::GetGameClockMinutes());
        AsciiToGxtChar(TempString, GxtTempString);

        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
        CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN), HUD_480_Y(HUD_PLAYERINFO_CLOCK_Y), GxtTempString);
        CFont::SetEdge(0);
    }

    // health, armour and breath, shown for a while after the player is hurt
    if (CWorld::Players[CWorld::PlayerInFocus].LastTimeEnergyLost != m_LastTimeEnergyLost)
    {
        DrawFadeState(DS_ENERGY_LOST, true);
        m_LastTimeEnergyLost = CWorld::Players[CWorld::PlayerInFocus].LastTimeEnergyLost;
    }
    else
    {
        DrawFadeState(DS_ENERGY_LOST, false);
    }

    if (m_EnergyLostState != ZONE_OFF)
    {
        PrintHealthForPlayer(CWorld::PlayerInFocus, HUD_RIGHT_X(HUD_PLAYERINFO_HEALTH_X),
                             GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_HEALTH_Y), 10));
        if (CWorld::Players[1].pPed)
            PrintHealthForPlayer(
                1, HUD_RIGHT_X(HUD_PLAYERINFO_HEALTH_X),
                GetYPosBasedOnHealth(1, GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_PLAYER2_HEALTH_Y), 12), 12));

        PrintArmourForPlayer(CWorld::PlayerInFocus, HUD_RIGHT_X(HUD_PLAYERINFO_ARMOUR_X),
                             GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_ARMOUR_Y), 3));
        if (CWorld::Players[1].pPed)
            PrintArmourForPlayer(
                1, HUD_RIGHT_X(HUD_PLAYERINFO_ARMOUR_X),
                GetYPosBasedOnHealth(1, GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_PLAYER2_ARMOUR_Y), 12), 12));

        // breath while swimming, in a sinking vehicle, or for half a second after it was last used
        bool8 bDrawBreath = false;
        bool8 bDrawBreath2 = false;

        if (pPlayerPed->GetPedIntelligence()->GetTaskSwim() ||
            (pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle &&
             pPlayerPed->m_pMyVehicle->m_nPhysicalFlags.bIsInWater &&
             pPlayerPed->m_pMyVehicle->m_nVehicleFlags.bIsDrowning) ||
            (pPlayerPed->GetPlayerData()->m_fBreath <
                 CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER) &&
             m_LastBreathTime + HUD_BREATH_LINGER_TIME > CTimer::GetTimeInMilliseconds()))
        {
            bDrawBreath = true;
            m_LastBreathTime = CTimer::GetTimeInMilliseconds();
        }

        if (CWorld::Players[1].pPed)
        {
            if (CWorld::Players[1].pPed->GetPedIntelligence()->GetTaskSwim() ||
                (CWorld::Players[1].pPed->m_nPedFlags.bInVehicle && CWorld::Players[1].pPed->m_pMyVehicle &&
                 CWorld::Players[1].pPed->m_pMyVehicle->m_nPhysicalFlags.bIsInWater &&
                 CWorld::Players[1].pPed->m_pMyVehicle->m_nVehicleFlags.bIsDrowning) ||
                CWorld::Players[1].pPed->GetPlayerData()->m_fBreath <
                    CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER))
            {
                bDrawBreath2 = true;
                m_LastBreathTime = CTimer::GetTimeInMilliseconds();
            }
        }

        if (bDrawBreath)
            PrintBreathForPlayer(CWorld::PlayerInFocus, HUD_RIGHT_X(HUD_PLAYERINFO_BREATH_X),
                                 GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_BREATH_Y), 6));
        if (bDrawBreath2 && CWorld::Players[1].pPed)
            PrintBreathForPlayer(
                1, HUD_RIGHT_X(HUD_PLAYERINFO_BREATH_X),
                GetYPosBasedOnHealth(1, GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_PLAYER2_BREATH_Y), 12), 12));
    }

    // the money, shown for a while after it changes
    if (m_LastDisplayScore != CWorld::Players[CWorld::PlayerInFocus].DisplayScore)
    {
        alpha = DrawFadeState(DS_DISPLAY_SCORE, true);
        m_LastDisplayScore = CWorld::Players[CWorld::PlayerInFocus].DisplayScore;
    }
    else
    {
        alpha = DrawFadeState(DS_DISPLAY_SCORE, false);
    }

    if (m_DisplayScoreState != ZONE_OFF)
    {
        if (CWorld::Players[CWorld::PlayerInFocus].DisplayScore >= 0)
        {
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_GREEN, alpha));
            sprintf(TempString, "$%08d", ABS(CWorld::Players[CWorld::PlayerInFocus].DisplayScore));
        }
        else
        {
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_RED, alpha));
            sprintf(TempString, "-$%07d", ABS(CWorld::Players[CWorld::PlayerInFocus].DisplayScore));
        }

        AsciiToGxtChar(TempString, GxtTempString);

        CFont::SetProportional(false);
        CFont::SetBackground(false, false);
        CFont::SetScale(SCALE_HUD_X(HUD_PLAYERINFO_NUMBERS_SCALE_X), HUD_480_Y(HUD_PLAYERINFO_NUMBERS_SCALE_Y));
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
        CFont::SetDropShadowPosition(0);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, alpha));
        CFont::PrintString(HUD_RIGHT_X(HUD_PLAYERINFO_RIGHT_MARGIN),
                           GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_MONEY_Y), 12), GxtTempString);
        CFont::SetEdge(0);
    }

    // the weapon and its ammo, shown for a while after it changes
    if (m_LastWeapon != pPlayerPed->GetWeapon()->m_eWeaponType)
    {
        alpha = DrawFadeState(DS_WEAPON, true);
        m_LastWeapon = pPlayerPed->GetWeapon()->m_eWeaponType;
    }
    else
    {
        alpha = DrawFadeState(DS_WEAPON, false);
    }

    if (m_WeaponState != ZONE_OFF)
    {
        DrawWeaponIcon(pPlayerPed, DEFAULT_SCREEN_WIDTH - (SCALE_HUD_X(HUD_PLAYERINFO_RIGHT_MARGIN) + DEFAULT_SCREEN_WIDTH * HUD_WEAPON_ICON_SCREEN_PART),
                       HUD_480_Y(HUD_PLAYERINFO_WEAPON_Y), alpha);
        if (CWorld::Players[1].pPed)
            DrawWeaponIcon(CWorld::Players[1].pPed, DEFAULT_SCREEN_WIDTH - (SCALE_HUD_X(HUD_PLAYERINFO_RIGHT_MARGIN) + HUD_PLAYERINFO_PLAYER2_WEAPON_X_OFFSET),
                           GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_PLAYER2_WEAPON_Y), 12), alpha);

        // Accepted as the original's (PC-only brackets, class B, PC #3296, maintainer 2026-11-20; was FAKEMATCH
        // PC #1622). Only the doubled parentheses give the original's order of the sum
        DrawWeaponAmmo(pPlayerPed,
                       DEFAULT_SCREEN_WIDTH - (((DEFAULT_SCREEN_WIDTH * HUD_WEAPON_ICON_SCREEN_PART)) + SCALE_HUD_X(HUD_PLAYERINFO_RIGHT_MARGIN)) + (SCALE_HUD_X(HUD_PLAYERINFO_WEAPON_ICON_WIDTH) * 0.5f),
                       HUD_480_Y(HUD_PLAYERINFO_WEAPON_Y) + HUD_480_Y(HUD_PLAYERINFO_AMMO_Y_OFFSET), alpha);
        if (CWorld::Players[1].pPed)
            DrawWeaponAmmo(CWorld::Players[1].pPed,
                           DEFAULT_SCREEN_WIDTH - (((DEFAULT_SCREEN_WIDTH * HUD_WEAPON_ICON_SCREEN_PART)) + SCALE_HUD_X(HUD_PLAYERINFO_RIGHT_MARGIN)) + (SCALE_HUD_X(HUD_PLAYERINFO_WEAPON_ICON_WIDTH) * 0.5f),
                           GetYPosBasedOnHealth(CWorld::PlayerInFocus, HUD_480_Y(HUD_PLAYERINFO_PLAYER2_WEAPON_Y) + HUD_480_Y(HUD_PLAYERINFO_AMMO_Y_OFFSET), 12), alpha);
    }
}
