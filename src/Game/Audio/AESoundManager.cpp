// the PS2's file inlines the functions it has already defined (StopSound and StopSoundAndForget take
// UnregisterWithPhysicalEntity's body, 0x56A220, where RegisterWithPhysicalEntity, ahead of it, calls it)
#pragma auto_inline on
#include "AESoundManager.h"
#include "AEAudioEntity.h"
#include "AEAudioEnvironment.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/Timer.h"

static float AE_SLOW_MO_FREQ_SCALING_FACTOR = 0.5f;

// The numbers left bare in this file (PC #4452): the start percentage's 100.0f (a play time given as a percentage of
// the sound's length), as Android writes it. Named since: the flags PlaySound gets, as AEAudioHardware.h's AE_CHANNEL_*
// (each getter's 0 or 1 times its bit)

CAESoundManager AESoundManager;

CAESound::CAESound(Int16 BankSlotID, Int16 SoundID, CAEAudioEntity *pAudioEntity, CVector Position, float Volume,
                   float RollOffFactor, float RelativeFrequency, float Doppler, UInt8 FrameDelay, UInt16 Environment,
                   float FrequencyVariance)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;
    m_pAudioEntity = pAudioEntity;
    m_pPhysicalEntity = NULL;

    m_ClientVariable = -1.0f;
    m_AudioEvent = -1;

    m_FramePositionLastUpdated = 0;
    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    SetPosition(Position);
    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;
    m_RelativeFrequency = RelativeFrequency;
    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_Environment = Environment;
    m_FrequencyVariance = FrequencyVariance;

    m_bCurrentlyInUse = TRUE;
    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
    m_ListenerVolume = AE_VOLUME_SILENT;
    m_RelativePlaybackFrequency = 1.0f;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

CAESound::CAESound(CAESound &CS)
{
    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_ListenerVolume = CS.m_ListenerVolume;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGREF(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }
}

CAESound::~CAESound()
{
    UnregisterWithPhysicalEntity();
}

CAESound &CAESound::operator=(CAESound &CS)
{
    if (this == &CS)
        return *this;

    UnregisterWithPhysicalEntity();

    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_ListenerVolume = CS.m_ListenerVolume;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGREF(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }

    return *this;
}

void CAESound::Initialise(Int16 BankSlotID, Int16 SoundID, CAEAudioEntity *pAudioEntity, CVector Position, float Volume,
                          float RollOffFactor, float RelativeFrequency, float Doppler, UInt8 FrameDelay,
                          UInt16 Environment, float FrequencyVariance, Int16 PlayTime)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;

    m_pAudioEntity = pAudioEntity;
    UnregisterWithPhysicalEntity();

    m_AudioEvent = -1;
    m_ClientVariable = -1.0f;

    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;

    m_RelativeFrequency = RelativeFrequency;
    m_FrequencyVariance = FrequencyVariance;

    // the PS2 clears m_FramePositionLastUpdated first
    m_FramePositionLastUpdated = 0;
    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    SetPosition(Position);

    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_Environment = Environment;

    m_bCurrentlyInUse = TRUE;
    m_nPlayTime = PlayTime;

    m_bPhysicallyPlaying = FALSE;
    m_ListenerVolume = AE_VOLUME_SILENT;

    m_RelativePlaybackFrequency = 1.0f;

    m_bRequestedStopped = FALSE;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

void CAESound::NewVPSLentry()
{
    SetCurrentlyInUse(TRUE);
    SetPhysicallyPlaying(FALSE);
    SetRequestedStopped(FALSE);

    m_fHeadroom = AEAudioHardware.GetSoundHeadroom(m_SoundID, m_BankSlotID);

    CalculateFrequency();
}

void CAESound::UpdateParameters(Int16 PlayTime)
{
    if (GetLifespanTiedToPhysicalEntity())
    {
        if (m_pPhysicalEntity)
        {
            SetPosition(m_pPhysicalEntity->GetPosition());
        }
        else
        {
            StopSound();
        }
    }

    if (GetRequestUpdates())
    {
        if (m_pAudioEntity)
        {
            m_pAudioEntity->UpdateParameters(this, PlayTime);
            UpdateFrequency();
        }
    }
}

void CAESound::RegisterWithPhysicalEntity(CEntity *pPhysicalEntity)
{
    UnregisterWithPhysicalEntity();

    if (pPhysicalEntity)
    {
        m_pPhysicalEntity = pPhysicalEntity;

        REGREF(pPhysicalEntity, &m_pPhysicalEntity);  // through the argument on the PS2 (0x56A1B0)
    }
}

void CAESound::UnregisterWithPhysicalEntity()
{
    if (m_pPhysicalEntity)
    {
        m_pPhysicalEntity->CleanUpOldReference(&m_pPhysicalEntity);
        m_pPhysicalEntity = NULL;
    }
}

void CAESound::StopSound()
{
    SetRequestedStopped(TRUE);
    UnregisterWithPhysicalEntity();
}

void CAESound::StopSoundAndForget()
{
    SetRequestedStopped(TRUE);
    SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
    m_pAudioEntity = NULL;
    UnregisterWithPhysicalEntity();
}

void CAESound::SetPosition(CVector position)
{
    CVector PositionRelativeToCamera;  // the distance's difference goes through it on the PS2 (0x56A358)

    if (m_FramePositionLastUpdated == 0)
    {
        m_PositionLastFrame = position;
        m_Position = position;

        PositionRelativeToCamera = position - TheCamera.GetPosition();
        m_fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

        m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
        m_TimeLastPositionUpdated = m_TimePositionUpdated;
    }
    else if (CTimer::m_FrameCounter != m_FramePositionLastUpdated)
    {
        m_PositionLastFrame = m_Position;
        m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;
        m_TimeLastPositionUpdated = m_TimePositionUpdated;

        m_Position = position;

        PositionRelativeToCamera = position - TheCamera.GetPosition();
        m_fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
    else
    {
        m_Position = position;

        PositionRelativeToCamera = position - TheCamera.GetPosition();
        m_fDistanceFromCamera = PositionRelativeToCamera.Magnitude();

        m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
}

Bool16 CAESound::GetUncancellable()
{
    if (m_Environment & SOUND_UNCANCELLABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetFrontEnd()
{
    if (m_Environment & SOUND_FRONT_END)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetRequestUpdates()
{
    if (m_Environment & SOUND_REQUEST_UPDATES)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUnpausable()
{
    if (m_Environment & SOUND_UNPAUSABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetPlayPhysically()
{
    if (m_Environment & SOUND_PLAY_PHYSICALLY)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetStartPercentage()
{
    if (m_Environment & SOUND_START_PERCENTAGE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetMusicMastered()
{
    if (m_Environment & SOUND_MUSIC_MASTERED)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetLifespanTiedToPhysicalEntity()
{
    if (m_Environment & SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUnduckable()
{
    if (m_Environment & SOUND_UNDUCKABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetUncompressable()
{
    if (m_Environment & SOUND_UNCOMPRESSABLE)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetRolledOff()
{
    if (m_Environment & SOUND_ROLLED_OFF)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetSmoothDucking()
{
    if (m_Environment & SOUND_SMOOTH_DUCKING)
        return TRUE;
    return FALSE;
}

Bool16 CAESound::GetForcedFront()
{
    if (m_Environment & SOUND_FORCED_FRONT)
        return TRUE;
    return FALSE;
}

void CAESound::SetIndividualEnvironment(UInt16 environment, Bool16 tf)
{
    if (tf)
        m_Environment = m_Environment | environment;
    else
        m_Environment = m_Environment & (environment ^ 0xFFFF);  // the PS2 complements with an xori (0x56A590)
}

void CAESound::SoundHasFinished()
{
    UpdateParameters(-1);

    m_bCurrentlyInUse = FALSE;

    UnregisterWithPhysicalEntity();

    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
}

void CAESound::UpdatePlayTime(Int16 VirtualChannelSoundLength, Int16 VirtualChannelSoundLoopStartTime,
                              Int16 TimeElapsed)
{
    SetLength(VirtualChannelSoundLength);

    if (m_bPhysicallyPlaying)
        return;

    if (GetRequestedStopped())
    {
        m_nPlayTime = -1;
        return;
    }

    m_nPlayTime += TimeElapsed * m_RelativePlaybackFrequency;

    if (m_nPlayTime >= VirtualChannelSoundLength)
    {
        if (VirtualChannelSoundLoopStartTime == -1)
        {
            m_nPlayTime = -1;
        }
        else
        {
            m_nPlayTime = VirtualChannelSoundLoopStartTime + (m_nPlayTime % VirtualChannelSoundLength);
        }
    }
}

void CAESound::CalculateVolume()
{
    float Distance;
    float NormalisedDistance;
    CVector RelativePosition;

    if (GetFrontEnd())
    {
        m_ListenerVolume = GetEmittedVolume();
    }
    else
    {
        GetRelativePosition(&RelativePosition);
        // TODO(#325): Magnitude uses the shared PS2 accumulator and square-root implementations.
        Distance = RelativePosition.Magnitude();
        NormalisedDistance = Distance / GetRollOffFactor();
        m_ListenerVolume = GetEmittedVolume() + CAEAudioEnvironment::GetDistanceAttenuation(NormalisedDistance) +
                           CAEAudioEnvironment::GetDirectionalMikeAttenuation(RelativePosition);
    }

    m_ListenerVolume -= GetHeadroom();
}

void CAESound::GetRelativePosition(CVector *pRelativePosition)
{
    if (!GetFrontEnd())
    {
        CAEAudioEnvironment::GetPositionRelativeToCamera(pRelativePosition, GetpPosition());
    }
    else
    {
        *pRelativePosition = *GetpPosition();
    }
}

void CAESound::CalculateFrequency()
{
    if (m_FrequencyVariance > 0.0f && m_FrequencyVariance < m_RelativeFrequency)
    {
        m_RelativePlaybackFrequency =
            CAEAudioUtility::GetRandomNumberInRange(-1.0f * m_FrequencyVariance, m_FrequencyVariance) +
            m_RelativeFrequency;
    }
    else
    {
        m_RelativePlaybackFrequency = m_RelativeFrequency;
    }
}

void CAESound::UpdateFrequency()
{
    if (m_FrequencyVariance == 0.0f)
        m_RelativePlaybackFrequency = m_RelativeFrequency;
}

float CAESound::GetRelativePlaybackFrequencyWithDoppler()
{
    if (GetFrontEnd())
        return GetRelativePlaybackFrequency();
    float frequency = GetRelativePlaybackFrequency();
    return frequency * CAEAudioEnvironment::GetDopplerRelativeFrequency(
                           GetDistanceFromCameraLastFrame(), GetDistanceFromCamera(),
                           m_TimeLastPositionUpdated, m_TimePositionUpdated, GetDoppler());
}

float CAESound::GetSlowMoFrequencyScalingFactor()
{
    if (GetUnpausable())
        return 1.0f;
    if (CTimer::GetIsSlowMotionActive())
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA)
            return AE_SLOW_MO_FREQ_SCALING_FACTOR;
    }
    return 1.0f;
}

void CAESoundManager::Terminate()
{
    delete[] m_PhysicallyPlayingSoundList;
    delete[] m_ChannelPosition;
    delete[] m_PrioritisedSoundList;

    m_PhysicallyPlayingSoundList = NULL;
    m_ChannelPosition = NULL;
    m_PrioritisedSoundList = NULL;
}

// the PS2's also empties RequestNewSound's queue, telling each waiting entity it gets no sound (0x56A5B0)
void CAESoundManager::Reset()
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].StopSound();
        }
    }

    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            m_RequestedSounds[i].UnregisterWithPhysicalEntity();
            if (m_RequestedSounds[i].GetRequestUpdates() && m_RequestedSounds[i].m_pAudioEntity)
                m_RequestedSounds[i].m_pAudioEntity->VirtualChannelSoundAllocated(i, NULL);
            m_RequestedSounds[i].SetCurrentlyInUse(FALSE);
        }
    }
}

void CAESoundManager::PauseManually(Bool8 On)
{
    m_bManualPause = On;
}

// The PS2 service loop inlines nested sound helpers such as UpdateParameters and CalculateVolume.
#pragma push
#pragma inline_depth(4)
void CAESoundManager::Service()
{
    Int16 i, j, k, l;

    tSoundReference FirstFreeSlot;
    tSoundReference NextPotentialPhysicalSlot;
    float AlreadyPrioritisedSoundVolume;
    Bool8 AlreadyPrioritisedPlayPhysically;
    float ContenderSoundVolume = 0.0f;
    Bool8 ContenderPlayPhysically;
    CAESound *pSoundPlaying;
    CAESound *pTempSound;
    Int16 TimeElapsed;
    uint32 TimeNow;
    CVector RelativePosition(1.0f, 0.0f, 0.0f);

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
        m_PrioritisedSoundList[i] = -1;

    if (CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause)
    {
        TimeNow = CTimer::GetCurrentTimeInPauseMode();
        if (!m_GamePausedLastFrame)
        {
            m_TimeLastCalledUnpaused = m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
            TimeElapsed = 0;
        }
        else
        {
            TimeElapsed = TimeNow - m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
        }
        m_GamePausedLastFrame = TRUE;
    }
    else
    {
        if (!m_GamePausedLastFrame)
        {
            TimeNow = CTimer::GetTimeInMilliseconds();
            TimeElapsed = TimeNow - m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
        }
        else
        {
            TimeNow = CTimer::GetTimeInMilliseconds();
            TimeElapsed = TimeNow - m_TimeLastCalledUnpaused;
            m_TimeLastCalled = TimeNow;
        }
        m_GamePausedLastFrame = FALSE;
    }

    AEAudioHardware.GetChannelPlayTimes(m_AudioHardwareHandle, m_ChannelPosition);
    AEAudioHardware.GetVirtualChannelSoundLengths(m_VirtualChannelSoundLengths);
    AEAudioHardware.GetVirtualChannelSoundLoopStartTimes(m_VirtualChannelSoundLoopStartTimes);

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].GetSoundReference() != -1)
        {
            m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].SetPlayTime(
                m_ChannelPosition[i]);

            if (m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].GetRequestedStopped())
            {
                AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if ((CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause) &&
                !m_VirtuallyPlayingSoundList[i].GetUnpausable())
            {
                m_VirtuallyPlayingSoundList[i].UpdatePlayTime(m_VirtualChannelSoundLengths[i],
                                                              m_VirtualChannelSoundLoopStartTimes[i], 0);
            }
            else
            {
                m_VirtuallyPlayingSoundList[i].UpdatePlayTime(m_VirtualChannelSoundLengths[i],
                                                              m_VirtualChannelSoundLoopStartTimes[i], TimeElapsed);
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_ChannelPosition[i] == -1)
        {
            m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetPlayTime() == -1)
            {
                m_VirtuallyPlayingSoundList[i].SoundHasFinished();
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].UpdateParameters(m_VirtuallyPlayingSoundList[i].GetPlayTime());
        }
    }

    Int16 request = 0;
    for (i = 0; i < MAX_VIRTUAL_SOUNDS && request < m_nNumRequestedSounds; i++)
    {
        if (!m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[request].GetCurrentlyInUse())
            {
                m_VirtuallyPlayingSoundList[i] = m_RequestedSounds[request];
                m_RequestedSounds[request].UnregisterWithPhysicalEntity();
                m_VirtuallyPlayingSoundList[i].NewVPSLentry();
                if (m_VirtuallyPlayingSoundList[i].GetRequestUpdates() && m_VirtuallyPlayingSoundList[i].m_pAudioEntity)
                {
                    m_VirtuallyPlayingSoundList[i].m_pAudioEntity->VirtualChannelSoundAllocated(
                        request, &m_VirtuallyPlayingSoundList[i]);
                }
                request++;
                AEAudioHardware.RequestVirtualChannelSoundInfo(i, m_VirtuallyPlayingSoundList[i].GetSoundID(),
                                                               m_VirtuallyPlayingSoundList[i].GetBankSlotID());
            }
            else
            {
                request++;
                i--;
            }
        }
    }

    for (; request < m_nNumRequestedSounds; request++)
    {
        m_RequestedSounds[request].UnregisterWithPhysicalEntity();
        if (m_RequestedSounds[request].GetRequestUpdates() && m_RequestedSounds[request].m_pAudioEntity)
        {
            m_RequestedSounds[request].m_pAudioEntity->VirtualChannelSoundAllocated(request, NULL);
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].CalculateVolume();
        }
    }

    FirstFreeSlot = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].GetSoundReference() != -1)
        {
            CAESound *sound = &m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()];
            if (sound->GetUncancellable())
            {
                m_PrioritisedSoundList[FirstFreeSlot++] = m_PhysicallyPlayingSoundList[i].GetSoundReference();
            }
        }
    }

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() &&
            !(m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying() &&
              m_VirtuallyPlayingSoundList[i].GetUncancellable()))
        {
            ContenderSoundVolume = m_VirtuallyPlayingSoundList[i].GetListenerVolume();
            ContenderPlayPhysically = m_VirtuallyPlayingSoundList[i].GetPlayPhysically();

            for (j = m_AllocatedPhysicalChannels - 1; j >= FirstFreeSlot; j--)
            {
                if (m_PrioritisedSoundList[j] != -1)
                    break;
            }

            for (k = j; k >= FirstFreeSlot; k--)
            {
                AlreadyPrioritisedSoundVolume =
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[k]].GetListenerVolume();
                AlreadyPrioritisedPlayPhysically =
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[k]].GetPlayPhysically();

                if (ContenderSoundVolume < AlreadyPrioritisedSoundVolume &&
                    ContenderPlayPhysically <= AlreadyPrioritisedPlayPhysically)
                {
                    break;
                }
            }

            if (k != m_AllocatedPhysicalChannels - 1)
            {
                for (l = m_AllocatedPhysicalChannels - 1; l > k + 1; l--)
                {
                    m_PrioritisedSoundList[l] = m_PrioritisedSoundList[l - 1];
                }
                m_PrioritisedSoundList[k + 1] = i;
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PhysicallyPlayingSoundList[i].m_SoundReference != -1)
        {
            for (j = 0; j < m_AllocatedPhysicalChannels; j++)
            {
                if (m_PhysicallyPlayingSoundList[i].GetSoundReference() == m_PrioritisedSoundList[j])
                    break;
            }

            if (j != m_AllocatedPhysicalChannels)
            {
                m_PrioritisedSoundList[j] = -1;
            }
            else
            {
                m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()].SetPhysicallyPlaying(
                    FALSE);
                m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
                AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
            }
        }
    }

    NextPotentialPhysicalSlot = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        if (m_PrioritisedSoundList[i] != -1)
        {
            for (; NextPotentialPhysicalSlot < m_AllocatedPhysicalChannels; NextPotentialPhysicalSlot++)
            {
                if (m_PhysicallyPlayingSoundList[NextPotentialPhysicalSlot].m_SoundReference == -1)
                {
                    m_PhysicallyPlayingSoundList[NextPotentialPhysicalSlot].SetSoundReference(
                        m_PrioritisedSoundList[i]);
                    m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[i]].SetPhysicallyPlaying(TRUE);
                    pSoundPlaying = &m_VirtuallyPlayingSoundList[m_PrioritisedSoundList[i]];

                    AEAudioHardware.PlaySound(
                        m_AudioHardwareHandle, NextPotentialPhysicalSlot, pSoundPlaying->GetSoundID(),
                        pSoundPlaying->GetBankSlotID(), pSoundPlaying->GetPlayTime(),
                        pSoundPlaying->GetFrontEnd() |
                            (pSoundPlaying->GetStartPercentage() * AE_CHANNEL_START_PERCENTAGE) |
                            (pSoundPlaying->GetMusicMastered() * AE_CHANNEL_MUSIC_MASTERED) |
                            (pSoundPlaying->GetUnduckable() * AE_CHANNEL_UNDUCKABLE) |
                            (pSoundPlaying->GetUncompressable() * AE_CHANNEL_UNCOMPRESSABLE) |
                            (pSoundPlaying->GetRolledOff() * AE_CHANNEL_ROLLED_OFF) |
                            (pSoundPlaying->GetSmoothDucking() * AE_CHANNEL_SMOOTH_DUCKING) |
                            (pSoundPlaying->GetForcedFront() * AE_CHANNEL_FORCED_FRONT));

                    AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                     pSoundPlaying->GetListenerVolume(), FALSE);

                    pSoundPlaying->GetRelativePosition(&RelativePosition);
                    AEAudioHardware.SetChannelPosition(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                                                       &RelativePosition, FALSE);

                    AEAudioHardware.SetChannelFrequencyScalingFactor(m_AudioHardwareHandle, NextPotentialPhysicalSlot,
                        pSoundPlaying->GetRelativePlaybackFrequencyWithDoppler() *
                            pSoundPlaying->GetSlowMoFrequencyScalingFactor());
                    NextPotentialPhysicalSlot++;
                    break;
                }
            }
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        tSoundReference sound = m_PhysicallyPlayingSoundList[i].GetSoundReference();
        if (sound != -1)
        {
            pTempSound = &m_VirtuallyPlayingSoundList[sound];
            if (pTempSound->GetCurrentlyInUse())
            {
                if (!(CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause))
                {
                    AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, pTempSound->GetListenerVolume(), FALSE);
                    AEAudioHardware.SetChannelFrequencyScalingFactor(
                        m_AudioHardwareHandle, i,
                        (pTempSound->GetRelativePlaybackFrequencyWithDoppler() *
                            pTempSound->GetSlowMoFrequencyScalingFactor()));
                }

                else
                {
                    CAESound *sound = &m_VirtuallyPlayingSoundList[m_PhysicallyPlayingSoundList[i].GetSoundReference()];
                    if (sound->GetUnpausable())
                    {
                        AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, pTempSound->GetListenerVolume(), FALSE);
                        AEAudioHardware.SetChannelFrequencyScalingFactor(
                            m_AudioHardwareHandle, i,
                            (pTempSound->GetRelativePlaybackFrequencyWithDoppler() *
                                pTempSound->GetSlowMoFrequencyScalingFactor()));
                    }
                    else
                    {
                        AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, AE_VOLUME_SILENT, FALSE);
                        AEAudioHardware.SetChannelFrequencyScalingFactor(m_AudioHardwareHandle, i, 0.0f);
                    }
                }
                pTempSound->GetRelativePosition(&RelativePosition);
                AEAudioHardware.SetChannelPosition(m_AudioHardwareHandle, i, &RelativePosition, FALSE);
            }
        }
    }

    m_nNumRequestedSounds = 0;
    AEAudioHardware.Service();
}

// The PS2's queues the sound (0x56C380): Service hands it to its entity's VirtualChannelSoundAllocated later, and the
// caller keeps the index (its "virtual channel")
Int16 CAESoundManager::RequestNewSound(CAESound *pRequestedSound)
{
    if (m_nNumRequestedSounds >= MAX_REQUESTED_SOUNDS)
    {
        pRequestedSound->UnregisterWithPhysicalEntity();
        return -1;
    }

    m_RequestedSounds[m_nNumRequestedSounds] = *pRequestedSound;
    pRequestedSound->UnregisterWithPhysicalEntity();
    return m_nNumRequestedSounds++;
}

#pragma pop

// PS2 only, real name unknown (0x56C430): frees a virtual channel's sound, which CAETwinLoopSoundEntity's
// StopSoundAndForget calls with its halves
void CAESoundManager::CancelVirtualChannelSound(Int16 VirtualChannel)
{
    m_RequestedSounds[VirtualChannel].SetCurrentlyInUse(false);
    m_RequestedSounds[VirtualChannel].UnregisterWithPhysicalEntity();
}

// PS2 only, name unknown: the Cancel functions' arm for a queued sound, which tells its entity it gets no sound
inline void CAESoundManager::CancelRequestedSound(Int16 VirtualChannel)
{
    m_RequestedSounds[VirtualChannel].UnregisterWithPhysicalEntity();
    if (m_RequestedSounds[VirtualChannel].GetRequestUpdates() && m_RequestedSounds[VirtualChannel].m_pAudioEntity)
        m_RequestedSounds[VirtualChannel].m_pAudioEntity->VirtualChannelSoundAllocated(VirtualChannel, NULL);
    CancelVirtualChannelSound(VirtualChannel);
}

Int16 CAESoundManager::AreSoundsPlayingInBankSlot(Int16 BankSlotID)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    // the PS2's also looks in RequestNewSound's queue
    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[i].GetBankSlotID() == BankSlotID)
                return AE_SOUND_VIRTUALLY_PLAYING;
        }
    }

    return AE_SOUND_NOT_PLAYING;
}

Int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    // the PS2's also looks in RequestNewSound's queue
    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[i].GetAudioEvent() == nAudioEvent &&
                m_RequestedSounds[i].GetpAudioEntity() == pAudioEntity)
                return AE_SOUND_VIRTUALLY_PLAYING;
        }
    }

    return AE_SOUND_NOT_PLAYING;
}

Int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent,
                                                                           CAEAudioEntity *pAudioEntity,
                                                                           CPhysical *pPhysical)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    // the PS2's also looks in RequestNewSound's queue
    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[i].GetAudioEvent() == nAudioEvent &&
                m_RequestedSounds[i].GetpAudioEntity() == pAudioEntity &&
                m_RequestedSounds[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
                return AE_SOUND_VIRTUALLY_PLAYING;
        }
    }

    return AE_SOUND_NOT_PLAYING;
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntity(Int16 nAudioEvent, CAEAudioEntity *pAudioEntity)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }

    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[i].GetAudioEvent() == nAudioEvent &&
                m_RequestedSounds[i].GetpAudioEntity() == pAudioEntity)
                CancelRequestedSound(i);
        }
    }
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(Int16 nAudioEvent,
                                                                             CAEAudioEntity *pAudioEntity,
                                                                             CPhysical *pPhysical)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent &&
                m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }

    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[i].GetAudioEvent() == nAudioEvent &&
                m_RequestedSounds[i].GetpAudioEntity() == pAudioEntity &&
                m_RequestedSounds[i].GetpPhysicalEntity() == (CEntity *)pPhysical)
                CancelRequestedSound(i);
        }
    }
}

void CAESoundManager::CancelSoundsInBankSlot(Int16 BankSlotID, Bool8 Forget)
{
    Int16 i;
    Bool8 VirtuallyPlaying = FALSE;  // unused: libGTASA's DWARF (1827, const 0)

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }

    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[i].GetBankSlotID() == BankSlotID)
                CancelRequestedSound(i);
        }
    }
}

void CAESoundManager::CancelSoundsOwnedByAudioEntity(CAEAudioEntity *pAudioEntity, Bool8 Forget)
{
    Int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }

    for (i = 0; i < m_nNumRequestedSounds; i++)
    {
        if (m_RequestedSounds[i].GetCurrentlyInUse())
        {
            if (m_RequestedSounds[i].GetpAudioEntity() == pAudioEntity)
                CancelRequestedSound(i);
        }
    }
}

tSoundReference CAESoundManager::GetVirtualChannelForPhysicalChannel(tSoundReference PhysicalChannel)
{
    PhysicalChannel -= m_AudioHardwareHandle;

    if (PhysicalChannel >= 0 && PhysicalChannel < m_AllocatedPhysicalChannels)
        return m_PhysicallyPlayingSoundList[PhysicalChannel].m_SoundReference;

    return -1;
}
