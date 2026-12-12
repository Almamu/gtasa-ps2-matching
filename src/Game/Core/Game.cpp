#pragma inline_depth(2)  // TidyUpMemory inlines TidyUpModelInfo2 and the MoveGeometryMemory in it (244530)
#include <string.h>
#include <vector>
#include "Game.h"
#include "CodeOverlay.h"
#include "Camera.h"
#include "Clock.h"
#include "CodeOverlay.h"
#include "FileMgr.h"
#include "Fire.h"
#include "LoadMonitor.h"
#include "Pad.h"
#include "PtrList.h"
#include "TimeCycle.h"
#include "Timer.h"
#include "World.h"
#include "localisation.h"
#include "player.h"
#include "../Audio/AudioEngine.h"
#include "../Animation/CutsceneMgr.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColStore.h"
#include "../FrontEnd/Frontend.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/color.h"
#include "../Renderer/sprite2d.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/setup.h"
#include "../Text/text.h"
#include "../Control/replay.h"
#include "../Control/entryexits.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "Pools.h"
#include "Dummy.h"
#include "../Buildings/Building.h"
#include "Renderer.h"
#include "../Control/shopping.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/Streaming.h"
#include "../Control/stuntjump.h"
#include "../Control/tag.h"
#include "../RwStuff/TxdStore.h"
#include "../Renderer/weather.h"
#include "FileLoader.h"
#include "user.h"
#include "zones.h"
#include "ropes.h"
#include "../Audio/audiozones.h"
#include "../Collision/ColAccel.h"
#include "../Collision/Collision.h"
#include "../Collision/TempColModels.h"
#include "../Control/bridge.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/conversations.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/garages.h"
#include "../Control/pickups.h"
#include "../Control/record.h"
#include "../Control/restart.h"
#include "../Control/roadblocks.h"
#include "../Control/script.h"
#include "../Task/TaskAttack.h"
#include "../Control/setpieces.h"
#include "../Effects/fx.h"
#include "../Event/Events.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/menusystem.h"
#include "../Interiors/InteriorManager.h"
#include "../Objects/BreakObject.h"
#include "../Objects/ProcObjects.h"
#include "../Peds/Gangs.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PopCycle.h"
#include "../Peds/population.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Pipes/PC_GrassRenderer.h"
#include "../Ragdoll/BoneNode.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "../Renderer/PlayerSkin.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/birds.h"
#include "../Renderer/clouds.h"
#include "../Renderer/fluff.h"
#include "../Renderer/font.h"
#include "../Renderer/glass.h"
#include "../Renderer/mblur.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/watercannon.h"
#include "../Renderer/windmodifiers.h"
#include "../Task/cover.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/lights.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskJumpFall.h"
#include "../Text/messages.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/WaterCreatures.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/cranes.h"
#include "../Vehicles/train.h"
#include "../Weapons/WeaponEffects.h"
#include "../IOP/cdstream/CdStream.h"
#include "../RwStuff/TexturePool.h"

#include "../RwStuff/RwCam.h"
#include "Main.h"
#include "../Renderer/StencilShadows.h"
// MessageLoop
#include "../win/osw.h"
#include "MovieTool.h"

class CAutomobile;
class CBoat;

// The file's .bss (b728e4-b72928), Android's definitions in Android's order. The original has the plain ones reversed
// (gNumMemMoved to bMissionPackGame), then currArea to m_pWorkingMatrix2 in this order, the way cl lays out globals
// with an initialiser after the others (docs/decompiling.md, "The order of a file's .bss"); without one, Entity.h's
// IsInCurrentArea, which reads currArea, would put it last. Android has none on them; the `= 0`s stand for what the PC
// binary shows and neither binary can spell out. Nothing on PC reads gpCar and gpBoat (b72918, b7291c).
uint8 CGame::bMissionPackGame;
eLevelName CGame::currLevel;
int32 CGame::currArea = 0;
char CGame::aDatFile[32];  // #4452: the level's .dat file name, as Android has it
extern "C" CAutomobile *gpCar;
CAutomobile *gpCar = NULL;
extern "C" CBoat *gpBoat;
CBoat *gpBoat = NULL;
int32 gameTxdSlot;
RwMatrix *CGame::m_pWorkingMatrix1 = NULL;
RwMatrix *CGame::m_pWorkingMatrix2 = NULL;

static int32 gNumMemMoved;

// the PS2's has only the file manager and the CD streams (242a80)
bool CGame::InitialiseOnceBeforeRW()
{
    CFileMgr::Initialise();
    CdStreamInit(GAME_NUM_CD_STREAM_CHANNELS);
    return true;
}

extern void WriteVideoCardCapsFile();

void CGame::ShutdownRenderWare()
{
    int32 i;

    CLoadingScreen::Shutdown(false);
    CHud::Shutdown();
    CFont::Shutdown();

    for (i = 0; i < WORLD_MAX_PLAYERS; i++)
        CWorld::Players[i].DeletePlayerSkin();

    WriteVideoCardCapsFile();
    DestroyDebugFont();
    LightsDestroy(Scene.world);
    RpWorldRemoveCamera(Scene.world, Scene.camera);
    RpWorldDestroy(Scene.world);
    CameraDestroy(Scene.camera);
    Scene.world = NULL;
    Scene.camera = NULL;
    CVisibilityPlugins::Shutdown();
}

void CGame::FinalShutdown()
{
    CTxdStore::Shutdown();
    CPedStats::Shutdown();
    CdStreamShutdown();
}

void CGame::InitAfterLostFocus()
{
    if (!FrontEndMenuManager.m_MainMenu && !FrontEndMenuManager.m_field5c)
        FrontEndMenuManager.m_field33 = true;
}

bool CGame::Initialise(const char *pDatFile)
{
    Init1(pDatFile);
    LoadCodeOverlay("fileload.pm", _overlay_load);

    CColAccel::startCache();

    CFileLoader::LoadLevel("DATA\\DEFAULT.DAT");
    CFileLoader::LoadLevel(pDatFile);

    CColAccel::endCache();
    ForgetCodeOverlay();

    LoadCodeOverlay("init.pm", _overlay_load);
    Init2(pDatFile);
    ForgetCodeOverlay();

    LoadingScreen("Loading the Game", "Start script", NULL);

    if (!FrontEndMenuManager.WantsToLoad)
    {
        CTheScripts::StartTestScript();
        CTheScripts::Process();
        TheCamera.Process();
    }

    LoadCodeOverlay("init.pm", _overlay_load);
    Init3(pDatFile);
    ForgetCodeOverlay();

    return true;
}

void CGame::ReInitGameObjectVariables()
{

    TheCamera.Init();

    CGameLogic::InitAtStartOfGame();
    CGangWars::InitAtStartOfGame();

    CWanted::InitialiseStaticVariables();

    if (!FrontEndMenuManager.WantsToLoad)
    {
        TheCamera.Init();
        TheCamera.SetRwCamera(Scene.camera);
    }

    CSkidmarks::Clear();
    CWeather::Init();
    CCover::Init();
    CUserDisplay::Init();
    CMessages::Init();

    CRestart::Initialise();
    CPostEffects::ScriptResetForEffects();

    CWorld::bDoingCarCollisions = false;

    CHud::ReInitialise();

    CRadar::Initialise();

    CCarCtrl::ReInit();
    ThePaths.ReInit();

    CTimeCycle::Initialise(true);

    CPopCycle::Initialise();

    CDraw::SetFOV(INITIAL_FOV);

    CDraw::SetLODDistance(INITIAL_LOD_DISTANCE);
    currArea = AREA_MAIN_MAP;

    CPed::Initialise();

    CWeapon::InitialiseWeapons();

    CPopulation::Initialise();

    for (Int16 C = 0; C < WORLD_MAX_PLAYERS; C++)
        CWorld::Players[C].Clear();

    CWorld::PlayerInFocus = 0;

    CGlass::Init();
    gbLARiots = gbLARiots_NoPoliceCars = false;

    CMemoryMgr::PushMemId(0x13);
    CTheScripts::Init();
    LoadCodeOverlay("init.pm", _overlay_load);
    CMenuSystem::Initialise();
    CGangs::Initialise();
    CMemoryMgr::PopMemId();

    CTimer::Initialise();

    CClock::Initialise(CLOCK_DEFAULT_MS_PER_GAME_MINUTE);
    CTheCarGenerators::Init();

    CHeli::InitHelis();
    CMovingThings::Init();
    CDarkel::Init();

    CStats::Init();

    CGarages::Init_AfterRestart();
    CRoadBlocks::Init();
    CStreaming::DisableCopBikes(false);

    CSpecialFX::Init();
    CRopes::Init();
    CWaterCannons::Init();

    CDecisionMakerTypesFileLoader::ReStart();
    CVehicleRecording::Init();
    gFireManager.Init();
    g_interiorMan.Init();
    g_procObjMan.Init();
    g_waterCreatureMan.Init();
    CStreaming::RemoveInappropriatePedModels();

    AudioEngine.ResetStatistics();

    if (!FrontEndMenuManager.WantsToLoad)
    {
        CCranes::InitCranes();

        CTheScripts::StartTestScript();
        CTheScripts::Process();

        TheCamera.Process();
        CTrain::InitTrains();
    }

    CPad::GetPad(0)->Clear(true, true);
    CPad::GetPad(1)->Clear(true, true);
}

void CGame::ReloadIPLs()
{
}

// FAKEMATCH (#4398): from here to CanSeeWaterFromCurrArea the definitions are in Android's order (Game.cpp:461-1057),
// with three invented dead references (in TidyUpMemory, EmptyGameFunction and DrasticTidyUpMemory) that hold them the
// rounds the original's Game.obj shows (53c500..53c830, around the std::vector<const CTask *> instances; tpl, #3750
// 7258887293). PC's bodies have nothing of their own that could hold them.
void CGame::ShutDownForRestart()
{
    CVehicleRecording::ShutDown();

    CMovingThings::Shutdown();

    for (Int16 C = 0; C < WORLD_MAX_PLAYERS; C++)
        CWorld::Players[C].Clear();

    for (int32 i = 0; i < ZONES_VISITED_GRID_SIZE; i++)
    {
        for (int32 j = 0; j < ZONES_VISITED_GRID_SIZE; j++)
            CTheZones::ZonesVisited[i][j] = false;
    }

    CTheScripts::UndoBuildingSwaps();
    CTheScripts::UndoEntityInvisibilitySettings();

    g_interiorMan.Exit();

    g_procObjMan.Exit();

    g_waterCreatureMan.Exit();

    CRopes::Shutdown();
    CWorld::ClearForRestart();

    CGameLogic::ClearSkip(false);
    CTimer::Shutdown();

    CStreaming::ReInit();

    CRadar::RemoveRadarSections();

    FrontEndMenuManager.UnloadTextures();

    CSetPieces::Init();

    CConversations::Clear();
    CPedToPlayerConversations::Clear();

    CPedType::Shutdown();
    CSpecialFX::Shutdown();

    gFireManager.Shutdown();

    g_fx.Reset();
    g_breakMan.ResetAll();

    g_boneNodeMan.Reset();
    g_ikChainMan.Reset();

    CTheZones::ResetZonesRevealed();
    CEntryExitManager::ShutdownForRestart();
    CShopping::ShutdownForRestart();
    CTagManager::ShutdownForRestart();
    CStuntJumpManager::ShutdownForRestart();

    TidyUpMemory(true, false);

    CVehicle::ms_forceVehicleLightsOff = false;
}

void CGame::InitialiseWhenRestarting()
{
    CRGBA ScreenColor(255, 255, 255, 255);  // #4452: white, as an RGBA literal
    bool bWrongVersion;

    CTimer::Initialise();

    CEventScanner::m_sDeadPedWalkingTimer = 0;

    if (FrontEndMenuManager.WantsToLoad)
    {
        // Retail uses the same WantsToLoad value for the message guard and the choice at 0x00243124–0x0024312C.
        if (FrontEndMenuManager.WantsToLoad)
            FrontEndMenuManager.MessageScreen("FELD_WR", true, false);
        else
            FrontEndMenuManager.MessageScreen("RESTART", true, false);
    }

    if (FrontEndMenuManager.WantsToLoad)
    {
        LoadCodeOverlay("mc.pm", _overlay_load);
        CGenericGameStorage::RestoreForStartLoad();
        CStreaming::RemoveBigBuildings();
    }

    LoadCodeOverlay("init.pm", _overlay_load);
    ReInitGameObjectVariables();

    CTimeCycle::InitForRestart();
    CWeaponEffects::Init();
    CPlane::InitPlaneGenerationAndRemoval();

    if (FrontEndMenuManager.WantsToLoad)
    {
        LoadCodeOverlay("mc.pm", _overlay_load);
        FrontEndMenuManager.WantsToLoad = false;
        CGenericGameStorage::InitRadioStationPositionList();

        if (CGenericGameStorage::GenericLoad(bWrongVersion))
        {
            for (int32 i = 0; i < 35; i++)
                FrontEndMenuManager.MessageScreen("FESZ_LS", true, false);

            CGenericGameStorage::RestoreSavedScreenPosition();
            CTrain::InitTrains();
        }
        else
        {
            FrontEndMenuManager.DisplayLoadResultMessage(bWrongVersion);
            TheCamera.SetFadeColour(0, 0, 0);

            ShutDownForRestart();
            CTimer::Stop();
            CTimer::Initialise();
            FrontEndMenuManager.WantsToLoad = false;

            LoadCodeOverlay("init.pm", _overlay_load);
            ReInitGameObjectVariables();
            currLevel = LEVEL_GENERIC;
            bMissionPackGame = 0;
            CCollision::SortOutCollisionAfterLoad();
        }
    }

    CTimer::Update();
    LoadCodeOverlay("init.pm", _overlay_load);
    AudioEngine.ResetSoundEffects();
    AudioEngine.Restart();

    AudioEngine.SetAudioOutputMode(FrontEndMenuManager.m_PrefsAudioOutputMode);
    AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
    AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
    AudioEngine.SetBassEnhanceOnOff(FrontEndMenuManager.m_PrefsUseBass);
    AudioEngine.SetRadioAutoRetuneOnOff(FrontEndMenuManager.m_PrefsAutoRetune);
    AudioEngine.InitialiseRadioStationID(FrontEndMenuManager.m_PrefsRadioStation);
}

// Real name unknown. Spreads the model and pool memory relocation work across frames (0x002449A0).
void TidyUpMemoryPerFrame();

void CGame::Process()
{
    uint32 millisecondTimer;

    CPad::UpdatePads();
    TidyUpMemoryPerFrame();

    g_LoadMonitor.BeginFrame();

    millisecondTimer = CTimer::GetCurrentTimeInMilleseconds();
    CStreaming::Update();
    millisecondTimer = CTimer::GetCurrentTimeInMilleseconds() - millisecondTimer;

    CCutsceneMgr::Update();

    if (!CCutsceneMgr::IsCutsceneProcessing() && !CTimer::m_CodePause)
        FrontEndMenuManager.Process();

    CTheZones::Update();
    CCover::Update();
    CAudioZones::Update(false, TheCamera.GetPosition());

    CWindModifiers::Update();

    if (TIMER_NOT_PAUSED)
    {
        CSprite2d::SetRecipNearClip();
        CSprite2d::InitPerFrame();
        CFont::InitPerFrame();

        CCheat::DoCheats();

        CClock::Update();

        CWeather::Update();

        CMemoryMgr::PushMemId(0x13);
        CTheScripts::Process();
        CMemoryMgr::PopMemId();

        CCollision::Update();

        CMemoryMgr::PushMemId(0x1D);
        ThePaths.UpdateStreaming(false);
        CMemoryMgr::PopMemId();

        CTrain::UpdateTrains();

        CHeli::UpdateHelis();
        CDarkel::Update();

        CSkidmarks::Update();

        CGlass::Update();
        CWanted::UpdateEachFrame();
        CCreepingFire::Update();

        CSetPieces::Update();

        gFireManager.Update();

        if (millisecondTimer < GAME_STREAMING_BUSY_TIME)
        {
            millisecondTimer = CTimer::GetCurrentTimeInMilleseconds();
            CPopulation::Update(true);
            millisecondTimer = CTimer::GetCurrentTimeInMilleseconds() - millisecondTimer;
        }
        else
        {
            CPopulation::Update(false);
        }

        CWeapon::UpdateWeapons();

        if (!CCutsceneMgr::IsCutsceneRunning())
            CTheCarGenerators::Process();

        CCranes::UpdateCranes();

        CClouds::Update();

        CMovingThings::Update();
        CWaterCannons::Update();

        CUserDisplay::Process();

        CWorld::Process();

        // ME (#3296): libGTASA's eOldMode, eMode, TotalCarsOnMap, bCpraceActive and bHeist4Active are mobile's traffic
        // setting (MobileSettings MS_Traffic) and cprace/heist4 car density here (Android's text), which PC doesn't
        // have (rvn2, 2026-11-21)
        g_LoadMonitor.EndFrame();

        if (!CTimer::bSkipProcessThisFrame)
        {
            CPickups::Update();
            CCarCtrl::PruneVehiclesOfInterest();

            CGarages::Update();
            CEntryExitManager::Update();
            CStuntJumpManager::Update();
            CBirds::Update();

            CSpecialFX::Update();
            CRopes::Update();
        }

        CPostEffects::Update();

        CTimeCycle::Update();
        CPopCycle::Update();

        if (g_InterestingEvents.IsActive())
            g_InterestingEvents.ScanForNearbyEntities();

        TheCamera.Process();

        CCullZones::Update();

        // the PS2 has no CReplay: the PC's replay test/call here is gone
        {
            CGameLogic::Update();
            CGangWars::Update();
        }

        CConversations::Update();
        CPedToPlayerConversations::Update();

        CBridge::Update();

        CCoronas::DoSunAndMoon();
        CCoronas::Update();

        CShadows::UpdatePermanentShadows();

        CPlantMgr::Update(TheCamera.GetPosition());

        CMemoryMgr::PushMemId(0x14);
        CCustomBuildingRenderer::Update();
        if (millisecondTimer < GAME_STREAMING_BUSY_TIME)
            CCarCtrl::GenerateRandomCars();

        CRoadBlocks::GenerateRoadBlocks();
        CCarCtrl::RemoveDistantCars();
        CCarCtrl::RemoveCarsIfThePoolGetsFull();
        CMemoryMgr::PopMemId();

        CMemoryMgr::PushMemId(0x17);
        g_fx.Update(TheCamera.m_pRwCamera, CTimer::GetTimeStepInSeconds());
        CMemoryMgr::PopMemId();

        CMemoryMgr::PushMemId(0x19);
        g_breakMan.Update(CTimer::ms_fTimeStep);
        CMemoryMgr::PopMemId();

        CMemoryMgr::PushMemId(0x1A);
        g_interiorMan.Update();
        CMemoryMgr::PopMemId();

        CMemoryMgr::PushMemId(0x1B);
        g_procObjMan.Update();
        CMemoryMgr::PopMemId();

        CMemoryMgr::PushMemId(0x1C);
        g_waterCreatureMan.Update(CTimer::GetTimeStepInSeconds());
        CMemoryMgr::PopMemId();
    }

    CWaterLevel::PreRenderWater();
}

void CGame::GenerateTempPedAtStartOfNetworkGame()
{
}

// inlined into MoveColModelMemory on the PS2 (243810)
inline bool MoveMem(void **ppMem)
{
    void *pNewMem;

    if (*ppMem == NULL)
        return false;

    gNumMemMoved++;
    pNewMem = CMemoryMgr::MoveMemory(*ppMem);
    if (pNewMem != *ppMem)
    {
        *ppMem = pNewMem;
        return true;
    }
    return false;
}

bool MoveColModelMemory(CColModel &colModel, bool bQuit)
{
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    if (colModel.m_useSingleAlloc)
    {
        CCollisionData *pNewColData = (CCollisionData *)CMemoryMgr::MoveMemory(pColData);
        if (pNewColData != pColData)
        {
            s_native offset = (uint8 *)pNewColData - (uint8 *)pColData;
            colModel.m_pColData = pNewColData;

            if (pNewColData->m_pSphereArray)
                pNewColData->m_pSphereArray = (CColSphere *)((uint8 *)pNewColData->m_pSphereArray + offset);
            if (pNewColData->m_pBoxArray)
                pNewColData->m_pBoxArray = (CColBox *)((uint8 *)pNewColData->m_pBoxArray + offset);
            if (pNewColData->m_pLineArray)
                pNewColData->m_pLineArray = (CColLine *)((uint8 *)pNewColData->m_pLineArray + offset);
            if (pNewColData->m_pTriCompressedVectorArray)
                pNewColData->m_pTriCompressedVectorArray =
                    (CollisionVector *)((uint8 *)pNewColData->m_pTriCompressedVectorArray + offset);
            if (pNewColData->m_pTriangleArray)
                pNewColData->m_pTriangleArray = (CColTriangle *)((uint8 *)pNewColData->m_pTriangleArray + offset);

            if (pNewColData->m_pTrianglePlaneArray)
            {
                CLink<CCollisionData *> *pLink = pNewColData->GetLinkPtr();
                pLink->item = pNewColData;
            }
            pColData = pNewColData;
            if (bQuit)
                return true;
        }
    }
    else
    {
        if (MoveMem((void **)&pColData->m_pSphereArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pLineArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pBoxArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pTriCompressedVectorArray) && bQuit)
            return true;
        if (MoveMem((void **)&pColData->m_pTriangleArray) && bQuit)
            return true;
    }

    if (MoveMem((void **)&pColData->m_pTrianglePlaneArray) && bQuit)
        return true;

    return false;
}

// inlined into CGame::TidyUpMemory on the PS2 (2446f0), as TidyUpModelInfo2 is
inline RpGeometry *MoveGeometryMemory(RpGeometry *pGeom)
{
    RpGeometry *pNewGeom = (RpGeometry *)CMemoryMgr::MoveMemory(pGeom);
    s_native offset;

    if (pNewGeom != pGeom)
    {
        offset = (s_native)pNewGeom - (s_native)pGeom;

        if (pNewGeom->triangles)
            pNewGeom->triangles = (RpTriangle *)((s_native)pNewGeom->triangles + offset);
        if (pNewGeom->preLitLum)
            pNewGeom->preLitLum = (RwRGBA *)((s_native)pNewGeom->preLitLum + offset);
        if (pNewGeom->texCoords[0])
            pNewGeom->texCoords[0] = (RwTexCoords *)((s_native)pNewGeom->texCoords[0] + offset);
        if (pNewGeom->texCoords[1])
            pNewGeom->texCoords[1] = (RwTexCoords *)((s_native)pNewGeom->texCoords[1] + offset);
        pNewGeom->morphTarget->parentGeom = pNewGeom;
        return pNewGeom;
    }
    return NULL;
}

inline bool TidyUpModelInfo2(CEntity *pEntity, bool bQuit)
{
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->AsAtomicModelInfoPtr();
    if (pModelInfo == NULL)
        return false;

    RpAtomic *pLodAtomic;
    RpAtomic *pAtomic = (RpAtomic *)pEntity->GetRwObject();
    if (pModelInfo->GetNumRefs() > 1)
        return false;

    pLodAtomic = pModelInfo->GetAtomic();
    RpGeometry *pGeom = MoveGeometryMemory(pLodAtomic->geometry);
    if (pGeom)
    {
        if (pAtomic->geometry == pLodAtomic->geometry)
            pAtomic->geometry = pGeom;
        pLodAtomic->geometry = pGeom;
        if (bQuit)
            return true;
    }
    return false;
}

// The PS2's (244410) moves memory about as Vice City's does: it drops the collision and the big buildings while the
// largest free block stays under 250000 bytes, and loads them back after; its guard is a static
void CGame::DrasticTidyUpMemory(bool bWait)
{
    static bool bInsideFunction;
    bool bRemovedCollision = false;
    bool bRemovedBigBuildings = false;

    if (bInsideFunction)
        return;
    bInsideFunction = true;

    TidyUpMemory(true, bWait);

    if (CMemoryMgr::GetLargestFreeBlock() < 250000)
    {
        CColStore::RemoveAllCollision();
        bRemovedCollision = true;
        TidyUpMemory(true, bWait);
    }

    if (CMemoryMgr::GetLargestFreeBlock() < 250000)
    {
        CStreaming::RemoveBigBuildings();
        bRemovedBigBuildings = true;
        TidyUpMemory(true, bWait);
    }

    if (bRemovedCollision)
        CColStore::LoadCollision(FindPlayerCoors(), true);
    if (bRemovedBigBuildings)
        CStreaming::RequestBigBuildings(TheCamera.GetPosition());
    CStreaming::LoadAllRequestedModels(false);

    bInsideFunction = false;
}

// 0x243BA0 (name invented): a moved geometry's DMA chain (its tags' qword pointers, the DMA's tag ids in bits 28-30
// and qword counts in the low half) has its ref tags' addresses moved by Offset too; 0 once one is. It stops at
// an end, ret or refe tag
int RelocateDmaChain(uint32 *pTag, s_native Offset)
{
    int bDone = false;
    int bNoRefs = true;

    do
    {
        uint32 Tag = pTag[0];
        uint32 Qwc = Tag & 0xFFFF;

        switch ((Tag >> 28) & 7)
        {
        case 0:  // refe
            bDone = true;
            break;
        case 1:  // cnt: the tag and its data
            pTag += (Qwc + 1) * 4;
            break;
        case 2:  // next
        case 4:  // refs
        case 5:  // call
            break;
        case 3:  // ref
            pTag[1] += Offset;
            bNoRefs = false;
            pTag += 4;
            break;
        case 6:  // ret
            bDone = true;
            break;
        case 7:  // end
            bDone = true;
            break;
        }
    } while (!bDone);

    return bNoRefs;
}

// the RenderWare PS2 driver's plugin offsets the PS2's memory moving reads (names invented): the mesh cache in each
// geometry (plugin 0x50f, registered at 396e78) and the sky driver's raster extension, whose first word counts the
// DMA's references to the raster's pixels
extern RwInt32 meshCacheGeometryOffset;
extern RwInt32 skyRasterExt;

// 0x243C40 (name invented): a native geometry's instanced meshes move, those no DMA packet is using (their
// PS2All header's refCnt), with their DMA chain's data kept quadword aligned and its ref tags moved with it
bool MoveGeometryInstanceMemory(RpGeometry *pGeom, bool bQuit)
{
    RwUInt32 i;

    if (!(pGeom->flags & rpGEOMETRYNATIVE))
        return false;

    RwMeshCache *pMeshCache = *(RwMeshCache **)((RwUInt8 *)pGeom + meshCacheGeometryOffset);
    if (pMeshCache == NULL)
        return false;

    for (i = 0; i < pMeshCache->lengthOfMeshesArray; i++)
    {
        RwResEntry **ppEntry = &pMeshCache->meshes[i];
        if (*ppEntry == NULL)
            continue;

        rwPS2AllResEntryHeader *pHeader = (rwPS2AllResEntryHeader *)(*ppEntry + 1);
        if (pHeader->refCnt > 0)
            continue;

        void *pData = pHeader->data;
        if (pData == NULL)
        {
            RwResEntry *pNewEntry = (RwResEntry *)CMemoryMgr::MoveMemory(*ppEntry);
            if (*ppEntry != pNewEntry)
            {
                *ppEntry = pNewEntry;
                if (bQuit)
                    return true;
            }
        }

        RwResEntry *pNewEntry = (RwResEntry *)CMemoryMgr::MoveMemory(*ppEntry, &pData, 64);
        if (pNewEntry != *ppEntry)
        {
            *ppEntry = pNewEntry;
            pHeader = (rwPS2AllResEntryHeader *)(*ppEntry + 1);
            s_native offset = (RwUInt8 *)pData - (RwUInt8 *)pHeader->data;
            pHeader->data = (RwUInt128 *)pData;
            RelocateDmaChain((uint32 *)pHeader->data, offset);
            if (bQuit)
                return true;
        }
    }

    return false;
}

// 0x243DA0 (name as Vice City's): an atomic's geometry's materials list, morph target, meshes and instance data
bool MoveAtomicMemory(RpAtomic *pAtomic, bool bQuit)
{
    RpMeshHeader *pOldMesh;
    RpGeometry *pGeom = pAtomic->geometry;

    if (MoveMem((void **)&pGeom->matList.materials) && bQuit)
        return true;

    RpMorphTarget *pMorphTarget = (RpMorphTarget *)CMemoryMgr::MoveMemory(pGeom->morphTarget);
    if (pMorphTarget != pGeom->morphTarget)
    {
        s_native offset = (RwUInt8 *)pMorphTarget - (RwUInt8 *)pGeom->morphTarget;
        pGeom->morphTarget = pMorphTarget;
        if (pGeom->morphTarget->verts)
            pGeom->morphTarget->verts = (RwV3d *)((RwUInt8 *)pGeom->morphTarget->verts + offset);
        if (pGeom->morphTarget->normals)
            pGeom->morphTarget->normals = (RwV3d *)((RwUInt8 *)pGeom->morphTarget->normals + offset);
        if (bQuit)
            return true;
    }

    pOldMesh = pGeom->mesh;
    if (MoveMem((void **)&pGeom->mesh))
    {
        RpMesh *pMesh;
        int32 i;
        s_native offset = (RwUInt8 *)pGeom->mesh - (RwUInt8 *)pOldMesh;
        pMesh = (RpMesh *)(pGeom->mesh + 1);
        for (i = 0; i < pGeom->mesh->numMeshes; i++, pMesh++)
        {
            if (pMesh->indices)
                pMesh->indices = (RwImVertexIndex *)((RwUInt8 *)pMesh->indices + offset);
        }
        if (bQuit)
            return true;
    }

    return MoveGeometryInstanceMemory(pGeom, bQuit);
}

// 0x243F70 (name as Vice City's): a clump's atomics' callback, which stops at the first move when given a flag
RpAtomic *MoveAtomicMemoryCB(RpAtomic *pAtomic, void *pData)
{
    if (pData)
    {
        if (MoveAtomicMemory(pAtomic, true))
        {
            *(bool *)pData = true;
            return NULL;
        }
    }
    else
        MoveAtomicMemory(pAtomic, false);
    return pAtomic;
}

// 0x243FD0 (name as Vice City's): a model's collision, atomic or clump atomics, and a ped's hit collision
bool TidyUpModelInfo(CBaseModelInfo *pModelInfo, bool bQuit)
{
    if (pModelInfo->HasColModel() && pModelInfo->DoesItOwnTheColModel())
    {
        if (MoveColModelMemory(pModelInfo->GetColModel(), bQuit))
            return true;
    }

    RwObject *pRwObject = pModelInfo->GetRwObject();
    if (pRwObject)
    {
        if (RwObjectGetType(pRwObject) == rpATOMIC)
        {
            if (MoveAtomicMemory((RpAtomic *)pRwObject, bQuit))
                return true;
        }
        if (RwObjectGetType(pRwObject) == rpCLUMP)
        {
            bool bMoved = false;
            if (bQuit)
                RpClumpForAllAtomics((RpClump *)pRwObject, MoveAtomicMemoryCB, &bMoved);
            else
                RpClumpForAllAtomics((RpClump *)pRwObject, MoveAtomicMemoryCB, NULL);
            if (bMoved)
                return true;
        }
    }

    if (pModelInfo->GetModelType() == MI_TYPE_PED)
    {
        CPedModelInfo *pPedModelInfo = (CPedModelInfo *)pModelInfo;
        if (pPedModelInfo->GetHitColModel() && MoveColModelMemory(*pPedModelInfo->GetHitColModel(), bQuit))
            return true;
    }

    return false;
}

// 0x244130 (name as Vice City's): a texture's raster's pixels move, unless they're its own or the DMA is using them;
// the DMA tags at its start (a qword apart, up to the first's address) have their addresses moved with them
RwTexture *MoveTextureMemoryCB(RwTexture *pTexture, void *pData)
{
    RwRaster *pRaster = pTexture->raster;
    RwInt32 *pRasterExt = (RwInt32 *)((RwUInt8 *)pRaster + skyRasterExt);

    if (pRaster->originalPixels)
    {
        if (pRaster->originalPixels == pRaster->cpPixels)
            return pTexture;
        if (*pRasterExt)
            return pTexture;
        if (pRaster->privateFlags & 0x1E)
            return pTexture;

        uint32 *apAddresses[12];
        int32 numAddresses;
        RwUInt8 *pTag = pRaster->originalPixels;
        apAddresses[0] = (uint32 *)(pTag + 4);
        for (pTag += 64, numAddresses = 1; pTag < (RwUInt8 *)*apAddresses[0]; pTag += 64, numAddresses++)
        {
            apAddresses[numAddresses] = (uint32 *)(pTag + 4);
            if (*apAddresses[numAddresses] < (uint32)pRaster->originalPixels || *apAddresses[numAddresses] > 0x8000000)
                break;
        }

        gNumMemMoved++;
        RwUInt8 *pNewPixels = (RwUInt8 *)CMemoryMgr::MoveMemory(pRaster->originalPixels);
        if (pNewPixels != pRaster->originalPixels)
        {
            s_native offset = pNewPixels - pRaster->originalPixels;
            for (int32 i = 0; i < numAddresses; i++)
            {
                apAddresses[i] += offset >> 2;
                *apAddresses[i] += offset;
            }
            pRaster->cpPixels += offset;
            if (pRaster->palette)
                pRaster->palette += offset;
            pRaster->originalPixels = pNewPixels;

            if (pData)
            {
                *(bool *)pData = true;
                return NULL;
            }
        }
    }
    return pTexture;
}

// The PS2's (244530) moves the textures (but the fonts'), the animations, the models and the buildings' and dummies'
// geometry, as Vice City's does
void CGame::TidyUpMemory(bool bMoveTextures, bool bWait)
{
    int32 i;

    CMemoryMgr::SetRestrictMemoryMove(false);

    if (bMoveTextures)
    {
        if (bWait)
        {
            for (i = 0; i < 2; i++)
            {
                (RwCameraBeginUpdate)(Scene.camera);
                (RwCameraEndUpdate)(Scene.camera);
                RwCameraShowRaster(Scene.camera, NULL, 0);
            }
        }

        int32 fontsSlot = CTxdStore::FindTxdSlot("fonts");
        for (i = 0; i < TXDSTORE_SIZE; i++)
        {
            if (CTxdStore::IsValidSlot(i) && i != fontsSlot)
            {
                RwTexDictionary *pTxd = CTxdStore::GetTxd(i);
                if (pTxd)
                    RwTexDictionaryForAllTextures(pTxd, MoveTextureMemoryCB, NULL);
            }
        }
    }

    for (i = 0; i < NUM_ANIMATIONS; i++)
    {
        CAnimBlendHierarchy *pHier = CAnimManager::GetAnimation(i);
        if (pHier)
            pHier->MoveMemory();
    }

    for (i = 0; i < NUM_MODEL_INFOS; i++)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo)
            TidyUpModelInfo(pModelInfo, false);
    }

    CBuildingPool &buildingPool = CPools::GetBuildingPool();
    for (i = buildingPool.GetSize(); i--;)
    {
        CBuilding *pBuilding = buildingPool.GetSlot(i);
        if (pBuilding && pBuilding->GetRwObject())
            TidyUpModelInfo2(pBuilding, false);
    }

    CDummyPool &dummyPool = CPools::GetDummyPool();
    for (i = dummyPool.GetSize(); i--;)
    {
        CDummy *pDummy = dummyPool.GetSlot(i);
        if (pDummy && pDummy->GetRwObject())
            TidyUpModelInfo2(pDummy, false);
    }

    CMemoryMgr::SetRestrictMemoryMove(true);
}

void TidyUpMemoryPerFrame()
{
    static int32 modelIndex;
    static int32 animationIndex;
    static int32 textureIndex;
    static int32 buildingIndex;
    static int32 dummyIndex;

    gNumMemMoved = 0;
    RwTexDictionary *pTextureDictionary = NULL;

    int32 i;
    for (i = 0; i < 10; i++)
    {
        CBaseModelInfo *pModelInfo;
        do
        {
            pModelInfo = CModelInfo::GetModelInfo(modelIndex++);
            if (modelIndex >= NUM_MODEL_INFOS)
                modelIndex = 0;
        } while (pModelInfo == NULL);

        TidyUpModelInfo(pModelInfo, false);
    }

    for (i = 0; i < 10; i++)
    {
        CBuildingPool &buildingPool = CPools::GetBuildingPool();
        int32 attempts = 0;
        CBuilding *pBuilding;
        do
        {
            pBuilding = buildingPool.GetSlot(buildingIndex++);
            if (buildingIndex >= buildingPool.GetSize())
                buildingIndex = 0;

            if (++attempts > 1000)
            {
                pBuilding = NULL;
                break;
            }
        } while (!pBuilding || !pBuilding->GetRwObject());

        if (!pBuilding)
            break;

        TidyUpModelInfo2(pBuilding, false);
    }

    for (i = 0; i < 10; i++)
    {
        CDummyPool &dummyPool = CPools::GetDummyPool();
        int32 attempts = 0;
        CDummy *pDummy;
        do
        {
            pDummy = dummyPool.GetSlot(dummyIndex++);
            if (dummyIndex >= dummyPool.GetSize())
                dummyIndex = 0;

            if (++attempts > 1000)
            {
                pDummy = NULL;
                break;
            }
        } while (!pDummy || !pDummy->GetRwObject());

        if (!pDummy)
            break;

        TidyUpModelInfo2(pDummy, false);
    }

    for (i = 0; i < 3; i++)
    {
        if (gNumMemMoved > 80)
            break;

        int32 attempts = 0;
        do
        {
            // Retail retains the previous dictionary when this slot is empty (0x00244DD0).
            if (CTxdStore::IsValidSlot(textureIndex))
                pTextureDictionary = CTxdStore::GetTxd(textureIndex);

            textureIndex++;
            if (textureIndex >= TXDSTORE_SIZE)
                textureIndex = 0;

            if (++attempts > 1000)
                break;
        } while (pTextureDictionary == NULL);

        if (!pTextureDictionary)
            break;

        RwTexDictionaryForAllTextures(pTextureDictionary, MoveTextureMemoryCB, NULL);
    }

    CAnimBlendHierarchy *pHierarchy;
    do
    {
        pHierarchy = CAnimManager::GetAnimation(animationIndex++);
        if (animationIndex >= NUM_ANIMATIONS)
            animationIndex = 0;
    } while (pHierarchy == NULL);

    pHierarchy->MoveMemory();
}

// PC-only stub with no name or use in any source (was FAKEMATCH #2911; closed as unimprovable, maintainer 2026-11-19)
// EmptyGameFunction is written as a free function with an invented name: nothing in the exe
// refers to it, so its class, name and parameters are unknown, and only its address puts it here.
void EmptyGameFunction() // real name unknown: an empty function nothing calls (was sub_53C530)
{
    if (0)
        CGame::CanSeeOutSideFromCurrArea();  // FAKEMATCH (#4398)
}

bool CGame::CanSeeOutSideFromCurrArea()
{
    return currArea == AREA_MAIN_MAP;
}

bool CGame::CanSeeWaterFromCurrArea()
{
    return currArea == AREA_MAIN_MAP || currArea == AREA_STRIP_CLUB;
}

bool CGame::Shutdown()
{
    g_breakMan.Exit();
    g_interiorMan.Exit();
    g_procObjMan.Exit();
    g_waterCreatureMan.Exit();

    D3DPoolsSetEnabled(0);
    ShutdownStencilShadows();

    CPlantMgr::Shutdown();
    CGrassRenderer::Shutdown();

    CRopes::Shutdown();
    CVehicleRecording::ShutDown();

    CTrain::Shutdown();

    CBirds::Shutdown();

    CSpecialFX::Shutdown();
    CGarages::Shutdown();

    CStuntJumpManager::Shutdown();
    CMovingThings::Shutdown();

    CWeapon::ShutdownWeapons();
    CPedType::Shutdown();

    for (Int32 C = 0; C < WORLD_MAX_PLAYERS; C++)
    {
        if (CWorld::Players[C].pPed)
        {
            CWorld::Remove(CWorld::Players[C].pPed);
            delete CWorld::Players[C].pPed;
            CWorld::Players[C].pPed = NULL;
        }
        CWorld::Players[C].Clear();
    }

    CRenderer::Shutdown();
    CWorld::ShutDown();

    CEntryExitManager::Shutdown();

    g_fx.Exit();

    g_boneNodeMan.Exit();
    g_ikChainMan.Exit();

    g_realTimeShadowMan.Exit();

    CModelInfo::ShutDown();
    CAnimManager::Shutdown();
    CCutsceneMgr::Shutdown();
    CVehicleModelInfo::DeleteVehicleColourTextures();
    CVehicleModelInfo::ShutdownEnvironmentMaps();
    CRadar::Shutdown();
    CStreaming::Shutdown();
    CTxdStore::GameShutdown();

    CCollision::Shutdown();

    CWaterLevel::Shutdown();

    CClouds::Shutdown();
    CShadows::Shutdown();
    CCoronas::Shutdown();
    CSkidmarks::Shutdown();
    CWeaponEffects::Shutdown();
    CTimeCycle::Shutdown();
    CCover::CleanUpForShutdown();

    CPedGroups::CleanUpForShutDown();
    CTaskSequences::CleanUpForShutdown();

    CInformGroupEventQueue::Flush();
    CInformFriendsEventQueue::Flush();

    CPools::ShutDown();

    CCarFXRenderer::Shutdown();

    CCustomBuildingRenderer::Shutdown();

    CVehicleModelInfo::ShutdownLightTexture();

    CVehicle::Shutdown();

    CCarFXRenderer::Shutdown();

    CCustomCarPlateMgr::Shutdown();
    CCustomRoadsignMgr::Shutdown();

    CHud::ReInitialise();

    CTxdStore::RemoveTxdSlot(gameTxdSlot);

    CTxdStore::RemoveTxdSlot(CTxdStore::FindTxdSlot("particle"));

    CTaskSimpleFight::Shutdown();
    CTaskSimpleClimb::Shutdown();
    CPedAttractor::Shutdown();
    CTheScripts::Shutdown();

    CMBlur::MotionBlurClose();
    CdStreamRemoveImages();
    D3DPoolsClear();

    return true;
}
