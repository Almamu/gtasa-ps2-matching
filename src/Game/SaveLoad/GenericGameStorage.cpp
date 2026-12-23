#include "GenericGameStorage.h"
#include "../Clothes/clothes.h"
#include "../Collision/Collision.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/pickups.h"
#include "../Control/script.h"
#include "../Control/tag.h"
#include "../Core/Camera.h"
#include "../Core/CodeOverlay.h"
#include "../Core/Game.h"
#include "../Core/Main.h"
#include "../Core/Stats.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/ropes.h"
#include "../Core/zones.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Renderer/mblur.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../Text/text.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851b70-851c10, PC #383)
#include "../Vehicles/handlingMgr.h"

// the file's .data (8d2bd4-8d2be4), Android's, in its order
UInt32 TimeToStayFadedBeforeFadeOut = 1750;  // PC #4452: in ms, Android's literal
char CGenericGameStorage::ms_BlockTagName[SAVE_BLOCK_TAG_LENGTH + 1] = "BLOCK";
uint32 CGenericGameStorage::ms_WorkBufferSize = SAVE_WORK_BUFFER_SIZE;

bool JustLoadedDontFadeInYet = false;
char CGenericGameStorage::ms_ValidSaveName[SAVE_CARD_NAME_LENGTH] = {0};
char CGenericGameStorage::ms_SaveFileNameJustSaved[SAVE_CARD_NAME_LENGTH];
int32 CGenericGameStorage::ms_Slots[NUM_SAVE_SLOTS] = {0};
char CGenericGameStorage::ms_SlotFileName[NUM_SAVE_SLOTS][SAVE_CARD_NAME_LENGTH];
char CGenericGameStorage::ms_LoadFileName[SAVE_FILE_NAME_LENGTH];
// Android's (9 slots there), which nothing reads here either
char SlotSaveDate[NUM_SAVE_SLOTS][SAVE_SLOT_DATE_LENGTH] = {0};
char CGenericGameStorage::ms_LoadFileNameWithPath[SAVE_FILE_NAME_LENGTH];
char CGenericGameStorage::ms_SlotSaveDate[NUM_SAVE_SLOTS][SAVE_SLOT_DATE_LENGTH];
bool StillToFadeOut = false;
uint32 TimeStartedCountingForFade = 0;
// the file's .bss (c15f60-c16f18). Under the precompiled header its plain globals come out in the reverse of the order
// they're first touched, and GenericGameStorage.h's inline bodies touch ms_Slots, ms_SlotFileName and ms_SlotSaveDate
// first; the zero-initialised ones come after the plain ones, in the order they're defined here. Both together give
// the original's order (the zero initialisers are class K, PC #3296)
UInt32 CGenericGameStorage::ms_CheckSum;
// the level of the save CMemoryCard::CheckForValidSave found (MemoryCard_overlay.cpp sets and reads it; name invented):
// main's, at 66c4b4 in the original's .sbss, though only the memory card overlay uses it (PC has an unread word here)
int32 ms_SavedLevel = 0;
uint8 *CGenericGameStorage::ms_WorkBuffer = NULL;
uint32 CGenericGameStorage::ms_WorkBufferPos = 0;
s_native CGenericGameStorage::ms_FileHandle = 0;
UInt32 CGenericGameStorage::ms_FilePos = 0;
UInt32 CGenericGameStorage::ms_FileSize = 0;
bool CGenericGameStorage::ms_bFailed = false;
bool CGenericGameStorage::ms_bLoading = false;

// libGTASA's DWARF has the call to GetSlotSaveDatePC here (line 109), where Android's text reads the array
char *GetSavedGameDateAndTime(int SlotNumber)
{
    return CGenericGameStorage::GetSlotSaveDatePC(SlotNumber);
}

CDate::CDate()
{
    Sec = 0;
    Min = 0;
    Hour = 0;
    Day = 0;
    Month = 0;
    Year = 0;
}

bool CDate::operator>(const CDate &RhsDate) const
{
    if (Year > RhsDate.Year)
    {
        return true;
    }
    else if (Year == RhsDate.Year)
    {
        if (Month > RhsDate.Month)
        {
            return true;
        }
        else if (Month == RhsDate.Month)
        {
            if (Day > RhsDate.Day)
            {
                return true;
            }
            else if (Day == RhsDate.Day)
            {
                if (Hour > RhsDate.Hour)
                {
                    return true;
                }
                else if (Hour == RhsDate.Hour)
                {
                    if (Min > RhsDate.Min)
                    {
                        return true;
                    }
                    else if (Min == RhsDate.Min)
                    {
                        if (Sec > RhsDate.Sec)
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CDate::operator<(const CDate &RhsDate) const
{
    if (Year < RhsDate.Year)
    {
        return true;
    }
    else if (Year == RhsDate.Year)
    {
        if (Month < RhsDate.Month)
        {
            return true;
        }
        else if (Month == RhsDate.Month)
        {
            if (Day < RhsDate.Day)
            {
                return true;
            }
            else if (Day == RhsDate.Day)
            {
                if (Hour < RhsDate.Hour)
                {
                    return true;
                }
                else if (Hour == RhsDate.Hour)
                {
                    if (Min < RhsDate.Min)
                    {
                        return true;
                    }
                    else if (Min == RhsDate.Min)
                    {
                        if (Sec < RhsDate.Sec)
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CDate::operator==(const CDate &RhsDate) const
{
    if (Year == RhsDate.Year && Month == RhsDate.Month && Day == RhsDate.Day && Hour == RhsDate.Hour &&
        Min == RhsDate.Min && Sec == RhsDate.Sec)
        return true;
    return false;
}

void CDate::PopulateDateFields(const char &SecPara, const char &MinPara, const char &HourPara, const char &DayPara,
                               const char &MonthPara, const short YearPara)
{
    Sec = SecPara;
    Min = MinPara;
    Hour = HourPara;
    Day = DayPara;
    Month = MonthPara;
    Year = YearPara;
}

void CGenericGameStorage::InitRadioStationPositionList()
{
}

UInt32 CGenericGameStorage::GetSavedRadioStationPosition(Int32 i)
{
    return 0;
}

void CGenericGameStorage::DoGameSpecificStuffAfterSucessLoad()
{
    TheText.Load(false);
    CCollision::SortOutCollisionAfterLoad();
    CStreaming::LoadSceneCollision(TheCamera.GetPosition());
    CStreaming::LoadScene(TheCamera.GetPosition());
    CStreaming::LoadAllRequestedModels(false);
    CGame::TidyUpMemory(true, false);
    // the PS2 opens or closes the motion blur here (0x3C6E8C)
    if (CMBlur::BlurOn)
        CMBlur::MotionBlurOpen(Scene.camera);
    else
        CMBlur::MotionBlurClose();
    JustLoadedDontFadeInYet = true;
    StillToFadeOut = true;
    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
    CTheScripts::Process();
    CTagManager::UpdateNumTagged();
    CClothes::RebuildPlayer(CWorld::Players[0].pPed);
    CPopCycle::Update();
    CStreaming::RemoveInappropriatePedModels();
    CGangWars::ClearSpecificZonesToTriggerGangWar();
    CGangWars::bTrainingMission = false;

    // libGTASA's DWARF has bSwitchOff here (no location: folded into the call), and its row 356:20 is the initialiser
    // after `\tbool bSwitchOff = `, with the call on the next line. Android's is bGangWarsActive != true; PC passes
    // bGangWarsActive itself
    bool bSwitchOff = CGangWars::bGangWarsActive;
    CTheZones::FillZonesWithGangColours(bSwitchOff);

    // the PS2 reloads the memory card code overlay (0x3C6F14)
    LoadCodeOverlay("mc.pm", _overlay_load);
}

void CGenericGameStorage::DoGameSpecificStuffBeforeSave()
{
    CRopes::Shutdown();
    CPickups::RemovePickupObjects();
    CWorld::Players[0].pPed->m_nHealth = MIN(CWorld::Players[0].MaxHealth, SAVE_PLAYER_HEALTH_CAP);
    CGangWars::EndGangWar(false);
    CStats::IncrementStat(TIMES_SAVED, 1.0f);
    CGameLogic::PassTime(SAVE_TIME_PASSED);
    CWorld::Players[CWorld::PlayerInFocus].TimeLastEaten = 0;
    FindPlayerPed()->ResetSprintEnergy();
    FindPlayerPed()->SetWantedLevel(0);
    CGame::TidyUpMemory(true, false);
}

void CGenericGameStorage::InitNewSettingsAfterLoad()
{
}

// PS2 settings restored from the save card after a successful load (0x003C7000).
void CGenericGameStorage::RestoreSavedScreenPosition()
{
#ifdef GTA_PS2
    const int noSavedScreenPosition = -9999;
    if (FrontEndMenuManager.ScreenXOffset != noSavedScreenPosition ||
        FrontEndMenuManager.ScreenYOffset != noSavedScreenPosition)
    {
        if (!CLoadingScreen::IsActive() && DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255))
        {
            CSprite2d::SetRecipNearClip();
            CSprite2d::InitPerFrame();
            CFont::InitPerFrame();
            DefinedState2d();
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT), CRGBA(0, 0, 0, 255));
            DoRWStuffEndOfFrame();
        }
        FrontEndMenuManager.SetScreenPosition(FrontEndMenuManager.ScreenXOffset, FrontEndMenuManager.ScreenYOffset);
    }
#endif
}

bool CGenericGameStorage::RestoreForStartLoad()
{
#ifdef GTA_PS2
    if (!OpenFileForReading(NULL, 0))
        return false;

    LoadWorkBuffer();

    CSimpleVariablesSaveStructure settings;
    LoadDataFromWorkBuffer(&settings, sizeof(settings));
    CGame::currLevel = static_cast<eLevelName>(settings.m_CurrLevel);
    TheCamera.GetMatrix().SetTranslate(settings.m_CameraPosition.x, settings.m_CameraPosition.y, settings.m_CameraPosition.z);

    if (!CloseFile() || ms_bFailed)
    {
        ms_bFailed = false;
        return false;
    }

    return true;
#else
    return false;
#endif
}
