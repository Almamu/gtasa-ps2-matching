#include "AEExplosionAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"

float gfExplosionFrequencyVariations[AE_EXPLOSION_NUM_FREQUENCY_VARIATIONS] = {1.12f, 1.0f, 0.88f};

// The numbers left bare in this file (#4452) are Android's literals too: the layers' roll-offs (2, 4 and 7.5, the
// distant one's 12, which is also the distance its volume falls off over), the distant layer's 3 dB less, the 0.06
// frequency variance, and the 1.18921f pitch up of one side's distant layer (three semitones near enough, but not the
// same float as AE_SEMITONES_UP_3)

void CAEExplosionAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB)
{
    Int8 ExplosionFrequencyIndex;
    float fEventVolume, fDistance, fNormalisedDistance, fDistVolume;
    float fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    CVector vRelativePosition;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CAESound LocalSound;

    if (AudioEvent == AUDIO_EVENT_EXPLOSION)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS))
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
        else
        {
            fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

            ExplosionFrequencyIndex = (m_nLastExplosionFrequencyIndex + 1) % AE_EXPLOSION_NUM_FREQUENCY_VARIATIONS;
            m_nLastExplosionFrequencyIndex = ExplosionFrequencyIndex;

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this,
                                  vPosition, fEventVolume, 2.0f,
                                  gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0,
                                  SOUND_REQUEST_UPDATES, 0.06f, 0);
            AESoundManager.RequestNewSound(&LocalSound);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_MAIN_L, this,
                                  vPosition, fEventVolume, 4.0f,
                                  gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0,
                                  SOUND_REQUEST_UPDATES, 0.06f, 0);
            AESoundManager.RequestNewSound(&LocalSound);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_LOWBEE_L, this,
                                  vPosition, fEventVolume, 7.5f,
                                  gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0,
                                  SOUND_REQUEST_UPDATES, 0.06f, 0);
            AESoundManager.RequestNewSound(&LocalSound);

            CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vPosition);
            fDistance = vRelativePosition.Magnitude();
            fNormalisedDistance = fDistance / 12.0f;
            fDistVolume = fEventVolume + CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance);

            if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                fFrequencyScalingFactorL = gfExplosionFrequencyVariations[ExplosionFrequencyIndex] * 1.18921f;
                fFrequencyScalingFactorR = gfExplosionFrequencyVariations[ExplosionFrequencyIndex];
            }
            else
            {
                fFrequencyScalingFactorL = gfExplosionFrequencyVariations[ExplosionFrequencyIndex];
                fFrequencyScalingFactorR = gfExplosionFrequencyVariations[ExplosionFrequencyIndex] * 1.18921f;
            }

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this,
                                  vLeft, fDistVolume - 3.0f, 12.0f, fFrequencyScalingFactorL, 1.0f, 0,
                                  SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT,
                                  0.0f, 0);
            AESoundManager.RequestNewSound(&LocalSound);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this,
                                  vRight, fDistVolume - 3.0f, 12.0f, fFrequencyScalingFactorR, 1.0f, 0,
                                  SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT,
                                  0.0f, 0);
            AESoundManager.RequestNewSound(&LocalSound);
        }
    }
}

void CAEExplosionAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float fOldEmittedVolume;

    if (PlayTime > 0)
    {
        if ((fOldEmittedVolume = pSound->GetEmittedVolume()) > 0.0f)
        {
            pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 1.0f, 0.0f));
        }
    }
}
