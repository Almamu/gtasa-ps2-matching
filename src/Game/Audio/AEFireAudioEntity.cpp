#include "AEFireAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"

float gfFireFrequencyVariations[AE_FIRE_NUM_FREQUENCY_VARIATIONS] = {1.16f, 1.08f, 1.0f, 0.92f, 0.84f};

// The numbers left bare in this file (PC #4452) are Android's literals too: the sounds' volumes in dB (the whoosh's
// fade down to -30, the thrust 17 below the event's volume and rising to 3 above it, the city noise 20 above), their
// roll-offs and pitches, and the water's 0.06 frequency variance

Int8 CAEFireAudioEntity::m_snLastFireFrequencyIndex;

void CAEFireAudioEntity::Initialise(FxSystem_c *pParent)
{
    m_pParentEffectSystem = pParent;

    m_nPS2FireSoundChannel = -1;
    m_pFireSound = NULL;
    m_nPS2FireSound2Channel = -1;
    m_pFireSound2 = NULL;
}

void CAEFireAudioEntity::Terminate()
{
    if (m_pFireSound)
    {
        m_pFireSound->StopSoundAndForget();
        m_pFireSound = NULL;
    }
    else if (m_nPS2FireSoundChannel >= 0)
    {
        AESoundManager.CancelVirtualChannelSound(m_nPS2FireSoundChannel);
        m_nPS2FireSoundChannel = -1;
    }

    if (m_pFireSound2)
    {
        m_pFireSound2->StopSoundAndForget();
        m_pFireSound2 = NULL;
    }
    else if (m_nPS2FireSound2Channel >= 0)
    {
        AESoundManager.CancelVirtualChannelSound(m_nPS2FireSound2Channel);
        m_nPS2FireSound2Channel = -1;
    }

    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

    m_pParentEffectSystem = NULL;
}

void CAEFireAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
    switch (AudioEvent)
    {
    case AUDIO_EVENT_FIRE_HYDRANT:
        // the PS2's also waits for the channels to be free (0x5998C4)
        if (m_pParentEffectSystem && m_nPS2FireSoundChannel == -1 && !m_pFireSound && m_nPS2FireSound2Channel == -1 &&
            !m_pFireSound2)
            PlayWaterSounds(AudioEvent, vPosition);
        break;
    case AUDIO_EVENT_SMOKE_FLARE:
    case AUDIO_EVENT_TEARGAS:
    case AUDIO_EVENT_HELI_DUST:
        break;
    default:
        if (m_pParentEffectSystem && m_nPS2FireSoundChannel == -1 && !m_pFireSound)
            PlayFireSounds(AudioEvent, vPosition);
        break;
    }
}

#define AE_FIRE_SOUND_STEP(step) (step)

void CAEFireAudioEntity::VirtualChannelSoundAllocated(Int16 VirtualChannel, CAESound *pSound)
{
    if (VirtualChannel == m_nPS2FireSoundChannel)
    {
        if (pSound)
        {
            m_pFireSound = pSound;
            m_nPS2FireSoundChannel = -1;
        }
        else
            m_nPS2FireSoundChannel = -1;
    }
    if (VirtualChannel == m_nPS2FireSound2Channel)
    {
        if (pSound)
        {
            m_pFireSound2 = pSound;
            m_nPS2FireSound2Channel = -1;
        }
        else
            m_nPS2FireSound2Channel = -1;
    }
}

void CAEFireAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float fOldEmittedVolume;
    RwMatrix mFireMatrix;

    if (PlayTime > 0)
    {
        if (m_pParentEffectSystem)
        {
            m_pParentEffectSystem->GetCompositeMatrix(&mFireMatrix);
            pSound->SetPosition(mFireMatrix.pos);
        }

        if (pSound->GetAudioEvent() == AE_FIRE_EVENT_IGNITION_RISE)
        {
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume < pSound->GetClientVariable())
                pSound->SetEmittedVolume(
                    MIN(fOldEmittedVolume + AE_FIRE_SOUND_STEP(2.0f), pSound->GetClientVariable()));
            else
                pSound->SetAudioEvent(AE_FIRE_EVENT_IGNITION_FADE);
        }
        else if (pSound->GetAudioEvent() == AE_FIRE_EVENT_IGNITION_FADE)
        {
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume > -30.0f)
                pSound->SetEmittedVolume(fOldEmittedVolume - AE_FIRE_SOUND_STEP(0.75f));
            else
                pSound->StopSoundAndForget();
        }
        else if (pSound->GetAudioEvent() == AE_FIRE_EVENT_WATER_NOISE)
        {
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
                pSound->SetEmittedVolume(AE_VOLUME_SILENT);
        }
        else if (pSound->GetAudioEvent() == AE_FIRE_EVENT_WATER)
        {
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume > AE_VOLUME_SILENT)
                    pSound->SetEmittedVolume(fOldEmittedVolume - AE_FIRE_SOUND_STEP(1.0f));
            }
        }
    }
    // the PS2's doesn't forget its sounds when they end (0x599B68)
}

void CAEFireAudioEntity::PlayFireSounds(tAudioEvent AudioEvent, CVector &vPosition)
{
    Int8 FireFrequencyIndex;
    float fEventVolume;
    CAESound LocalSound;

    FireFrequencyIndex = (m_snLastFireFrequencyIndex + 1) % AE_FIRE_NUM_FREQUENCY_VARIATIONS;
    m_snLastFireFrequencyIndex = FireFrequencyIndex;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_FIRE_LOOP, this, vPosition, fEventVolume,
                          2.0f, gfFireFrequencyVariations[FireFrequencyIndex], 1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    m_nPS2FireSoundChannel = AESoundManager.RequestNewSound(&LocalSound);  // the PS2 keeps the virtual channel

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
    {
        // the rise's volume first, the thrust's 20 below it (0x599C74)
        float fRiseVolume = fEventVolume + 3.0f;
        LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this,
                              vPosition, fRiseVolume + -20.0f, 2.0f,
                              gfFireFrequencyVariations[FireFrequencyIndex] * 0.6f, 1.0f, 0, SOUND_REQUEST_UPDATES,
                              0.0f, 0);
        LocalSound.SetAudioEvent(AE_FIRE_EVENT_IGNITION_RISE);
        LocalSound.SetClientVariable(fRiseVolume);
        AESoundManager.RequestNewSound(&LocalSound);
    }
    else
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
}

void CAEFireAudioEntity::PlayWaterSounds(tAudioEvent AudioEvent, CVector &vPosition)
{
    float fEventVolume;
    CAESound LocalSound;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this,
                          vPosition, fEventVolume, 2.0f, 0.75f, 0.6f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetAudioEvent(AE_FIRE_EVENT_WATER);
    // 0x3d75c290, one ulp above 0.06f
    LocalSound.SetFrequencyVariance(0.060000002f);
    m_nPS2FireSoundChannel = AESoundManager.RequestNewSound(&LocalSound);

    LocalSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this,
                          vPosition, fEventVolume + 20.0f, 2.0f, 1.78f, 0.6f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    LocalSound.SetFrequencyVariance(0.060000002f);
    LocalSound.SetAudioEvent(AE_FIRE_EVENT_WATER_NOISE);
    m_nPS2FireSound2Channel = AESoundManager.RequestNewSound(&LocalSound);
}
