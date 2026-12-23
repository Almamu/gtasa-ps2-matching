// the PS2's file inlines the functions it has already defined
#pragma auto_inline on
#include "AECutsceneTrackManager.h"
#include "AEAudioHardware.h"
#include "AEStreamingChannel.h"
#include "AudioTracks.h"
#include "../Core/Timer.h"
// for MIN_HORIZONTAL_ACCEL and handling.cfg's units, which the original's file works out at startup (84c430-84c4d0,
// ahead of its own initialiser): in every section the original has their initialisers, .rdata (85f0b0), .CRT$XCU
// entries (8a46a0) and .bss (b612c0) between AECollisionAudioEntity.cpp's and this file's own, where LINK puts this
// object's. Android's file includes neither
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// from the DWARF (AECutsceneTrackManager.cpp:24): the cutscene track's one channel
enum eCutsceneStreams
{
    CUTSCENE_STREAM,
    // PS2 only, real name unknown: the PS2 plays the track on two channels, set up on the left and the right
    // (StartTrackPlayback, 0x559C50; CheckForPause, 0x559D50, scales both)
    CUTSCENE_STREAM_PS2_RIGHT,
};

// The numbers left bare in this file (PC #4452), Android's literals too: the 14 beat tracks a cutscene picks by number,
// and the cutscene track's volume of -3 dB

// PC's fifth entry is AUDIO_TRACK_BEATS_FPRESIDENT (177), where Android's is AUDIO_TRACK_BEATS_GTHANG (178)
Int16 gBeatTrackLookup[14] = {
    AUDIO_TRACK_BEATS_LOWRIDER_EASY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_GTHANG,
    AUDIO_TRACK_BEATS_HOLLYWOOD,
    AUDIO_TRACK_BEATS_FPRESIDENT,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_END_CREDITS,
    AUDIO_TRACK_BEATS_PROLOG,
    AUDIO_TRACK_BEATS_MISSION_COMPLETE_RESPECT,
    AUDIO_TRACK_BEATS_MISSION_COMPLETE_MONEY,
    AUDIO_TRACK_BEATS_LOWRIDER_HARD,
};

CAECutsceneTrackManager AECutsceneTrackManager;

void CAECutsceneTrackManager::Service(int TrackPlayTime)
{
    int StreamIndex = 0;  // unused: libGTASA's DWARF (66, const 0)
    // Android has OldPlayTime as an unused local. PC keeps the last play time in a static that starts at -1
    static int OldPlayTime = -1;

    OldPlayTime = m_ActiveSettings.PlayTime;
    m_ActiveSettings.PlayTime = TrackPlayTime;
    m_ActiveSettings.TrackLengthMs = AEAudioHardware.GetTrackLengthMs();
    m_ActiveSettings.PlayingTrackID = AEAudioHardware.GetPlayingTrackID();

    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
        AEAudioHardware.PlayTrack(m_RequestedSettings.TrackID, -1, m_RequestedSettings.PlayTime,
                                  m_RequestedSettings.TrackFlags);
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_PLAY;
        break;
    case CUTSCENE_WAITING_TO_PLAY:
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
            m_nCutsceneStatus = CUTSCENE_READY_TO_PLAY;
        break;
    case CUTSCENE_READY_TO_PLAY:
        if (m_bStartCutscenePlayback)
        {
            StartTrackPlayback();
            m_nCutsceneStatus = CUTSCENE_PLAYING;
            m_bStartCutscenePlayback = false;
        }
        break;
    // the PS2 silences both channels, stops them, then the track, and only checks the pause while playing (0x5599A0)
    case CUTSCENE_STOPPING:
        for (int i = 0; i < 2; i++)
            AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, i, -103.0f, false);
        m_nCutsceneStatus = CUTSCENE_STOPPING_SILENCED;
        break;
    case CUTSCENE_STOPPING_SILENCED:
        for (int i = 0; i < 2; i++)
            AEAudioHardware.StopSound(m_nHardwareClientHandle, i);
        m_nCutsceneStatus = CUTSCENE_STOPPING_CHANNELS_STOPPED;
        break;
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
        AEAudioHardware.StopTrack();
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_STOP;
        break;
    case CUTSCENE_WAITING_TO_STOP:
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
            m_nCutsceneStatus = CUTSCENE_STOPPED;
        break;
    case CUTSCENE_PLAYING:
        CheckForPause();
        break;
    }
}

void CAECutsceneTrackManager::PreloadCutsceneTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackID = TrackID;
    m_nCutsceneStatus = CUTSCENE_STARTING;

    // PC doesn't call SetPostLoadingTimer, StopTrack, Service or OS_ThreadSleep here, where Android does
    if (bWaitForPreload)
    {
        while (m_nCutsceneStatus != CUTSCENE_READY_TO_PLAY)
        {
            Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }
    }
}

void CAECutsceneTrackManager::PlayPreloadedCutsceneTrack()
{
    m_bStartCutscenePlayback = true;
    m_bManuallyPauseTrack = false;
}

void CAECutsceneTrackManager::StopCutsceneTrack()
{
    // An if chain, where Android has a switch: the original compares each status for equality in turn, and cl turns
    // any switch over these four (labels in any order, with or without a default) into a range check
    if (m_nCutsceneStatus == CUTSCENE_STARTING || m_nCutsceneStatus == CUTSCENE_WAITING_TO_PLAY ||
        m_nCutsceneStatus == CUTSCENE_READY_TO_PLAY || m_nCutsceneStatus == CUTSCENE_PLAYING)
        m_nCutsceneStatus = CUTSCENE_STOPPING;

    m_bStartCutscenePlayback = false;
    m_bManuallyPauseTrack = false;
}

Bool8 CAECutsceneTrackManager::IsCutsceneTrackActive()
{
    return m_nCutsceneStatus != CUTSCENE_STOPPED;
}

Int8 CAECutsceneTrackManager::GetCutsceneTrackStatus()
{
    Int8 TrackStatus;

    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
    case CUTSCENE_WAITING_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADING;
        break;
    case CUTSCENE_READY_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADED;
        break;
    case CUTSCENE_PLAYING:
        TrackStatus = CUTSCENE_TRACK_PLAYING;
        break;
    case CUTSCENE_STOPPING:
    case CUTSCENE_STOPPING_SILENCED:
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
    case CUTSCENE_WAITING_TO_STOP:
        TrackStatus = CUTSCENE_TRACK_STOPPING;
        break;
    default:
        TrackStatus = CUTSCENE_TRACK_STOPPED;
        break;
    }

    return TrackStatus;
}

// after GetCutsceneTrackStatus, as the original has them (0x559B40, 0x559BA0)
void CAECutsceneTrackManager::PreloadBeatTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    PreloadCutsceneTrack(gBeatTrackLookup[TrackID], bWaitForPreload);
}

void CAECutsceneTrackManager::PauseTrack(Bool8 On)
{
    m_bManuallyPauseTrack = On;
}

// The PS2 plays the track's two channels as sounds 0 and 1, panned left and right (0x559C50); Service calls it
#pragma auto_inline off
void CAECutsceneTrackManager::StartTrackPlayback()
{
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);

    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, CUTSCENE_STREAM, -3.0f, false);
    AEAudioHardware.SetChannelPosition(m_nHardwareClientHandle, CUTSCENE_STREAM, &vLeft, true);
    AEAudioHardware.PlaySound(m_nHardwareClientHandle, CUTSCENE_STREAM, 0, 0, 0,
                              AE_CHANNEL_FRONT_END | AE_CHANNEL_UNCOMPRESSABLE | AE_CHANNEL_UNDUCKABLE |
                                  AE_CHANNEL_STREAM);
    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, CUTSCENE_STREAM_PS2_RIGHT, -3.0f, false);
    AEAudioHardware.SetChannelPosition(m_nHardwareClientHandle, CUTSCENE_STREAM_PS2_RIGHT, &vRight, true);
    AEAudioHardware.PlaySound(m_nHardwareClientHandle, CUTSCENE_STREAM_PS2_RIGHT, 1, 0, 0,
                              AE_CHANNEL_FRONT_END | AE_CHANNEL_UNCOMPRESSABLE | AE_CHANNEL_UNDUCKABLE |
                                  AE_CHANNEL_STREAM);
}

void CAECutsceneTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;

    if (TIMER_PAUSED || m_bManuallyPauseTrack)
        fFrequencyScalingFactor = 0.0f;
    else
        fFrequencyScalingFactor = 1.0f;

    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, CUTSCENE_STREAM, fFrequencyScalingFactor);
    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, CUTSCENE_STREAM_PS2_RIGHT,
                                                     fFrequencyScalingFactor);
}
#pragma auto_inline on
