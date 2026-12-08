#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "AETwinLoopSoundManager.h"
#include "../Core/dma.h"

class CAESound;
class CEntity;
class CPed;
class CPhysical;

// 0x15c bytes on PC, laid out as Android has it (m_bInitialised at 0x7c, m_ShirtFlapTwinLoopSound at 0xa8,
// m_pWindRushSound at 0x150): CPed has it at 0x138 and m_PedSpeechAudioEntity at 0x294. The PS2's is 0x170 (CPed:
// 0x134 to 0x2a4), with members PC hasn't got (names unknown): its CPed constructor stores -1 after each jet pack
// sound's NULL (0xa0, 0xa8, 0xb0, so the twin loop is at 0xb4), the twin loop is 4 bytes longer, and the wind rush
// sound has one too (0x164: Initialise, 0x55C990). They're the sounds' virtual channels (VirtualChannelSoundAllocated,
// 0x55C890)
class CAEPedAudioEntity : public CAEAudioEntity
{
    Bool8 m_bInitialised;
    short m_nLastSwimSplashSoundID;
    UInt32 m_nLastSwimWakeTriggerTimeMs;
    float m_fCurrentJetPackThrustVolume;
    float m_fCurrentJetPackGasVolume;
    float m_fCurrentJetPackRoarVolume;
    float m_fCurrentJetPackRoarFrequency;
    CPed *m_pParentPed;
    Bool8 m_bJetPackOn;
    CAESound *m_pJetPackThrustSound;
    Int16 m_nPS2JetPackThrustChannel;
    CAESound *m_pJetPackGasSound;
    Int16 m_nPS2JetPackGasChannel;
    CAESound *m_pJetPackRoarSound;
    Int16 m_nPS2JetPackRoarChannel;
    CAETwinLoopSoundEntity m_ShirtFlapTwinLoopSound;
    CAESound *m_pWindRushSound;
    Int16 m_nPS2WindRushChannel;
    float m_fCurrentWindRushVolume;
    float m_fCurrentShirtFlapVolume;
public:
    // One line in the original (line 48), assignments in this order: the stores' columns 37, 60 and 91 are the `=`s of
    // m_pParentPed, m_bInitialised and m_pJetPackThrustSound (arm64 keeps the order in CPed's constructor). The PS2's
    // -1s are where its CPed constructor stores them
    CAEPedAudioEntity()
    {
        m_pParentPed = NULL;
        m_bInitialised = false;
        m_pJetPackThrustSound = NULL;
        m_nPS2JetPackThrustChannel = -1;
        m_pJetPackGasSound = NULL;
        m_nPS2JetPackGasChannel = -1;
        m_pJetPackRoarSound = NULL;
        m_nPS2JetPackRoarChannel = -1;
    }
    ~CAEPedAudioEntity() {}
    void AddAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency,
                       CPhysical *pTargetPhysical, UInt8 TargetSurfaceType, tAudioEvent SecondaryAudioEvent,
                       UInt32 PlayDelayMs);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
    virtual void VirtualChannelSoundAllocated(Int16 VirtualChannel, CAESound *pSound);  // PS2 only
    void Service();
    void TurnOnJetPack();
    void TurnOffJetPack();
    void UpdateJetPack(float fThrust, float fAngle);
    void StopJetPackSound();
    static void StaticInitialise();
    void Initialise(CEntity *pPed);
    void Terminate();
    Bool8 IsInitialised() { return m_bInitialised; }
private:
    void HandleFootstepEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency,
                             UInt8 ForcedSurfaceType);
    void HandleSkateEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency);
    void HandleLandingEvent(tAudioEvent AudioEvent);
    void HandlePedSwing(tAudioEvent AudioEvent, tAudioEvent SecondaryAudioEvent, UInt32 PlayDelayMs);
    void HandlePedHit(tAudioEvent AudioEvent, CPhysical *pTargetPhysical, UInt8 TargetSurfaceType,
                      float fVolumeOffsetdB, UInt32 PlayDelayMs);
    void HandlePedJacked(tAudioEvent AudioEvent);
    void HandleSwimSplash(tAudioEvent AudioEvent);
    void HandleSwimWake(tAudioEvent AudioEvent);
    void PlayWindRush(float fVolume, float fFrequency);
    void PlayShirtFlap(float fVolume, float fFrequency);
};
