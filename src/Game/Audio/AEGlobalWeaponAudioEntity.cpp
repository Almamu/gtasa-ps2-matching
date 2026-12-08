#include "AEGlobalWeaponAudioEntity.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup, before AudioEngine.h's handlingMgr.h constants (84c540)
#include "../Core/Camera.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AudioEngine.h"
#include "PC/GameAudioEvents.h"
#include "../Core/Physical.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Renderer/weather.h"

float gfRocketFrequencyVariations[3] = {1.08f, 1.0f, 0.92f};

CAESound *pFogHorn;
CAESound *pWaterfall[3];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's AEGlobalWeaponAudioEntity.cpp has 27 of their 27 values as literals
// too, and no name is known for them, so they stay numbers (#4452).

void CAEGlobalWeaponAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    if (PlayTime == -1)
    {
        if (pSound == pFogHorn)
        {
            pFogHorn = NULL;
        }
        else
        {
            for (int i = 0; i < 3; i++)
            {
                if (pSound == pWaterfall[i])
                {
                    pWaterfall[i] = NULL;
                    break;
                }
            }
        }
    }
}

void CAEGlobalWeaponAudioEntity::PickAmbientGunFire(Int32 &GunShots, eWeaponType &Weapon, Int32 &Delay)
{
    switch (CAEAudioUtility::GetRandomNumberInRange(0, 1))
    {
    case 0:
        GunShots = CAEAudioUtility::GetRandomNumberInRange(4, 14);
        Weapon = WEAPONTYPE_AK47;
        Delay = CAEAudioUtility::GetRandomNumberInRange(90, 350);
        break;
    case 1:
        GunShots = CAEAudioUtility::GetRandomNumberInRange(2, 4);
        Weapon = WEAPONTYPE_PISTOL;
        Delay = CAEAudioUtility::GetRandomNumberInRange(500, 1200);
        break;
    }
}

void CAEGlobalWeaponAudioEntity::ProjectileFire(eWeaponType WeaponType, CPhysical *pParentPhysical,
                                                tAudioEvent AudioEvent)
{
    int8 MissileFrequencyIndex;
    float fEventVolume = (float)m_pAudioEventVolumes[AudioEvent];

    switch (WeaponType)
    {
    case WEAPONTYPE_ROCKET:
    case WEAPONTYPE_ROCKET_HS:
        MissileFrequencyIndex = (m_nLastMissileFrequencyIndex + 1) % 3;

        m_nLastMissileFrequencyIndex = MissileFrequencyIndex;

        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
            return;
        }

        // the PS2 adds -8 (0x598378)
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_ROCKET_LAUNCH, this,
                                pParentPhysical->GetPosition(), -8.0f + fEventVolume, 3.0f,
                                gfRocketFrequencyVariations[MissileFrequencyIndex], 1.0f, 0, 0x80, 0.02f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        AESoundManager.RequestNewSound(&ScratchSound);

        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
        {
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
            return;
        }

        ScratchSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this,
                                pParentPhysical->GetPosition(), fEventVolume, 3.0f,
                                1.25f * gfRocketFrequencyVariations[MissileFrequencyIndex], 1.0f, 0, 0x80, 0.02f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        AESoundManager.RequestNewSound(&ScratchSound);
        break;
    }
}

// the PS2's only plays the ambient gunfire (no fog horn or waterfall: its State is 0 or 1), static, with a static
// physical for the shots (its guard at 0x1a00($gp), 0x598490) in place of PC's m_pGunFirePhysical
void CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire()
{
    static CPhysical GunFirePhysical;
    static Int32 State = 0;
    static Int32 GunShots;
    static eWeaponType Weapon;
    static Int32 Delay, LastTime = CTimer::GetTimeInMilliseconds();
    CVector playerPos;
    float fMag;

#define AE_AMBIENT_SOUND_DUE() EVERY_N_FRAMES(1024)
    // State: 0 idle (starts ambient gunfire in LA), 1 gunfire
    switch (State)
    {
    case 0:
        if (CWeather::WeatherRegion == WEATHERREGION_LA)
        {
            if (AE_AMBIENT_SOUND_DUE())
            {
                GunFirePhysical.SetPosition(TheCamera.GetPosition());
                float Angle = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
                float Dist = CGeneral::GetRandomNumberInRange(40.0f, 80.0f);
                GunFirePhysical.GetPosition().x += Dist * CMaths::Cos(Angle);
                GunFirePhysical.GetPosition().y += Dist * CMaths::Sin(Angle);
                GunFirePhysical.GetPosition().z = CMaths::Min(GunFirePhysical.GetPosition().z, 20.0f);
                State = 1;
                PickAmbientGunFire(GunShots, Weapon, Delay);
            }
        }
        break;
    case 1:
        if (LastTime + Delay <= CTimer::GetTimeInMilliseconds())
        {
            playerPos = FindPlayerCoors();
            playerPos -= GunFirePhysical.GetPosition();
            fMag = playerPos.Magnitude();

            if (fMag <= 24.0f)
            {
                State = 0;
            }
            else
            {
                GunFirePhysical.SetType(ENTITY_TYPE_NOTINPOOLS);
                AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, Weapon, &GunFirePhysical);
                GunShots--;
                if (GunShots == 0)
                {
                    if (CGeneral::GetRandomNumberInRange(0, 100) < 40)
                        PickAmbientGunFire(GunShots, Weapon, Delay);
                    else
                        State = 0;
                }
                else
                {
                    switch (Weapon)
                    {
                    case WEAPONTYPE_AK47:
                        Delay = CAEAudioUtility::GetRandomNumberInRange(90, 450);
                        break;
                    case WEAPONTYPE_PISTOL:
                        Delay = CAEAudioUtility::GetRandomNumberInRange(500, 1200);
                        break;
                    default:
                        break;
                    }
                }
            }
            LastTime = CTimer::GetTimeInMilliseconds();
        }
        break;
    }
}

void CAEGlobalWeaponAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, eWeaponType WeaponType,
                                               CPhysical *pParentPhysical)
{
    if (pParentPhysical)
    {
        switch (AudioEvent)
        {
        case AUDIO_EVENT_WEAPON_FIRE:
        case AUDIO_EVENT_WEAPON_FIRE_PLANE:
            WeaponFire(WeaponType, pParentPhysical, AudioEvent);
            break;
        case AUDIO_EVENT_WEAPON_RELOAD_A:
        case AUDIO_EVENT_WEAPON_RELOAD_B:
            WeaponReload(WeaponType, pParentPhysical, AudioEvent);
            break;
        case AUDIO_EVENT_PROJECTILE_FIRE:
            ProjectileFire(WeaponType, pParentPhysical, AudioEvent);
            break;
        }
    }
}

