// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include "../Animation/AnimManagerData.h"
#include "../Collision/ColModel.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"

class CAutomobile;
class CCopPed;
class CEntity;
class CObject;
class CPad;
class CPed;
class CPedClothesDesc;
class CPlayerPed;
class CPtrList;
class CTrain;
class CVehicle;
class CWanted;
struct RpAtomic;
struct RwTexture;

class CPlayerPedData
{
public:
    CWanted *m_Wanted;  // 0x00
    CPedClothesDesc *m_pClothes;  // 0x04
    CCopPed *m_ArrestingOfficer;  // 0x08
    CVector2D m_vecFightMovement;  // 0x0c
    float m_moveBlendRatio;  // 0x14
    float m_fSprintEnergy;  // 0x18
    float m_fSprintControlCounter;  // 0x1c
    int8 m_nChosenWeapon;  // 0x20
    uint8 m_nCarDangerCounter;  // 0x21
    int32 m_nStandStillTimer;  // 0x24
    uint32 m_nHitAnimDelayTimer;  // 0x28
    float m_fAttackButtonCounter;  // 0x2c
    class CAutomobile *m_pDangerCar;  // 0x30
    uint32 m_bStoppedMoving : 1;  // 0x34
    uint32 m_bAdrenaline : 1;
    uint32 m_bHaveTargetSelected : 1;
    uint32 m_bFreeAiming : 1;
    uint32 bCanBeDamaged : 1;
    uint32 bAllMeleeAttackPtsBlocked : 1;
    uint32 m_JustBeenSnacking : 1;
    uint32 m_bRequireHandleBreath : 1;
    uint32 m_GroupStuffDisabled : 1;
    uint32 m_GroupAlwaysFollow : 1;
    uint32 m_GroupNeverFollow : 1;
    uint32 m_bInVehicleDontAllowWeaponChange : 1;
    uint32 m_bRenderWeapon : 1;
    Int32 m_PlayerGroup;  // 0x38
    UInt32 m_AdrenalineEndTime;  // 0x3c
    UInt8 m_nDrunkenness;  // 0x40
    Bool8 m_bFadeDrunkenness;  // 0x41
    UInt8 m_nDrugLevel;  // 0x42
    UInt8 m_nScriptLimitToGangSize;  // 0x43
    float m_fBreath;  // 0x44
    AssocGroupId m_MeleeWeaponAnimReferenced;  // 0x48
    AssocGroupId m_MeleeWeaponAnimReferencedExtra;  // 0x4c
    float m_fFPSMoveHeading;  // 0x50
    float m_fLookPitch;  // 0x54
    float m_fSkateBoardSpeed;  // 0x58
    float m_fSkateBoardLean;  // 0x5c
    RpAtomic *m_pSpecialAtomic;  // 0x60
    float m_fGunSpinSpeed;  // 0x64
    float m_fGunSpinAngle;  // 0x68
    UInt32 m_LastTimeFiring;  // 0x6c
    uint32 m_nTargetBone;  // 0x70
    CVector m_vecTargetBoneOffset;  // 0x74
    UInt32 m_busFaresCollected;  // 0x80
    bool m_bPlayerSprintDisabled;  // 0x84
    bool m_bDontAllowWeaponChange;  // 0x85
    bool m_bForceInteriorLighting;  // 0x86
    // the PS2's are bytes (PC: UInt16), stored with sb by SetInitialState (0x265D60): the rest is 4 bytes
    // nearer the start than PC's, to 0xa8 (CPlayerInfo::pRemoteVehicle at 0xac)
    UInt8 m_DPadDownPressedInMilliseconds;  // 0x87
    UInt8 m_DPadUpPressedInMilliseconds;  // 0x88
    int8 m_wetness;  // 0x89
    bool8 m_playersGangActive;  // 0x8a
    uint8 m_waterCoverPerc;  // 0x8b
    float m_waterHeight;  // 0x8c
    uint32 m_FireHSMissilePressedTime;  // 0x90
    CEntity *m_LastHSMissileTarget;  // 0x94
    Int32 m_nModelIndexOfLastBuildingShot;  // 0x98
    uint32 m_LastHSMissileLOSTime : 31;  // 0x9c
    uint32 m_bLastHSMissileLOS : 1;
    CPed *m_pCurrentProstitutePed;  // 0xa0
    CPed *m_pLastProstituteShagged;  // 0xa4
    CPlayerPedData();
    ~CPlayerPedData();
    void AllocateData();
    void SetInitialState();
    void DeAllocateData();
};

class CPlayerCrossHair
{
public:
    bool bActivated;  // 0x0
    float TargetX;  // 0x4
    float TargetY;  // 0x8
    void SwitchCrossHairOn();
    void SwitchCrossHairOff() { bActivated = false; }
    void Update(Int32 PlayerIndex, CPad *pPad);
    void Render(Int32 PlayerIndex);
};

// m_skinName's length, and the highest score (Score, DisplayScore)
#define PLAYER_SKIN_NAME_LEN 32  // real name unknown
#define PLAYER_MAX_SCORE 999999999  // real name unknown
// MakePlayerSafe's ExtinguishRange from the phones, a restart, a cutscene and the scripts: every fire on the map
#define PLAYER_SAFE_EXTINGUISH_RANGE 10000.0f  // real name unknown
// Process's stunt records: how long a stunt may break off and go on, and the shortest two-wheel, wheelie and
// stoppie that set a record, in milliseconds
#define PLAYER_STUNT_GRACE_TIME 500  // real name unknown
#define PLAYER_TWO_WHEELS_MIN_RECORD_TIME 2000  // real name unknown
#define PLAYER_WHEELIE_MIN_RECORD_TIME 5000  // real name unknown
#define PLAYER_STOPPIE_MIN_RECORD_TIME 2000  // real name unknown
// hunger: after this many game hours without eating the player loses fat (and, a day later, muscle) each hour
#define PLAYER_HUNGRY_HOURS 48  // real name unknown
#define PLAYER_HUNGRY_MUSCLE_DELAY_HOURS 24  // real name unknown
#define PLAYER_HUNGRY_STAT_LOSS 25.0f  // real name unknown
// the upside-down checks in a row (two each when fully upside down) that set the player's car on fire
#define PLAYER_MAX_UPSIDE_DOWN_CHECKS 6  // real name unknown

// The PS2's is 0x1bc bytes (World.cpp's static initialiser constructs CWorld::Players[2] at that size), with a
// CColModel at 0xb0 (the constructor at 0x260370 constructs it), as III's m_ColModel: what follows is 0x2c bytes further
// on than PC's (0x190 bytes). PC has no bGetOject: m_skinName follows CrossHair.
class CPlayerInfo
{
public:
    // PlayerState: playing, or why the player is being restarted. From the DWARF: an anonymous enum in the
    // original's CPlayerInfo (player.h line 204)
    enum
    {
        PLAYERSTATE_PLAYING,
        PLAYERSTATE_HASDIED,
        PLAYERSTATE_HASBEENARRESTED,
        PLAYERSTATE_FAILEDMISSION,
        PLAYERSTATE_LEFTGAME,
    };
    CPlayerPed *pPed;  // 0x00
    CPlayerPedData PlayerPedData;  // 0x04
    CVehicle *pRemoteVehicle;  // 0xac
    CColModel m_ColModel;  // 0xb0: the PS2's (III's name)
    CVehicle *pSpecCar;  // 0xe0
    Int32 Score;  // 0xe4
    Int32 DisplayScore;  // 0xe8
    Int32 CollectablesPickedUp;  // 0xec
    Int32 TotalNumCollectables;  // 0xf0
    UInt32 nLastBumpPlayerCarTimer;  // 0xf4
    UInt32 TaxiTimer;  // 0xf8
    UInt32 vehicle_time_counter;  // 0xfc
    Bool8 bTaxiTimerScore;  // 0x100
    Bool8 m_bTryingToExitCar;  // 0x101
    CVehicle *pLastTargetVehicle;  // 0x104
    UInt8 PlayerState;  // 0x108
    bool bAfterRemoteVehicleExplosion;  // 0x109
    bool bCreateRemoteVehicleExplosion;  // 0x10a
    bool bFadeAfterRemoteVehicleExplosion;  // 0x10b
    UInt32 TimeOfRemoteVehicleExplosion;  // 0x10c
    UInt32 LastTimeEnergyLost;  // 0x110
    UInt32 LastTimeArmourLost;  // 0x114
    UInt32 LastTimeBigGunFired;  // 0x118
    UInt32 TimesUpsideDownInARow;  // 0x11c
    UInt32 TimesStuckInARow;  // 0x120
    UInt32 nCarTwoWheelCounter;  // 0x124
    float fCarTwoWheelDist;  // 0x128
    UInt32 nCarLess3WheelCounter;  // 0x12c
    UInt32 nBikeRearWheelCounter;  // 0x130
    float fBikeRearWheelDist;  // 0x134
    UInt32 nBikeFrontWheelCounter;  // 0x138
    float fBikeFrontWheelDist;  // 0x13c
    UInt32 nTempBufferCounter;  // 0x140
    UInt32 nBestCarTwoWheelsTimeMs;  // 0x144
    float fBestCarTwoWheelsDistM;  // 0x148
    UInt32 nBestBikeWheelieTimeMs;  // 0x14c
    float fBestBikeWheelieDistM;  // 0x150
    UInt32 nBestBikeStoppieTimeMs;  // 0x154
    float fBestBikeStoppieDistM;  // 0x158
    UInt16 CarDensityForCurrentZone;  // 0x15c
    float RoadDensityAroundPlayer;  // 0x160
    UInt32 TimeOfLastCarExplosionCaused;  // 0x164
    Int32 ExplosionMultiplier;  // 0x168
    Int32 HavocCaused;  // 0x16c
    Int16 TimeLastEaten;  // 0x170
    float CurrentChaseValue;  // 0x174
    bool DoesNotGetTired;  // 0x178
    bool FastReload;  // 0x179
    bool FireProof;  // 0x17a
    UInt8 MaxHealth;  // 0x17b
    UInt8 MaxArmour;  // 0x17c
    bool bGetOutOfJailFree;  // 0x17d
    bool bFreeHealthCare;  // 0x17e
    bool bCanDoDriveBy;  // 0x17f
    UInt8 m_nBustedAudioStatus;  // 0x180
    UInt16 m_nLastBustMessageNumber;  // 0x182
    CPlayerCrossHair CrossHair;  // 0x184
    char m_skinName[PLAYER_SKIN_NAME_LEN];  // 0x190
    RwTexture *m_pSkinTexture;  // 0x1b0
    bool m_bParachuteReferenced;  // 0x1b4
    uint32 m_nRequireParachuteTimer;  // 0x1b8
    CPlayerInfo();
    void Clear();
    void Process(Int32 PlayerNumber);
    bool IsPlayerInRemoteMode();
    void FindClosestCarSectorList(CPtrList &list, CPed *pPed, float MinX, float MinY, float MaxX, float MaxY,
                                  float *pCloseness, CVehicle **ppClosestVehicle);
    void EvaluateCarPosition(CEntity *pEntity, CPed *pPed, float Distance, float *pCloseness,
                             CVehicle **ppClosestVehicle);
    CObject *FindObjectToSteal(CPed *pPed);
    CVector GetSpeed();
    CVector GetPos();
    Bool8 IsRestartingAfterDeath();
    Bool8 IsRestartingAfterArrest();
    Bool8 IsRestartingAfterMissionFailed();
    bool Save();
    bool Load();
    void KillPlayer();
    void ArrestPlayer();
    void WorkOutEnergyFromHunger();
    void PlayerFailedCriticalMission();
    void CancelPlayerEnteringCars(CVehicle *pSpecificCar);
    void MakePlayerSafe(bool bSafeState, float ExtinguishRange);
    void BlowUpRCBuggy(bool bCauseExplosion);
    // libGTASA's DWARF declares this (player.h:355); no libGTASA unit defines it: a payment (PC #3499)
    void AwardMoneyForExplosion(CVehicle *);
    void SetPlayerSkin(const char *pSkinName);
    void LoadPlayerSkin();
    void DeletePlayerSkin();
    // libGTASA's DWARF declares these (player.h:360-361); no libGTASA unit defines them: a payment (PC #3499)
    void ResetHavocCaused();
    Int32 ReturnHavocCaused();
    void AddHealth(Int32 Amount);
    void SetLastTargetVehicle(CVehicle *pTargetVehicle);
    CVehicle *GetLastTargetVehicle() const { return pLastTargetVehicle; }
    void StreamParachuteWeapon(bool bAllowParachute);
    void GivePlayerParachute();
};

// Only FindPlayerPed's default is Android's (its player.h has no other): the others' are a convenience the maintainer
// asked for (PC #3358, 2026-11-19), -1 being the local player and false what nearly every FindPlayerVehicle call
// passes. A default argument changes nothing cl generates, as the caller still pushes the value.
CVector FindPlayerCoors(Int32 Player = -1);
const CVector &FindPlayerSpeed(Int32 Player = -1);
CVehicle *FindPlayerVehicle(Int32 Player = -1, bool bReturnRemoteVehicle = false);
CEntity *FindPlayerEntity(Int32 Player = -1);
CTrain *FindPlayerTrain(Int32 Player = -1);
CPlayerPed *FindPlayerPed(Int32 Player = -1);
CWanted *FindPlayerWanted(Int32 Player = -1);
const CVector &FindPlayerCentreOfWorld(Int32 Player = -1);
const CVector &FindPlayerCentreOfWorld_NoSniperShift(Int32 Player);
CVector FindPlayerCentreOfWorldForMap(Int32 Player = -1);
float FindPlayerHeading(Int32 Player = -1);
float FindPlayerHeight();
