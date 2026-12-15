// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEStreamThread.h"
#include "IOPAudioRPC.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include <windows.h>
#include <mmsystem.h>
#include <prerelease/dsound.h>

// windows.h defines this as a macro, which would rename PlaySound below
#ifdef PlaySound
#undef PlaySound
#endif

extern "C" int DelayThread(int usec);

class CAEAudioChannel;
class CAEMP3BankLoader;
class CAEStreamingChannel;
class CAETrackLoader;

// real name unknown: named from its use in CAEAudioHardware::PlaySound and RescaleChannelVolumes, the bits of
// m_nRequestedChannelSoundFlagsList: CAESoundManager::Service ORs them from the CAESound getters of the same names
// (Android has the numbers; was 0x1, 0x2, 0x4, 0x8, 0x10, 0x40, 0x80, 0x100 and 0x200; 0x100, GetForcedFront's, is
// never tested). AE_CHANNEL_STREAM, which picks the stream fader, is set only by the track managers' SetChannelFlags and
// Initialise's streaming channel (was 0x20)
#define AE_CHANNEL_FRONT_END 0x1
#define AE_CHANNEL_UNCOMPRESSABLE 0x2
#define AE_CHANNEL_UNDUCKABLE 0x4
#define AE_CHANNEL_START_PERCENTAGE 0x8
#define AE_CHANNEL_MUSIC_MASTERED 0x10
#define AE_CHANNEL_STREAM 0x20
#define AE_CHANNEL_ROLLED_OFF 0x40
#define AE_CHANNEL_SMOOTH_DUCKING 0x80
#define AE_CHANNEL_FORCED_FRONT 0x100
#define AE_CHANNEL_FRONT_END_UNPAUSABLE 0x200  // both CAESound's front end and unpausable

// the physical channels sounds play on: the PS2's 48 (PC's 64, Android's 30). Real name unknown: Android has the literal
#define AE_NUM_PHYSICAL_CHANNELS IOP_AUDIO_NUM_CHANNELS  // real name unknown
// the bank slots whose sounds' headrooms are kept (the IOP module has more). Real name unknown
#define AE_NUM_HEADROOM_BANK_SLOTS 46  // real name unknown

// The PS2's: the channels are the IOP sound module's (IOPAUDIO.IRX), driven by one RPC a frame (Service). The requests
// build up in m_pRequests, and m_pStatus is the module's state as of the last RPC. Members from the code (0x5576E0-
// 0x5594B0 and the init overlay's Initialise), with Android's names where Android has the member
class CAEAudioHardware
{
public:
    Bool8 m_bInitialised;  // 0x000
private:
    Bool8 m_bEffectsLoadingDisabled;  // 0x001
    Bool8 m_abChannelInvertPhase[AE_NUM_PHYSICAL_CHANNELS];  // 0x002: name invented
    Bool8 m_abChannelForceFront[AE_NUM_PHYSICAL_CHANNELS];  // 0x032: name invented
    // name invented: the module's headrooms have been taken since the last RPC (Service clears it)
    Bool8 m_bStatusSynced;  // 0x062
    Bool8 m_bLoudestFrontendSoundWasSmoothDucking;  // 0x063
    Bool8 m_bLoudestOverallSoundWasSmoothDucking;  // 0x064
    UInt16 m_nRequestedChannelSoundFlagsList[AE_NUM_PHYSICAL_CHANNELS];  // 0x066
    // name invented: how the channels are panned, 0 mono, 1 stereo, 2 surround (CAudioEngine's 0x580DC0 sets it for
    // the front end)
    Int8 m_nAudioOutputMode;  // 0x0C6
    Int16 m_aSoundHeadrooms[AE_NUM_HEADROOM_BANK_SLOTS][IOP_AUDIO_MAX_SOUNDS];  // 0x0C8: name invented
    UInt16 m_nAvailableChannels;  // 0x9088
    UInt16 m_ClientChannelAllocationList[AE_NUM_PHYSICAL_CHANNELS];  // 0x908A
    // names invented: each channel's last angle (-1 for none yet) and volumes, which its panning turns from
    int m_anChannelAngles[AE_NUM_PHYSICAL_CHANNELS];  // 0x90EC
    int m_anChannelLeftVolumes[AE_NUM_PHYSICAL_CHANNELS];  // 0x91AC
    int m_anChannelRightVolumes[AE_NUM_PHYSICAL_CHANNELS];  // 0x926C
    float m_fRequestedChannelVolumeList[AE_NUM_PHYSICAL_CHANNELS];  // 0x932C
    float m_fLinearChannelVolumeList[AE_NUM_PHYSICAL_CHANNELS];  // 0x93EC
    float m_fMusicMasterScalingFactor;  // 0x94AC
    float m_fEffectsMasterScalingFactor;  // 0x94B0
    float m_fMusicFaderScalingFactor;  // 0x94B4
    float m_fEffectsFaderScalingFactor;  // 0x94B8
    float m_fStreamFaderScalingFactor;  // 0x94BC
    float m_fNonStreamFaderScalingFactor;  // 0x94C0
    float m_fLoudestFrontendSoundVolumeLastFrame;  // 0x94C4
    float m_fLoudestOverallSoundVolumeLastFrame;  // 0x94C8
    CVector m_aChannelPositions[AE_NUM_PHYSICAL_CHANNELS];  // 0x94CC: name invented
    sceSifClientData m_RpcClient;  // 0x970C: name invented
    tIOPAudioRPCData *m_pRequests;  // 0x9734: name invented
    tIOPAudioRPCData *m_pStatus;  // 0x9738: name invented

public:
    // empty on the PS2, where Initialise sets everything up: AEAudioHardwarePS2.cpp's static initialiser (0x65AD30)
    // is empty
    CAEAudioHardware() {}
    ~CAEAudioHardware() {}
    Bool8 Initialise();
    void Service();
    void Terminate();
    UInt16 GetNumAvailableChannels();
    Int16 AllocateChannels(UInt16 NumChannels);
    // PS2 only, name invented (0x557720): m_nAudioOutputMode
    void SetAudioOutputMode(Int8 Mode);
    void SetMusicMasterScalingFactor(float fScalingFactor);
    void SetEffectsMasterScalingFactor(float fScalingFactor);
    void SetMusicFaderScalingFactor(float fScalingFactor);
    void SetEffectsFaderScalingFactor(float fScalingFactor);
    void SetStreamFaderScalingFactor(float fScalingFactor);
    void SetNonStreamFaderScalingFactor(float fScalingFactor);
    float GetEffectsFaderScalingFactor();
    void DisableEffectsLoading();
    void EnableEffectsLoading();
    void GetChannelPlayTimes(Int16 ClientHandle, Int16 *pPlayTimes);
    void GetBeatInfo(tBeatInfo *pComplexBeatInfo);
    void PauseAllSounds();
    void ResumeAllSounds();
    float GetEffectsMasterScalingFactor();
    float GetMusicMasterScalingFactor();
    float GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID);
    void GetVirtualChannelSoundLengths(Int16 *pSoundLengths);
    void GetVirtualChannelSoundLoopStartTimes(Int16 *pSoundLoopStartTimes);
    int GetTrackPlayTime();  // the PS2's long is 64 bits: callers pass it on as an int unconverted (0x559AB4)
    int GetTrackLengthMs();  // an int on the PS2, like GetTrackPlayTime: stored unconverted (0x55993C)
    int GetActiveTrackID();
    int GetPlayingTrackID();
    void LoadSoundBank(UInt16 BankID, Int16 BankSlotID);
    Bool8 IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID);
    UInt8 GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID);
    void LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    Bool8 IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    UInt8 GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    // the PS2's takes no frequency (0x558240: CAECutsceneTrackManager::StartTrackPlayback and CAESoundManager::Service
    // pass none), and its flags are unsigned (zero-extended for the start percentage's test)
    void PlaySound(Int16 ClientHandle, UInt16 Channel, UInt16 SoundID, UInt16 BankSlotID, Int16 StartOffsetMs,
                   UInt16 SoundFlags);
    void StopSound(Int16 ClientHandle, UInt16 Channel);
    void SetChannelVolume(Int16 ClientHandle, UInt16 Channel, float fVolume, Bool8 bInvertPhase);
    void SetChannelPosition(Int16 ClientHandle, UInt16 Channel, CVector *pPosition, Bool8 bForceFront);
    void SetChannelFrequencyScalingFactor(Int16 ClientHandle, UInt16 Channel, float fScalingFactor);
    void RequestVirtualChannelSoundInfo(UInt16 VirtualChannel, UInt16 SoundID, UInt16 BankSlotID);
    // the PS2's has no user tracks: four arguments (the radio's, ambience's and cutscene's calls of 0x5585F0)
    void PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags);
    void StopTrack();
    void StartTrackPlayback();
    void SetBassSetting(Int8 bassSetting, float fScalingFactor);
    void SetChannelFlags(Int16 ClientHandle, UInt16 Channel, Int16 flags);
    void DisableBassEq();
    void EnableBassEq();
    Bool8 IsInitialised();
    Bool8 IsStreamingFromDVD();
    // PS2 only, real name unknown (0x558680): the module's streaming-paused byte. The ambience tracks wait while it's set
    Bool8 IsStreamingPaused();
    char GetDVDDriveLetter();
    Bool8 CheckDVD();
private:
    // PS2 only, name invented (the init overlay's 0x8A0C40): binds the module's RPC server and starts it up; what the
    // flag the module is given (0 from Initialise) means isn't known
    Bool8 InitialiseIOP(Bool8 bFlag);
    // PS2 only, name invented (0x5586B0): the frame's volumes and pans, then the frame's RPC
    void UpdateIOP();
    void RescaleChannelVolumes();
    // libGTASA's DWARF declares this (AEAudioHardware.h:342 private); the PS2's pans the channels (0x558D40)
    void ApplyChannelPositions();
    // PS2 only, names invented (0x559020, 0x5590C0): a position's angle around the listener in whole degrees, and the
    // left and right volumes at an angle, turned at most 15 degrees a frame from the last
    int GetPositionAngle(CVector *pPosition);
    void GetPanVolumes(int *pAngle, int LastAngle, int Volume, int LastLeft, int LastRight, int *pLeft, int *pRight);
    // name invented: waits for the last RPC to finish
    void WaitForIOP();
    // name invented: takes the module's headrooms for the slot it last loaded, once a frame
    void SyncStatus();
};

extern CAEAudioHardware AEAudioHardware;

// AEAudioHardwarePS2.cpp's: the RPC's send and receive buffers (names invented)
extern tIOPAudioRPCData gIOPAudioRequests;
extern tIOPAudioRPCData gIOPAudioStatus;
