#include "AEWeatherAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AETwinLoopSoundManager.h"
#include "../Core/Game.h"
#include "../Maths/Maths.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"

// the weather's own tags for its sounds (CAESound::SetAudioEvent), which UpdateParameters tests: GameAudioEvents'
// values, but not its names (AddAudioEvent's AUDIO_EVENT_THUNDER is one); real names unknown: named as Android's
// AEWeatherAudioEntity.cpp, where the weather sound tags are likewise local to this file
#define AE_WEATHER_SOUND_THUNDER_NEAR 1
#define AE_WEATHER_SOUND_THUNDER_DISTANT 2
#define AE_WEATHER_SOUND_CITY_NOISE 3

CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundL;
CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundR;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's AEWeatherAudioEntity.cpp has 87 of their 87 values as literals too,
// and no name is known for them, so they stay numbers (PC #4452).

void CAEWeatherAudioEntity::StaticReset()
{
    m_sfRainVolume = AE_VOLUME_SILENT;

    if (m_sRainSoundL.GetCurrentlyInUse())
        m_sRainSoundL.StopSoundAndForget();
    if (m_sRainSoundR.GetCurrentlyInUse())
        m_sRainSoundR.StopSoundAndForget();
}

// The PS2's (0x598970): no wind sounds of its own, and the drops' other positions made where they're used
void CAEWeatherAudioEntity::Service()
{
    Int16 RainDropSoundID;
    float fNewRainVolume, fRainDropVolume;
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CVector vRainDropPosition;
    CAESound newSound;

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_CITY_NOISE, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this,
                                    vLeft65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1005, 0.0f, 0);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);

                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this,
                                    vRight65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1025, 0.0f, 50);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }
    }

    if (CWeather::Rain <= 0.0f || CCullZones::PlayerNoRain() || CCullZones::CamNoRain() || CGame::currArea)
        fNewRainVolume = AE_VOLUME_SILENT;
    else
    {
        // MAX and MIN as macros here and at the two steps below: libGTASA's rows 205, 217 and 219 have no column for
        // the compare (written out, each compare adds one)
        m_sfRainVolume = MAX(m_sfRainVolume, -50.0f);
        // the PS2's volume follows the rain itself (0x598b54)
        fNewRainVolume = m_pAudioEventVolumes[AUDIO_EVENT_RAIN] + CMaths::Log10(CWeather::Rain) * 20.0f;
    }

    if (fNewRainVolume < m_sfRainVolume)
        m_sfRainVolume = MAX(m_sfRainVolume - 0.5f, fNewRainVolume);
    else if (fNewRainVolume > m_sfRainVolume)
        m_sfRainVolume = MIN(m_sfRainVolume + 0.5f, fNewRainVolume);

    if (fNewRainVolume == AE_VOLUME_SILENT && m_sfRainVolume <= -50.0f)
    {
        m_sfRainVolume = AE_VOLUME_SILENT;

        if (m_sRainSoundL.GetCurrentlyInUse())
            m_sRainSoundL.StopSoundAndForget();
        if (m_sRainSoundR.GetCurrentlyInUse())
            m_sRainSoundR.StopSoundAndForget();
    }
    else
    {
        if (!m_sRainSoundL.GetCurrentlyInUse())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundL.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINSHORT, SND_GENRL_RAIN_RAINLONG, this,
                                     65, 350, 0, 0);
            m_sRainSoundL.PlayTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }
        else
        {
            m_sRainSoundL.UpdateTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundL.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + -15.0f + CAEAudioUtility::GetRandomNumberInRange(-6.0f, 6.0f);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vLeft65;
                else
                    vRainDropPosition = CVector(-0.906f, -0.423f, 0.0f);

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this,
                                    vRainDropPosition, fRainDropVolume, 1.0f, 1.0f, 1.0f, 0,
                                    0, 0.0f, 0);
                newSound.SetEnvironment(3);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }

        if (!m_sRainSoundR.GetCurrentlyInUse())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundR.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINLONG, SND_GENRL_RAIN_RAINSHORT, this,
                                     65, 350, 50, 50);
            m_sRainSoundR.PlayTwinLoopSound(vRight65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }
        else
        {
            m_sRainSoundR.UpdateTwinLoopSound(vRight65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundR.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + -15.0f + CAEAudioUtility::GetRandomNumberInRange(-6.0f, 6.0f);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vRight65;
                else
                    vRainDropPosition = CVector(0.906f, -0.423f, 0.0f);

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this,
                                    vRainDropPosition, fRainDropVolume, 1.0f, 1.0f, 1.0f, 0,
                                    0, 0.0f, 0);
                newSound.SetEnvironment(3);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }
    }
}

// The PS2 reads this pitch cycle from 0x64A5B0.
static const float gfThunderFrequencyVariations[3] = {1.15f, 1.0f, 0.85f};

float CAEWeatherAudioEntity::m_sfRainVolume = AE_VOLUME_SILENT;
Int16 CAEWeatherAudioEntity::m_snLastRainDropSoundID = SND_GENRL_RAIN_DROP01;

// The PS2 updates the near thunder envelope and fades city noise (0x599060).
void CAEWeatherAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    UInt32 FadeInMs;
    float fEventVolume, fLinearVolume;

    if (PlayTime <= 0)
        return;

    if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_THUNDER_NEAR)
    {
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_THUNDER] +
                       CMaths::Log10(0.25f + CWeather::LightningDuration * 0.75f / 20.0f) * 20.0f;
        FadeInMs = (1 - CWeather::LightningDuration / 20) * 500 + 100;

        if (PlayTime <= FadeInMs)
            pSound->SetEmittedVolume(fEventVolume + CMaths::Log10((float)PlayTime / FadeInMs) * 20.0f);
        else if (PlayTime <= FadeInMs + 200 && fEventVolume > 0.0f)
        {
            fLinearVolume = CMaths::Pow(10.0f, fEventVolume / 20.0f);
            pSound->SetEmittedVolume(
                CMaths::Log10(fLinearVolume + (1.0f - fLinearVolume) * (PlayTime - FadeInMs) / 200.0f) * 20.0f);
        }
        else
            pSound->SetEmittedVolume(MIN(fEventVolume, 0.0f));
    }
    else if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_CITY_NOISE)
    {
        if (CGame::currArea == AREA_MAIN_MAP)
        {
            const float fOldEmittedVolume = pSound->GetEmittedVolume();
            const float fCityVolume = m_pAudioEventVolumes[AUDIO_EVENT_CITY_NOISE];
            if (fOldEmittedVolume < fCityVolume)
                pSound->SetEmittedVolume(MIN(fOldEmittedVolume + 0.3f, fCityVolume));
        }
        else
        {
            const float fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume > -50.0f)
                pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 0.3f, -50.0f));
            else
                pSound->StopSoundAndForget();
        }
    }
}

void CAEWeatherAudioEntity::VirtualChannelSoundAllocated(Int16, CAESound *)
{
}

// The PS2 queues both near and distant stereo thunder in the explosion bank (0x5993D0).
void CAEWeatherAudioEntity::AddAudioEvent(tAudioEvent AudioEvent)
{
    Int8 ThunderFrequencyIndex;
    float fEventVolume;
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CAESound LocalSound;

    if (AudioEvent != AUDIO_EVENT_THUNDER)
        return;

    if (CGame::currArea != AREA_MAIN_MAP || CCullZones::PlayerNoRain() || CCullZones::CamNoRain())
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] +
                   20.0f * CMaths::Log10(0.25f + CWeather::LightningDuration * 0.75f / 20.0f);

    ThunderFrequencyIndex = (m_nLastThunderFrequencyIndex + 1) % 3;
    m_nLastThunderFrequencyIndex = ThunderFrequencyIndex;

    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this,
                          vLeft65, AE_VOLUME_SILENT, 1.0f,
                          gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0, 7,
                          0.0f, 0);
    LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
    AESoundManager.RequestNewSound(&LocalSound);
    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this,
                          vRight65, AE_VOLUME_SILENT, 1.0f,
                          gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0, 7, 0.0f, 0);
    LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
    AESoundManager.RequestNewSound(&LocalSound);

    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this,
                          vLeft65, fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                          gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0,
                          7, 0.0f, 0);
    LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
    AESoundManager.RequestNewSound(&LocalSound);
    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this,
                          vRight65, fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                          gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0, 7, 0.0f,
                          0);
    LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
    AESoundManager.RequestNewSound(&LocalSound);
}
