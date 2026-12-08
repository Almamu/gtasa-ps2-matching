// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "AETwinLoopSoundManager.h"
#include "../Core/dma.h"

class CAESound;

class CAEFrontendAudioEntity : public CAEAudioEntity
{
    Bool8 m_bWakeupAmplifierEventTriggered;
    Int8 m_nLoadingTrackIndex;
    Int16 m_nLastRetuneSoundID;
    Int16 m_BulletPassCount;
    Int16 m_BulletPassBank;
    UInt32 m_LastPickupEventFrame;
    UInt32 m_LastPartMissionCompleteEventFrame;
    UInt32 m_LastBulletPassEventFrame;
    UInt32 m_nResprayStartTimeMs;
    UInt32 m_nLastFrontendTimerCountTimeMs;
    // PS2 only, name unknown: the wake up sound's virtual channel, where AddAudioEvent keeps RequestNewSound's result
    // (0x55B1A8)
    Int16 m_nPS2WakeupAmplifierChannel;
    CAESound *m_pWakeupAmplifierSound;
    CAETwinLoopSoundEntity m_RadioTuneSound;
    CAETwinLoopSoundEntity m_RadioTuneSoundInPause;
public:
    CAEFrontendAudioEntity() {}
    ~CAEFrontendAudioEntity() {}
    void Initialise();
    void Terminate();
    void Reset();
    Bool8 IsLoadingTuneActive();
    void AddAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
    virtual void VirtualChannelSoundAllocated(Int16 VirtualChannel, CAESound *pSound);  // PS2 only
    Bool8 IsRadioTuneSoundActive();
};
