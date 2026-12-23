// CAEAudioHardware's PS2 side (0x5576E0-0x5594B0; Initialise and AllocateChannels are the init overlay's): the
// channels, banks and tracks are the IOP sound module's (IOPAUDIO.IRX). Each frame Service works out the channels'
// volumes and pans and sends the frame's requests (m_pRequests) in one RPC, which returns the module's state
// (m_pStatus); the getters wait for the RPC to finish before reading it. PC's DirectSound channels, bank loader and
// track loader (AEAudioHardwarePC.cpp) aren't the PS2's.
#include <string.h>
#include "AEAudioHardware.h"
#include "AESoundManager.h"
#include "../Maths/Maths.h"

// Names invented (0x8754C0 and 0x875FC0): the RPC's send and receive buffers, 64-byte aligned for the SIF DMA. Not
// static: the asm defines them for now (see eecdstream_osw.cpp's)
tIOPAudioRPCData gIOPAudioRequests __attribute__((aligned(64)));
tIOPAudioRPCData gIOPAudioStatus __attribute__((aligned(64)));

// 0x876A90, right after the RPC buffers. Its constructor does nothing on the PS2 (Initialise sets it up), which leaves
// this file the empty static initialiser at 0x65AD30
CAEAudioHardware AEAudioHardware;

// 0x5576E0
void CAEAudioHardware::Service()
{
    UpdateIOP();
    m_bStatusSynced = false;
}

// 0x557710
UInt16 CAEAudioHardware::GetNumAvailableChannels()
{
    return m_nAvailableChannels;
}

// 0x557720
void CAEAudioHardware::SetAudioOutputMode(Int8 Mode)
{
    m_nAudioOutputMode = Mode;
}

// 0x557730
void CAEAudioHardware::SetMusicMasterScalingFactor(float fScalingFactor)
{
    m_fMusicMasterScalingFactor = fScalingFactor;
}

// 0x557740
void CAEAudioHardware::SetEffectsMasterScalingFactor(float fScalingFactor)
{
    m_fEffectsMasterScalingFactor = fScalingFactor;
}

// 0x557750
float CAEAudioHardware::GetMusicMasterScalingFactor()
{
    return m_fMusicMasterScalingFactor;
}

// 0x557760
float CAEAudioHardware::GetEffectsMasterScalingFactor()
{
    return m_fEffectsMasterScalingFactor;
}

// 0x557770
void CAEAudioHardware::SetMusicFaderScalingFactor(float fScalingFactor)
{
    m_fMusicFaderScalingFactor = fScalingFactor;
}

// 0x557780
void CAEAudioHardware::SetEffectsFaderScalingFactor(float fScalingFactor)
{
    m_fEffectsFaderScalingFactor = fScalingFactor;
}

// 0x557790
float CAEAudioHardware::GetEffectsFaderScalingFactor()
{
    return m_fEffectsFaderScalingFactor;
}

// 0x5577A0
void CAEAudioHardware::SetNonStreamFaderScalingFactor(float fScalingFactor)
{
    m_fNonStreamFaderScalingFactor = fScalingFactor;
}

inline void CAEAudioHardware::WaitForIOP()
{
    while (sceSifCheckStatRpc(&m_RpcClient.rpcd))
        DelayThread(1000);
}

inline void CAEAudioHardware::SyncStatus()
{
    if (!m_bStatusSynced)
    {
        WaitForIOP();
        // a count of headrooms copied as bytes: half the slot's
        if (m_pStatus->SoundHeadroomBankSlot >= 0)
            memcpy(m_aSoundHeadrooms[m_pStatus->SoundHeadroomBankSlot], m_pStatus->SoundHeadrooms,
                   IOP_AUDIO_MAX_SOUNDS);
        m_bStatusSynced = true;
    }
}

// 0x5577B0: in dB
float CAEAudioHardware::GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID)
{
    SyncStatus();
    return m_aSoundHeadrooms[BankSlotID][SoundID] / 100.0f;
}

// 0x5578C0: the play times of the client's channels; a channel the module has stopped is free for another sound
void CAEAudioHardware::GetChannelPlayTimes(Int16 ClientHandle, Int16 *pPlayTimes)
{
    if (ClientHandle < 0)
        return;

    WaitForIOP();

    if (pPlayTimes)
        memcpy(pPlayTimes, &m_pStatus->ChannelPlayTimes[ClientHandle],
               m_ClientChannelAllocationList[ClientHandle] * sizeof(Int16));

    for (int Channel = ClientHandle; Channel < ClientHandle + m_ClientChannelAllocationList[ClientHandle]; Channel++)
    {
        if (m_pStatus->ChannelPlayTimes[Channel] == -1)
        {
            m_pRequests->ChannelBankSlotIDs[Channel] = -1;
            m_pRequests->ChannelSoundIDs[Channel] = -1;
        }
        if (m_pStatus->ChannelPlayTimes[Channel] != -3)
            m_pRequests->ChannelPlayTimes[Channel] = -1;
    }

    SyncStatus();
}

// 0x557AC0
void CAEAudioHardware::GetVirtualChannelSoundLengths(Int16 *pSoundLengths)
{
    WaitForIOP();
    memcpy(pSoundLengths, m_pStatus->VirtualChannels.BankSlotIDs, sizeof(m_pStatus->VirtualChannels.BankSlotIDs));
}

// 0x557B40
void CAEAudioHardware::GetVirtualChannelSoundLoopStartTimes(Int16 *pSoundLoopStartTimes)
{
    WaitForIOP();
    memcpy(pSoundLoopStartTimes, m_pStatus->VirtualChannels.SoundIDs, sizeof(m_pStatus->VirtualChannels.SoundIDs));
}

// 0x557BC0
int CAEAudioHardware::GetTrackPlayTime()
{
    WaitForIOP();
    if (m_pStatus->TrackPlayTime != -6)
        m_pRequests->TrackPlayTime = -1;
    return m_pStatus->TrackPlayTime;
}

// 0x557C60
int CAEAudioHardware::GetTrackLengthMs()
{
    WaitForIOP();
    return m_pStatus->TrackLengthMs;
}

// 0x557CD0
int CAEAudioHardware::GetActiveTrackID()
{
    WaitForIOP();
    return m_pStatus->TrackID;
}

// 0x557D40
void CAEAudioHardware::GetBeatInfo(tBeatInfo *pComplexBeatInfo)
{
    WaitForIOP();
    memcpy(pComplexBeatInfo, &m_pStatus->BeatInfo, sizeof(tBeatInfo));
    pComplexBeatInfo->bBeatInfoPresent = true;
}

// 0x557DD0
int CAEAudioHardware::GetPlayingTrackID()
{
    WaitForIOP();
    return m_pStatus->PlayingTrackID;
}

// 0x557E40: the slot's sounds' virtual channel requests and infos are void
void CAEAudioHardware::LoadSoundBank(UInt16 BankID, Int16 BankSlotID)
{
    if (!m_bEffectsLoadingDisabled && !IsSoundBankLoaded(BankID, BankSlotID))
    {
        m_pRequests->BankSlotBankIDs[BankSlotID] = BankID;
        m_pRequests->BankSlotSoundIDs[BankSlotID] = -1;
        m_pStatus->BankSlotBankIDs[BankSlotID] = -1;
        m_pStatus->BankSlotSoundIDs[BankSlotID] = -1;

        for (int VirtualChannel = 0; VirtualChannel < AE_NUM_VIRTUAL_CHANNELS; VirtualChannel++)
        {
            if (m_pStatus->VirtualChannels.BankSlotIDs[VirtualChannel] == BankSlotID)
            {
                m_pStatus->VirtualChannels.BankSlotIDs[VirtualChannel] = -1;
                m_pStatus->VirtualChannels.SoundIDs[VirtualChannel] = -1;
            }
            if (m_pRequests->VirtualChannels.BankSlotIDs[VirtualChannel] == BankSlotID)
            {
                m_pRequests->VirtualChannels.BankSlotIDs[VirtualChannel] = -1;
                m_pRequests->VirtualChannels.SoundIDs[VirtualChannel] = -1;
            }
        }
    }
}

// 0x557F80
Bool8 CAEAudioHardware::IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID)
{
    return m_pStatus->BankSlotBankIDs[BankSlotID] == BankID;
}

// 0x557FB0: 1 loaded, 2 loading, 0 neither
UInt8 CAEAudioHardware::GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID)
{
    UInt8 Status = 0;

    if (m_pStatus->BankSlotBankIDs[BankSlotID] == BankID)
        Status = 1;
    else if (m_pRequests->BankSlotBankIDs[BankSlotID] == BankID)
        Status = 2;

    return Status;
}

// 0x558010
void CAEAudioHardware::LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bEffectsLoadingDisabled && !IsSoundLoaded(BankID, SoundID, BankSlotID))
    {
        m_pRequests->BankSlotBankIDs[BankSlotID] = BankID;
        m_pRequests->BankSlotSoundIDs[BankSlotID] = SoundID;
        m_pStatus->BankSlotBankIDs[BankSlotID] = -1;
        m_pStatus->BankSlotSoundIDs[BankSlotID] = -1;

        for (int VirtualChannel = 0; VirtualChannel < AE_NUM_VIRTUAL_CHANNELS; VirtualChannel++)
        {
            if (m_pStatus->VirtualChannels.BankSlotIDs[VirtualChannel] == BankSlotID)
            {
                m_pStatus->VirtualChannels.BankSlotIDs[VirtualChannel] = -1;
                m_pStatus->VirtualChannels.SoundIDs[VirtualChannel] = -1;
            }
            if (m_pRequests->VirtualChannels.BankSlotIDs[VirtualChannel] == BankSlotID)
            {
                m_pRequests->VirtualChannels.BankSlotIDs[VirtualChannel] = -1;
                m_pRequests->VirtualChannels.SoundIDs[VirtualChannel] = -1;
            }
        }
    }
}

// 0x558160
Bool8 CAEAudioHardware::IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    if (m_pStatus->BankSlotBankIDs[BankSlotID] == BankID && m_pStatus->BankSlotSoundIDs[BankSlotID] == SoundID)
        return true;
    return false;
}

// 0x5581C0: 1 loaded, 2 loading, 0 neither
UInt8 CAEAudioHardware::GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    UInt8 Status = 0;

    if (m_pStatus->BankSlotBankIDs[BankSlotID] == BankID && m_pStatus->BankSlotSoundIDs[BankSlotID] == SoundID)
        Status = 1;
    else if (m_pRequests->BankSlotBankIDs[BankSlotID] == BankID &&
             m_pRequests->BankSlotSoundIDs[BankSlotID] == SoundID)
        Status = 2;

    return Status;
}

// 0x558240
void CAEAudioHardware::PlaySound(Int16 ClientHandle, UInt16 Channel, UInt16 SoundID, UInt16 BankSlotID,
                                 Int16 StartOffsetMs, UInt16 SoundFlags)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        m_pRequests->ChannelBankSlotIDs[ClientHandle + Channel] = BankSlotID;
        m_pRequests->ChannelSoundIDs[ClientHandle + Channel] = SoundID;
        m_pRequests->ChannelPlayTimes[ClientHandle + Channel] = StartOffsetMs;
        if (SoundFlags & AE_CHANNEL_START_PERCENTAGE)
            m_pRequests->ChannelStartPercentage[ClientHandle + Channel] = true;
        else
            m_pRequests->ChannelStartPercentage[ClientHandle + Channel] = false;
        m_nRequestedChannelSoundFlagsList[ClientHandle + Channel] = SoundFlags;
        m_anChannelAngles[ClientHandle + Channel] = -1;
        m_anChannelLeftVolumes[ClientHandle + Channel] = 0;
        m_anChannelRightVolumes[ClientHandle + Channel] = 0;
    }
}

// 0x558340
void CAEAudioHardware::StopSound(Int16 ClientHandle, UInt16 Channel)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        m_pRequests->ChannelBankSlotIDs[ClientHandle + Channel] = -1;
        m_pRequests->ChannelSoundIDs[ClientHandle + Channel] = -1;
    }
}

// 0x5583B0
void CAEAudioHardware::SetChannelVolume(Int16 ClientHandle, UInt16 Channel, float fVolume, Bool8 bInvertPhase)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        m_fRequestedChannelVolumeList[ClientHandle + Channel] = fVolume;
        m_abChannelInvertPhase[ClientHandle + Channel] = bInvertPhase;
    }
}

// 0x558410
void CAEAudioHardware::SetChannelPosition(Int16 ClientHandle, UInt16 Channel, CVector *pPosition, Bool8 bForceFront)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        m_aChannelPositions[ClientHandle + Channel] = *pPosition;
        m_abChannelForceFront[ClientHandle + Channel] = bForceFront;
    }
}

// 0x5584A0: in 4096ths
void CAEAudioHardware::SetChannelFrequencyScalingFactor(Int16 ClientHandle, UInt16 Channel, float fScalingFactor)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        unsigned int Frequency = floorf(4096.0f * fScalingFactor);
        if (Frequency > 0xFFFF)
            Frequency = 0xFFFF;
        m_pRequests->ChannelFrequencies[ClientHandle + Channel] = Frequency;
    }
}

// 0x558590
void CAEAudioHardware::RequestVirtualChannelSoundInfo(UInt16 VirtualChannel, UInt16 SoundID, UInt16 BankSlotID)
{
    if (VirtualChannel < 0 || VirtualChannel >= AE_NUM_VIRTUAL_CHANNELS)
        return;

    m_pRequests->VirtualChannels.BankSlotIDs[VirtualChannel] = BankSlotID;
    m_pRequests->VirtualChannels.SoundIDs[VirtualChannel] = SoundID;
}

// 0x5585F0
void CAEAudioHardware::PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags)
{
    m_pRequests->TrackID = TrackID;
    m_pRequests->NextTrackID = NextTrackID;
    m_pRequests->TrackPlayTime = StartOffsetMs;
    m_pRequests->TrackFlags = TrackFlags;
}

// 0x558640
void CAEAudioHardware::StopTrack()
{
    m_pRequests->TrackID = -1;
    m_pRequests->NextTrackID = -1;
    m_pRequests->TrackPlayTime = -1;
}

// 0x558680
Bool8 CAEAudioHardware::IsStreamingPaused()
{
    return m_pStatus->bStreamingPaused != 0;
}

// 0x5586A0
void CAEAudioHardware::EnableEffectsLoading()
{
    m_bEffectsLoadingDisabled = false;
}

// 0x5586B0
void CAEAudioHardware::UpdateIOP()
{
    RescaleChannelVolumes();
    ApplyChannelPositions();

    while (sceSifCheckStatRpc(&m_RpcClient.rpcd))
        ;

    sceSifCallRpc(&m_RpcClient, IOP_AUDIO_RPC_UPDATE, SIF_RPCM_NOWAIT, &gIOPAudioRequests, IOP_AUDIO_RPC_DATA_SIZE,
                  &gIOPAudioStatus, IOP_AUDIO_RPC_DATA_SIZE, NULL, NULL);
}

// 0x558730: PC's, but for the play times (the module's) and the volumes, which go to the module as linear 0-16383
void CAEAudioHardware::RescaleChannelVolumes()
{
    Bool8 bLoudestIsSmoothDucking, bLoudestFrontendIsSmoothDucking;
    int Channel;
    float fLoudest = 0.0f, fLoudestFrontend = 0.0f, fTotalCompressableVolume = 0.0f;
    float fTotalUncompressableVolume = 0.0f, fCompressedHardwareScalingFactor;
    float fCompressionContribution;
    Int16 SoundLengthMs;

    for (Channel = 0; Channel < AE_NUM_PHYSICAL_CHANNELS; Channel++)
    {
        if (m_pStatus->ChannelPlayTimes[Channel] == -1 && m_pRequests->ChannelPlayTimes[Channel] == -1)
            m_fRequestedChannelVolumeList[Channel] = AE_VOLUME_SILENT;
        else
        {
            if (m_fRequestedChannelVolumeList[Channel] > fLoudest)
            {
                fLoudest = m_fRequestedChannelVolumeList[Channel];
                bLoudestIsSmoothDucking = m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_SMOOTH_DUCKING;
            }

            if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_FRONT_END)
            {
                if (m_fRequestedChannelVolumeList[Channel] > fLoudestFrontend)
                {
                    fLoudestFrontend = m_fRequestedChannelVolumeList[Channel];
                    bLoudestFrontendIsSmoothDucking =
                        m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_SMOOTH_DUCKING;
                }
            }
        }
    }

    if (fLoudest < m_fLoudestOverallSoundVolumeLastFrame)
    {
        if (m_bLoudestOverallSoundWasSmoothDucking)
        {
            if (m_fLoudestOverallSoundVolumeLastFrame - 0.5f > fLoudest)
            {
                fLoudest = m_fLoudestOverallSoundVolumeLastFrame - 0.5f;
                bLoudestIsSmoothDucking = true;
            }
        }
        else
            fLoudest = MAX(m_fLoudestOverallSoundVolumeLastFrame - 1.2f, fLoudest);
    }

    if (fLoudestFrontend < m_fLoudestFrontendSoundVolumeLastFrame)
    {
        if (m_bLoudestFrontendSoundWasSmoothDucking)
        {
            if (m_fLoudestFrontendSoundVolumeLastFrame - 0.5f > fLoudestFrontend)
            {
                fLoudestFrontend = m_fLoudestFrontendSoundVolumeLastFrame - 0.5f;
                bLoudestFrontendIsSmoothDucking = true;
            }
        }
        else
            fLoudestFrontend = MAX(m_fLoudestFrontendSoundVolumeLastFrame - 1.2f, fLoudestFrontend);
    }

    for (Channel = 0; Channel < AE_NUM_PHYSICAL_CHANNELS; Channel++)
    {
        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNDUCKABLE)
            m_fRequestedChannelVolumeList[Channel] = MIN(m_fRequestedChannelVolumeList[Channel], 0.0f);
        else if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_FRONT_END)
            m_fRequestedChannelVolumeList[Channel] -= fLoudestFrontend;
        else
            m_fRequestedChannelVolumeList[Channel] -= fLoudest;

        m_fLinearChannelVolumeList[Channel] = powf(10.0f, m_fRequestedChannelVolumeList[Channel] / 20.0f);

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNCOMPRESSABLE)
            fTotalUncompressableVolume += m_fLinearChannelVolumeList[Channel];
        else if ((m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_ROLLED_OFF) &&
                 m_pStatus->ChannelPlayTimes[Channel] >= 0)
        {
            SoundLengthMs = m_pStatus->VirtualChannels
                                .BankSlotIDs[AESoundManager.GetVirtualChannelForPhysicalChannel(Channel)];
            fCompressionContribution = m_fLinearChannelVolumeList[Channel] *
                                       (float)(SoundLengthMs - m_pStatus->ChannelPlayTimes[Channel]) /
                                       (float)SoundLengthMs;
            if (fCompressionContribution < 0.0f)
                fCompressionContribution = 0.0f;
            else if (fCompressionContribution > m_fLinearChannelVolumeList[Channel])
                fCompressionContribution = m_fLinearChannelVolumeList[Channel];
            fTotalCompressableVolume += fCompressionContribution;
        }
        else
            fTotalCompressableVolume += m_fLinearChannelVolumeList[Channel];
    }

    m_fLoudestFrontendSoundVolumeLastFrame = fLoudestFrontend;
    m_fLoudestOverallSoundVolumeLastFrame = fLoudest;
    m_bLoudestFrontendSoundWasSmoothDucking = bLoudestFrontendIsSmoothDucking;
    m_bLoudestOverallSoundWasSmoothDucking = bLoudestIsSmoothDucking;

    if (fTotalCompressableVolume == 0.0f)
        fCompressedHardwareScalingFactor = 0.0f;
    else
    {
        fCompressedHardwareScalingFactor =
            ((4.8f - (fTotalUncompressableVolume * 0.8f)) * 16383.0f) / fTotalCompressableVolume;
    }

    if (fCompressedHardwareScalingFactor > 16383.0f)
        fCompressedHardwareScalingFactor = 16383.0f;

    for (Channel = 0; Channel < AE_NUM_PHYSICAL_CHANNELS; Channel++)
    {
        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNCOMPRESSABLE)
            m_fLinearChannelVolumeList[Channel] *= 16383.0f;
        else
            m_fLinearChannelVolumeList[Channel] *= fCompressedHardwareScalingFactor;

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_MUSIC_MASTERED)
            m_fLinearChannelVolumeList[Channel] *= m_fMusicMasterScalingFactor * m_fMusicFaderScalingFactor;
        else
            m_fLinearChannelVolumeList[Channel] *= m_fEffectsMasterScalingFactor * m_fEffectsFaderScalingFactor;

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_STREAM)
            m_fLinearChannelVolumeList[Channel] *= m_fStreamFaderScalingFactor;
        else
            m_fLinearChannelVolumeList[Channel] *= m_fNonStreamFaderScalingFactor;
    }
}

// 0x558D40: each channel's left and right volumes from its position, mixed towards each other for mono and stereo
void CAEAudioHardware::ApplyChannelPositions()
{
    int Channel;
    int Angle, Left, Right;
    float fCrossMix;

    for (Channel = 0; Channel < AE_NUM_PHYSICAL_CHANNELS; Channel++)
    {
        Angle = GetPositionAngle(&m_aChannelPositions[Channel]);
        GetPanVolumes(&Angle, m_anChannelAngles[Channel], floorf(m_fLinearChannelVolumeList[Channel]),
                      m_anChannelLeftVolumes[Channel], m_anChannelRightVolumes[Channel], &Left, &Right);

        if (m_abChannelForceFront[Channel] || (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_FORCED_FRONT))
        {
            if (Left < 0)
                Left = -Left;
            if (Right < 0)
                Right = -Right;
        }

        m_anChannelAngles[Channel] = Angle;
        m_anChannelLeftVolumes[Channel] = Left;
        m_anChannelRightVolumes[Channel] = Right;

        if (m_nAudioOutputMode == 0)
            fCrossMix = 0.5f;
        else if (m_nAudioOutputMode == 1)
            fCrossMix = 0.1f;
        else
            fCrossMix = 0.0f;

        if (fCrossMix > 0.0f)
        {
            Left = CMaths::Sqrt((1.0f - fCrossMix) * Left * Left + fCrossMix * Right * Right);
            Right = CMaths::Sqrt(fCrossMix * Left * Left + (1.0f - fCrossMix) * Right * Right);
        }

        if (m_abChannelInvertPhase[Channel])
        {
            m_pRequests->ChannelVolumes[Channel].Left = -Left;
            m_pRequests->ChannelVolumes[Channel].Right = -Right;
        }
        else
        {
            m_pRequests->ChannelVolumes[Channel].Left = Left;
            m_pRequests->ChannelVolumes[Channel].Right = Right;
        }
    }
}

// 0x559020: 0 ahead, 90 to the right
int CAEAudioHardware::GetPositionAngle(CVector *pPosition)
{
    float fAngle = 180.0f * atan2f(pPosition->x, pPosition->y) / PI;
    if (fAngle < 0.0f)
        fAngle += 360.0f;
    int Angle = floorf(fAngle + 0.5f);
    if (Angle == 360)
        Angle = 0;
    return Angle;
}

// Names invented (0x62C800, 0x62CAD0): the surround angles' remapping (the front quarter's spread over more of the
// pan), and the left and right volumes at each angle from right to left. In .data, so not const
static UInt16 aSurroundAngles[360] = {
    0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42,
    45, 48, 51, 54, 57, 60, 63, 66, 69, 72, 75, 78, 81, 84, 87,
    90, 91, 91, 92, 93, 94, 94, 95, 96, 97, 97, 98, 99, 99, 100,
    101, 102, 102, 103, 104, 105, 105, 106, 107, 107, 108, 109, 110, 110, 111,
    112, 112, 113, 114, 115, 115, 116, 117, 118, 118, 119, 120, 120, 121, 122,
    123, 123, 124, 125, 126, 126, 127, 128, 128, 129, 130, 131, 131, 132, 133,
    134, 134, 135, 136, 136, 137, 138, 139, 139, 140, 141, 141, 142, 143, 144,
    144, 145, 146, 147, 147, 148, 148, 149, 149, 150, 150, 151, 151, 152, 152,
    153, 153, 153, 154, 154, 155, 155, 156, 156, 157, 157, 158, 158, 159, 159,
    159, 160, 160, 161, 161, 162, 162, 163, 163, 164, 164, 164, 165, 165, 166,
    166, 167, 167, 168, 168, 169, 169, 169, 170, 170, 171, 171, 172, 172, 173,
    173, 174, 174, 175, 175, 175, 176, 176, 177, 177, 178, 178, 179, 179, 180,
    180, 180, 181, 181, 182, 182, 183, 183, 184, 184, 185, 185, 185, 186, 186,
    187, 187, 188, 188, 189, 189, 190, 190, 191, 191, 191, 192, 192, 193, 193,
    194, 194, 195, 195, 196, 196, 196, 197, 197, 198, 198, 199, 199, 200, 200,
    201, 201, 201, 202, 202, 203, 203, 204, 204, 205, 205, 206, 206, 207, 207,
    207, 208, 208, 209, 209, 210, 210, 211, 211, 212, 212, 213, 214, 215, 216,
    216, 217, 218, 218, 219, 220, 221, 221, 222, 223, 224, 224, 225, 226, 226,
    227, 228, 229, 229, 230, 231, 232, 232, 233, 234, 234, 235, 236, 237, 237,
    238, 239, 239, 240, 241, 242, 242, 243, 244, 245, 245, 246, 247, 247, 248,
    249, 250, 250, 251, 252, 253, 253, 254, 255, 255, 256, 257, 258, 258, 259,
    260, 261, 261, 262, 263, 263, 264, 265, 266, 266, 267, 268, 268, 269, 270,
    270, 273, 276, 279, 282, 285, 288, 291, 294, 297, 300, 303, 306, 309, 312,
    315, 318, 321, 324, 327, 330, 333, 336, 339, 342, 345, 348, 351, 354, 357,
};
static float aPanVolumes[181][2] = {
    { 1.0f, 0.0f },
    { 0.9999619f, 0.008726535f },
    { 0.9998477f, 0.017452406f },
    { 0.99965733f, 0.026176948f },
    { 0.99939084f, 0.034899496f },
    { 0.99904823f, 0.043619387f },
    { 0.9986295f, 0.052335955f },
    { 0.9981348f, 0.06104854f },
    { 0.9975641f, 0.06975647f },
    { 0.9969173f, 0.0784591f },
    { 0.9961947f, 0.087155744f },
    { 0.9953962f, 0.09584575f },
    { 0.9945219f, 0.104528464f },
    { 0.9935719f, 0.11320321f },
    { 0.99254614f, 0.12186934f },
    { 0.9914449f, 0.13052619f },
    { 0.99026805f, 0.1391731f },
    { 0.9890159f, 0.14780942f },
    { 0.98768836f, 0.15643446f },
    { 0.9862856f, 0.1650476f },
    { 0.9848077f, 0.17364818f },
    { 0.9832549f, 0.18223552f },
    { 0.98162717f, 0.190809f },
    { 0.9799247f, 0.19936794f },
    { 0.9781476f, 0.20791169f },
    { 0.976296f, 0.21643962f },
    { 0.97437006f, 0.22495106f },
    { 0.9723699f, 0.23344536f },
    { 0.9702957f, 0.2419219f },
    { 0.96814764f, 0.25038f },
    { 0.9659258f, 0.25881904f },
    { 0.96363044f, 0.26723838f },
    { 0.9612617f, 0.27563736f },
    { 0.95881975f, 0.28401536f },
    { 0.9563047f, 0.2923717f },
    { 0.95371693f, 0.3007058f },
    { 0.95105654f, 0.309017f },
    { 0.94832367f, 0.31730467f },
    { 0.94551855f, 0.32556814f },
    { 0.9426415f, 0.33380687f },
    { 0.9396926f, 0.34202015f },
    { 0.9366722f, 0.3502074f },
    { 0.9335804f, 0.35836795f },
    { 0.9304176f, 0.3665012f },
    { 0.92718387f, 0.37460658f },
    { 0.9238795f, 0.38268343f },
    { 0.92050487f, 0.39073113f },
    { 0.9170601f, 0.39874908f },
    { 0.9135454f, 0.40673664f },
    { 0.9099613f, 0.41469324f },
    { 0.9063078f, 0.42261827f },
    { 0.90258527f, 0.4305111f },
    { 0.89879405f, 0.43837115f },
    { 0.89493436f, 0.4461978f },
    { 0.8910065f, 0.4539905f },
    { 0.8870108f, 0.4617486f },
    { 0.88294756f, 0.46947157f },
    { 0.87881714f, 0.47715876f },
    { 0.8746197f, 0.4848096f },
    { 0.8703557f, 0.49242356f },
    { 0.8660254f, 0.5f },
    { 0.8616292f, 0.5075384f },
    { 0.8571673f, 0.5150381f },
    { 0.85264015f, 0.52249855f },
    { 0.8480481f, 0.52991927f },
    { 0.8433914f, 0.53729963f },
    { 0.83867055f, 0.54463905f },
    { 0.83388585f, 0.551937f },
    { 0.82903755f, 0.5591929f },
    { 0.8241262f, 0.56640625f },
    { 0.81915206f, 0.57357645f },
    { 0.8141155f, 0.58070296f },
    { 0.809017f, 0.58778524f },
    { 0.80385685f, 0.59482276f },
    { 0.7986355f, 0.60181504f },
    { 0.7933533f, 0.6087614f },
    { 0.7880108f, 0.6156615f },
    { 0.78260815f, 0.62251467f },
    { 0.777146f, 0.6293204f },
    { 0.77162457f, 0.63607824f },
    { 0.76604444f, 0.64278764f },
    { 0.76040596f, 0.64944804f },
    { 0.7547096f, 0.656059f },
    { 0.7489557f, 0.66262007f },
    { 0.7431448f, 0.6691306f },
    { 0.7372773f, 0.6755902f },
    { 0.7313537f, 0.6819984f },
    { 0.7253744f, 0.68835455f },
    { 0.7193398f, 0.6946584f },
    { 0.71325046f, 0.70090926f },
    { 0.70710677f, 0.70710677f },
    { 0.70090926f, 0.71325046f },
    { 0.6946584f, 0.7193398f },
    { 0.68835455f, 0.7253744f },
    { 0.6819984f, 0.7313537f },
    { 0.6755902f, 0.7372773f },
    { 0.6691306f, 0.7431448f },
    { 0.66262007f, 0.7489557f },
    { 0.656059f, 0.7547096f },
    { 0.64944804f, 0.76040596f },
    { 0.64278764f, 0.76604444f },
    { 0.63607824f, 0.77162457f },
    { 0.6293204f, 0.777146f },
    { 0.62251467f, 0.78260815f },
    { 0.6156615f, 0.7880108f },
    { 0.6087614f, 0.7933533f },
    { 0.60181504f, 0.7986355f },
    { 0.59482276f, 0.80385685f },
    { 0.58778524f, 0.809017f },
    { 0.58070296f, 0.8141155f },
    { 0.57357645f, 0.81915206f },
    { 0.56640625f, 0.8241262f },
    { 0.5591929f, 0.82903755f },
    { 0.551937f, 0.83388585f },
    { 0.54463905f, 0.83867055f },
    { 0.53729963f, 0.8433914f },
    { 0.52991927f, 0.8480481f },
    { 0.52249855f, 0.85264015f },
    { 0.5150381f, 0.8571673f },
    { 0.5075384f, 0.8616292f },
    { 0.5f, 0.8660254f },
    { 0.49242356f, 0.8703557f },
    { 0.4848096f, 0.8746197f },
    { 0.47715876f, 0.87881714f },
    { 0.46947157f, 0.88294756f },
    { 0.4617486f, 0.8870108f },
    { 0.4539905f, 0.8910065f },
    { 0.4461978f, 0.89493436f },
    { 0.43837115f, 0.89879405f },
    { 0.4305111f, 0.90258527f },
    { 0.42261827f, 0.9063078f },
    { 0.41469324f, 0.9099613f },
    { 0.40673664f, 0.9135454f },
    { 0.39874908f, 0.9170601f },
    { 0.39073113f, 0.92050487f },
    { 0.38268343f, 0.9238795f },
    { 0.37460658f, 0.92718387f },
    { 0.3665012f, 0.9304176f },
    { 0.35836795f, 0.9335804f },
    { 0.3502074f, 0.9366722f },
    { 0.34202015f, 0.9396926f },
    { 0.33380687f, 0.9426415f },
    { 0.32556814f, 0.94551855f },
    { 0.31730467f, 0.94832367f },
    { 0.309017f, 0.95105654f },
    { 0.3007058f, 0.95371693f },
    { 0.2923717f, 0.9563047f },
    { 0.28401536f, 0.95881975f },
    { 0.27563736f, 0.9612617f },
    { 0.26723838f, 0.96363044f },
    { 0.25881904f, 0.9659258f },
    { 0.25038f, 0.96814764f },
    { 0.2419219f, 0.9702957f },
    { 0.23344536f, 0.9723699f },
    { 0.22495106f, 0.97437006f },
    { 0.21643962f, 0.976296f },
    { 0.20791169f, 0.9781476f },
    { 0.19936794f, 0.9799247f },
    { 0.190809f, 0.98162717f },
    { 0.18223552f, 0.9832549f },
    { 0.17364818f, 0.9848077f },
    { 0.1650476f, 0.9862856f },
    { 0.15643446f, 0.98768836f },
    { 0.14780942f, 0.9890159f },
    { 0.1391731f, 0.99026805f },
    { 0.13052619f, 0.9914449f },
    { 0.12186934f, 0.99254614f },
    { 0.11320321f, 0.9935719f },
    { 0.104528464f, 0.9945219f },
    { 0.09584575f, 0.9953962f },
    { 0.087155744f, 0.9961947f },
    { 0.0784591f, 0.9969173f },
    { 0.06975647f, 0.9975641f },
    { 0.06104854f, 0.9981348f },
    { 0.052335955f, 0.9986295f },
    { 0.043619387f, 0.99904823f },
    { 0.034899496f, 0.99939084f },
    { 0.026176948f, 0.99965733f },
    { 0.017452406f, 0.9998477f },
    { 0.008726535f, 0.9999619f },
    { 0.0f, 1.0f },
};

// 0x5590C0: a negative volume is phase-inverted, which puts the sound behind for surround decoders
void CAEAudioHardware::GetPanVolumes(int *pAngle, int LastAngle, int Volume, int LastLeft, int LastRight, int *pLeft,
                                     int *pRight)
{
    Bool8 bBehind;
    int Turn, Angle, Left, Right;

    if (LastAngle != -1)
    {
        Turn = *pAngle - LastAngle;
        if (Turn > 180)
            Turn -= 360;
        else if (Turn < -180)
            Turn += 360;

        if (Turn > 0)
            *pAngle = (LastAngle + Turn > LastAngle + 15) ? LastAngle + 15 : LastAngle + Turn;
        else
            *pAngle = (LastAngle + Turn < LastAngle - 15) ? LastAngle - 15 : LastAngle + Turn;

        if (*pAngle < 0)
            *pAngle += 360;
        else if (*pAngle > 359)
            *pAngle -= 360;
    }

    if (m_nAudioOutputMode == 2)
        Angle = aSurroundAngles[*pAngle];
    else
        Angle = *pAngle;

    Angle += 90;
    if (Angle >= 360)
        Angle -= 360;

    if (Angle > 180)
    {
        bBehind = true;
        Angle = 360 - Angle;
    }
    else
        bBehind = false;

    Left = floorf(Volume * aPanVolumes[Angle][0]);
    Right = floorf(Volume * aPanVolumes[Angle][1]);

    if (LastAngle == -1)
    {
        if (bBehind)
            Left = -Left;
        else if (Angle < 90)
        {
            Left = -Left;
            Right = -Right;
        }
    }
    else if (bBehind)
    {
        if ((LastLeft < 0 && LastRight >= 0) || (LastLeft >= 0 && LastRight < 0))
        {
            Left *= LastLeft < 0 ? -1 : 1;
            Right *= LastRight < 0 ? -1 : 1;
        }
        else if (ABS(LastLeft) < ABS(LastRight))
        {
            Left *= LastLeft < 0 ? 1 : -1;
            Right *= LastRight < 0 ? -1 : 1;
        }
        else
        {
            Left *= LastLeft < 0 ? -1 : 1;
            Right *= LastRight < 0 ? 1 : -1;
        }
    }
    else
    {
        if (LastLeft < 0 && LastRight < 0)
        {
            Left = -Left;
            Right = -Right;
        }
        else if ((LastLeft >= 0 && LastRight < 0) || (LastLeft < 0 && LastRight >= 0))
        {
            if (ABS(LastLeft) >= ABS(LastRight))
            {
                Left *= LastLeft < 0 ? -1 : 1;
                Right *= LastLeft < 0 ? -1 : 1;
            }
            else
            {
                Left *= LastRight < 0 ? -1 : 1;
                Right *= LastRight < 0 ? -1 : 1;
            }
        }
    }

    *pLeft = Left;
    *pRight = Right;
}
