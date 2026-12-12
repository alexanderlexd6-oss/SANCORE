#include "AEStreamingChannel.h"
#include "AEStreamingDecoder.h"
#include "AEAudioUtility.h"
#include "AESmoothFadeThread.h"
#include <string.h>
#if defined(GTA_PORT)
#include <stdint.h>
#endif

// The numbers left bare in this file (#4452): the wave format's (48000 Hz, 16-bit stereo, 4 bytes a frame, 192000
// bytes a second), the silence buffer's 0x8000 bytes, the 0x10001 that keeps both channels' samples off zero, the
// play time's update every 1000 ms, the volume's hundredths of a dB (* 100.0f) and the 6 frames a stop waits

// real name unknown: named as Android's AEStreamingChannel.h:25, which marks it its own, from its use in
// CAEStreamingChannel::Play and PrepareStream, the only bit of the track flags this code tests (was 1)
#define STREAM_FLAG_LOOP 0x1

// Android's is written for OpenAL: PC's is DirectSound's, so these are reversed from this binary, with Android's names.

// The two DirectSound parametric EQ bands of each BassEQMode, in order of the effects SetFX adds. Not in Android
// real name unknown: named from its use in CAEStreamingChannel::InitialiseEQ (was unk_8cba70)
DSFXParamEq aBassEqParams[3][2] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {{80.0f, 30.0f, 4.0f}, {180.0f, 30.0f, 1.5f}},
    {{80.0f, 36.0f, -15.0f}, {80.0f, 36.0f, -15.0f}},
};

// Android's, with PC's DirectSound and no numBuffered
CAEStreamingChannel::CAEStreamingChannel(IDirectSound *pDirectSound, UInt16 channelID)
    : CAEAudioChannel(pDirectSound, channelID, 48000, 16),
      m_bLoopTrack(false),
      m_pReadBuffer(NULL),
      m_pNextStream(NULL),
      m_pCurrentStream(NULL),
      m_bNeedSwitch(false),
      m_trackStatus(STREAM_STATUS_STOPPED),
      m_bInitialised(false),
      m_bSilenced(false),
      m_bNeedToFinish(false),
      m_bEQEnabled(false),
      m_lStreamTime(0),
      m_lastSlot(0),
      m_fEQScaleFactor(1.0f),
      m_lStoppingFrameCount(0),
      m_lastWrittenSlot(0)
{
}

CAEStreamingChannel::~CAEStreamingChannel()
{
    Stop();

    if (m_pDirectSoundBuffer)
        ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)->SetFX(0, NULL, NULL);

    if (m_pSilenceBuffer)
        m_pSilenceBuffer->Release();
    m_pSilenceBuffer = NULL;

    if (m_pDirectSoundBuffer)
        m_pDirectSoundBuffer->Release();
    m_pDirectSoundBuffer = NULL;

    if (m_pCurrentStream)
    {
        delete m_pCurrentStream;
        m_pCurrentStream = NULL;
    }
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
}

// the other way round from GetActiveTrackID: the original returns -1 in line
long CAEStreamingChannel::GetLength()
{
    if (!m_pCurrentStream)
        return -1;
    return m_pCurrentStream->GetStreamLengthMs();
}

long CAEStreamingChannel::UpdatePlayTime()
{
    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARTING)
    {
        m_lPlayTime = m_trackStatus;
        return m_lPlayTime;
    }

    if (CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate < 1000)
        return GetPlayTime();

    DWORD playPos;
    m_pDirectSoundBuffer->GetCurrentPosition(&playPos, NULL);

    float streamTime = (float)m_lStreamTime;
    char lastSlot = m_lastWrittenSlot;
    // STREAM_SLOT_SIZE as a float, over the frequency's 4 bytes a sample frame a millisecond
    float readBufSizeMs = 393216.0f / ((float)m_frequency * 0.004f);
    float bufCurTime = (float)playPos / ((float)m_frequency * 0.004f);
    char playSlot = (char)(playPos / STREAM_SLOT_SIZE);

    if (playSlot == 0)
    {
        if (lastSlot == 0)
            m_lPlayTime = (long)(streamTime - readBufSizeMs + bufCurTime);
        else
            m_lPlayTime = (long)(bufCurTime + streamTime);
    }
    else
    {
        if (lastSlot == 1)
            m_lPlayTime = (long)(streamTime - readBufSizeMs + (bufCurTime - readBufSizeMs));
        else
            m_lPlayTime = (long)(bufCurTime - readBufSizeMs + streamTime);
    }

    if (m_lPlayTime >= readBufSizeMs)
        m_lPlayTime = (long)(m_lPlayTime - readBufSizeMs);

    m_lPlayTime = m_lPlayTime > 0 ? m_lPlayTime : 0;
    m_timeLastUpdate = CAEAudioUtility::GetCurrentTimeInMilliseconds();
    return m_lPlayTime < 0 ? 0 : m_lPlayTime;
}

// PC's: within a second of the last update, the play time moves on by the clock rather than being read again
long CAEStreamingChannel::GetPlayTime()
{
    if (m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_PLAYING)
    {
        if (CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate < 1000)
            return m_lPlayTime + (long)(CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate);
        return UpdatePlayTime();
    }
    return m_trackStatus;
}

int CAEStreamingChannel::GetActiveTrackID()
{
    if (m_pCurrentStream)
        return m_pCurrentStream->GetStreamID();
    return -1;
}

int CAEStreamingChannel::GetPlayingTrackID()
{
    if (m_pCurrentStream && (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED ||
                             m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_STOPPING))
        return m_pCurrentStream->GetStreamID();
    return -1;
}

void CAEStreamingChannel::Stop(bool bUpdateState)
{
    if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
        m_pDirectSoundBuffer->Stop();

    if (bUpdateState)
    {
        m_trackStatus = STREAM_STATUS_STOPPING;
        m_lStoppingFrameCount = 0;
    }
}

bool CAEStreamingChannel::InitialiseEQ()
{
    bool bWasPlaying = false;

    if (m_bEQEnabled)
        return true;

    DSEFFECTDESC effects[2];
    effects[0].dwFlags = 0;
    effects[0].dwReserved2 = 0;
    effects[0].dwReserved1 = 0;
    effects[0].dwSize = sizeof(DSEFFECTDESC);
    effects[0].guidDSFXClass = GUID_DSFX_STANDARD_PARAMEQ;
    effects[1].dwFlags = 0;
    effects[1].dwReserved2 = 0;
    effects[1].dwReserved1 = 0;
    effects[1].dwSize = sizeof(DSEFFECTDESC);
    effects[1].guidDSFXClass = GUID_DSFX_STANDARD_PARAMEQ;

    if (m_dwBufferStatus & DSBSTATUS_PLAYING)
    {
        m_pDirectSoundBuffer->Stop();
        bWasPlaying = true;
    }

    DWORD results[2];
    if (((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)->SetFX(2, effects, results) < 0)
        return false;

    IDirectSoundFXParamEq *pParamEq;
    ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)
        ->GetObjectInPath(GUID_All_Objects, 0, IID_IDirectSoundFXParamEq, (void **)&pParamEq);
    pParamEq->SetAllParameters(&aBassEqParams[BASS_EQ_NORMAL][0]);
    pParamEq->Release();
    ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)
        ->GetObjectInPath(GUID_All_Objects, 1, IID_IDirectSoundFXParamEq, (void **)&pParamEq);
    pParamEq->SetAllParameters(&aBassEqParams[BASS_EQ_NORMAL][1]);
    pParamEq->Release();

    if (bWasPlaying)
        m_pDirectSoundBuffer->Play(0, 0, DSBPLAY_LOOPING);

    m_bEQEnabled = true;
    return true;
}

void CAEStreamingChannel::RemoveEQ()
{
    bool bWasPlaying = false;

    if (m_dwBufferStatus & DSBSTATUS_PLAYING)
    {
        m_pDirectSoundBuffer->Stop();
        bWasPlaying = true;
    }

    ((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)->SetFX(0, NULL, NULL);

    if (bWasPlaying)
        m_pDirectSoundBuffer->Play(0, 0, DSBPLAY_LOOPING);

    m_bEQEnabled = false;
}

bool CAEStreamingChannel::Initialise()
{
    bool ret = false;

    CoInitialize(NULL);

    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(DSBUFFERDESC);
    desc.dwBufferBytes = STREAM_SLOT_SIZE * STREAM_NUM_SLOTS;
    desc.dwReserved = 0;
    desc.lpwfxFormat = &m_WaveFormat;
    desc.guid3DAlgorithm = GUID_NULL;
    desc.dwFlags = DSBCAPS_LOCSOFTWARE | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFX |
                   DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2;

    m_WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
    m_WaveFormat.cbSize = 0;
    m_WaveFormat.nChannels = 2;
    m_WaveFormat.wBitsPerSample = 16;
    m_WaveFormat.nSamplesPerSec = 48000;
    m_WaveFormat.nAvgBytesPerSec = 192000;
    m_WaveFormat.nBlockAlign = 4;

    if (m_pDirectSound->CreateSoundBuffer(&desc, &m_pDirectSoundBuffer, NULL) >= 0)
    {
        ret = true;
        m_bInitialised = true;
        SetOriginalFrequency(m_WaveFormat.nSamplesPerSec);
        m_pReadBuffer = m_ReadBuffer;
        m_bLooping = true;
    }

    InitialiseSilence();
    return ret;
}

void CAEStreamingChannel::InitialiseSilence()
{
    DSBUFFERDESC desc;
    desc.guid3DAlgorithm = GUID_NULL;
    desc.lpwfxFormat = &m_WaveFormat;
    desc.dwBufferBytes = 0x8000;
    desc.dwReserved = 0;
    desc.dwSize = sizeof(DSBUFFERDESC);
    desc.dwFlags = DSBCAPS_LOCSOFTWARE | DSBCAPS_GLOBALFOCUS;

    if (m_pDirectSound->CreateSoundBuffer(&desc, &m_pSilenceBuffer, NULL) >= 0)
    {
        void *pAudio;
        DWORD dwBytes;
        m_pSilenceBuffer->Lock(0, 0, &pAudio, &dwBytes, NULL, NULL, DSBLOCK_ENTIREBUFFER);
        memset(pAudio, 0, dwBytes);
        m_pSilenceBuffer->Unlock(pAudio, dwBytes, NULL, 0);
        m_pSilenceBuffer->Play(0, 0, DSBPLAY_LOOPING);
    }
}

int CAEStreamingChannel::PrepareStream(CAEStreamingDecoder *stream, Int8 SoundFlags, bool bNeedStop)
{
    if (stream == NULL || m_pDirectSoundBuffer == NULL)
        return -1;

    if (bNeedStop)
    {
        if (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED ||
            m_trackStatus == STREAM_STATUS_STARTING)
        {
            if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
                m_pDirectSoundBuffer->Stop();
        }
        m_trackStatus = STREAM_STATUS_STOPPED;
    }

    if (m_pCurrentStream)
    {
        delete m_pCurrentStream;
        m_pCurrentStream = NULL;
    }
    m_pCurrentStream = stream;

    m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;

    void *pAudio;
    DWORD dwBytes;
    if (m_pDirectSoundBuffer->Lock(0, 0, &pAudio, &dwBytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) >= 0)
    {
        unsigned long read = FillBuffer(pAudio, dwBytes);
        if (read != dwBytes)
        {
            memset((char *)pAudio + read, 0, dwBytes - read);
            m_bNeedToFinish = true;
        }
        else
            m_bNeedToFinish = false;

        for (unsigned int i = 0; i < dwBytes / 4; i++)
            ((DWORD *)pAudio)[i] |= 0x10001;

        m_pDirectSoundBuffer->Unlock(pAudio, dwBytes, NULL, 0);
    }

    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARTING &&
        m_trackStatus != STREAM_STATUS_PAUSED)
        m_trackStatus = STREAM_STATUS_READY;

    m_lastSlot = 0;

    SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

    m_bSilenced = false;
    m_bNeedSwitch = false;
    m_bShouldStop = false;

    m_pDirectSoundBuffer->SetCurrentPosition(0);

    return 0;
}

void CAEStreamingChannel::Play(Int16 StartOffsetMs, Int8 SoundFlags, float freqFac)
{
    if (m_pCurrentStream && m_pDirectSoundBuffer)
    {
        SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

        if (m_trackStatus != STREAM_STATUS_PAUSED)
            m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;

        if (m_trackStatus == STREAM_STATUS_STOPPING)
        {
            AESmoothFadeThread.CancelFade(m_pDirectSoundBuffer);
            m_pDirectSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_STOPPED;
        }

        m_trackStatus = STREAM_STATUS_STARTING;

        m_pDirectSoundBuffer->SetVolume((LONG)(m_fVol * 100.0f));
        m_pDirectSoundBuffer->Play(0, 0, DSBPLAY_LOOPING);
    }
}

int CAEStreamingChannel::SetNextStream(CAEStreamingDecoder *stream)
{
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
    m_pNextStream = stream;
    return 0;
}

unsigned long CAEStreamingChannel::FillBuffer(void *pBuf, unsigned long dwSize)
{
    unsigned long read = m_pCurrentStream->FillBuffer(pBuf, dwSize);

    if (read < dwSize)
    {
        if (m_bLoopTrack)
        {
            while (read < dwSize)
            {
                m_pCurrentStream->SetCursor(1);
#if !defined(GTA_PORT)
                read += m_pCurrentStream->FillBuffer((void *)((unsigned long)pBuf + read), dwSize - read);
#else
                // the ports' (#4835): the address in a pointer-sized integer (Windows' 64-bit unsigned long is 32 bits)
                read += m_pCurrentStream->FillBuffer((void *)((uintptr_t)pBuf + read), dwSize - read);
#endif
            }
        }
        else if (m_pNextStream)
        {
            if (m_pCurrentStream->GetSampleRate() == m_pNextStream->GetSampleRate())
            {
                if (m_pCurrentStream)
                    delete m_pCurrentStream;
                m_pCurrentStream = m_pNextStream;
                m_pNextStream = NULL;
#if !defined(GTA_PORT)
                read += m_pCurrentStream->FillBuffer((void *)((unsigned long)pBuf + read), dwSize - read);
#else
                // the ports' (#4835): the address in a pointer-sized integer (Windows' 64-bit unsigned long is 32 bits)
                read += m_pCurrentStream->FillBuffer((void *)((uintptr_t)pBuf + read), dwSize - read);
#endif
            }
            else
            {
#if !defined(GTA_PORT)
                memset((void *)((unsigned long)pBuf + read), 0, dwSize - read);
#else
                // the ports' (#4835): the address in a pointer-sized integer (Windows' 64-bit unsigned long is 32 bits)
                memset((void *)((uintptr_t)pBuf + read), 0, dwSize - read);
#endif
                read = dwSize;
                m_bSilenced = true;
            }
        }
        else
            m_trackStatus = STREAM_STATUS_STARVED;
    }

    if (m_pCurrentStream)
        m_lStreamTime = m_pCurrentStream->GetStreamPlayTimeMs();

    return read;
}

void CAEStreamingChannel::SetBassEQ(Int8 mode, float fScalingFactor)
{
    if (mode == BASS_EQ_NORMAL)
    {
        if (m_bEQEnabled)
            RemoveEQ();
        return;
    }

    if (!m_bEQEnabled && !InitialiseEQ())
        return;

    for (int i = 0; i < 2; i++)
    {
        IDirectSoundFXParamEq *pParamEq;
        if (((IDirectSoundBuffer8 *)m_pDirectSoundBuffer)
                ->GetObjectInPath(GUID_All_Objects, i, IID_IDirectSoundFXParamEq, (void **)&pParamEq) >= 0)
        {
            DSFXParamEq params = aBassEqParams[mode][i];
            params.fGain *= fScalingFactor;
            pParamEq->SetAllParameters(&params);
            pParamEq->Release();
        }
    }
}

void CAEStreamingChannel::SetReady()
{
    if (m_trackStatus == STREAM_STATUS_STOPPING)
    {
        AESmoothFadeThread.CancelFade(m_pDirectSoundBuffer);
        m_pDirectSoundBuffer->Stop();
        m_trackStatus = STREAM_STATUS_STOPPED;
    }
    if (m_trackStatus == STREAM_STATUS_STOPPED && m_pCurrentStream)
        m_trackStatus = STREAM_STATUS_READY;
}

// PC's has no test for STREAM_STATUS_PAUSED
Bool8 CAEStreamingChannel::IsSoundPlaying()
{
    if (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED ||
        m_trackStatus == STREAM_STATUS_STOPPING || m_trackStatus == STREAM_STATUS_STARTING)
        return true;
    return false;
}

void CAEStreamingChannel::SetFrequencyScalingFactor(float fScalingFactor)
{
    if (fScalingFactor == 0.0f)
    {
        if (m_pDirectSoundBuffer && m_trackStatus != STREAM_STATUS_PAUSED && IsBufferPlaying())
        {
            if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
                m_pDirectSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_PAUSED;
        }
    }
    else
    {
        SetFrequency(m_originalFrequency * fScalingFactor);

        if (m_trackStatus == STREAM_STATUS_PAUSED)
        {
            if (m_pDirectSoundBuffer)
            {
                m_pDirectSoundBuffer->SetVolume(DSBVOLUME_MIN);
                m_pDirectSoundBuffer->Play(0, 0, m_bLooping ? DSBPLAY_LOOPING : 0);
                if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, m_fVol, STREAM_FADE_TIME, false))
                    m_pDirectSoundBuffer->SetVolume((LONG)(m_fVol * 100.0f));
            }
            m_trackStatus = STREAM_STATUS_STARTING;
        }
    }
}

void CAEStreamingChannel::Pause()
{
    if (m_pDirectSoundBuffer && IsBufferPlaying())
    {
        if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, STREAM_FADE_TIME, true))
            m_pDirectSoundBuffer->Stop();
        m_trackStatus = STREAM_STATUS_PAUSED;
    }
}

// The starved arm falls into the slot's refill and the other arms sit after the refill's epilogue, jumping back to it:
// the original tests the status once more, through a flag the starved arm sets, before the other arms (an else-if chain
// keeps them in source order with the refill after them, 102 instructions off; a second `m_trackStatus` test is kept
// as a compare). The slot is unsigned (movzx).
void CAEStreamingChannel::Service()
{
    unsigned long read = 0;

    UpdateStatus();

    if (m_dwBufferStatus & DSBSTATUS_PLAYING)
    {
        if (m_trackStatus == STREAM_STATUS_STARTING)
            m_trackStatus = STREAM_STATUS_PLAYING;
        else if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARVED)
        {
            if (m_trackStatus == STREAM_STATUS_STOPPING)
            {
                if (++m_lStoppingFrameCount > 6)
                    m_pDirectSoundBuffer->Stop();
            }
            else
            {
                m_lStoppingFrameCount = 0;
                if (m_trackStatus != STREAM_STATUS_READY && m_trackStatus == STREAM_STATUS_STOPPED)
                    m_pDirectSoundBuffer->Stop();
            }
        }
    }
    else if (m_trackStatus == STREAM_STATUS_STOPPING)
        m_trackStatus = STREAM_STATUS_STOPPED;

    if (m_trackStatus == STREAM_STATUS_PLAYING && !m_dwBufferStatus)
        m_trackStatus = STREAM_STATUS_PAUSED;

    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARVED &&
        m_trackStatus != STREAM_STATUS_PAUSED)
        return;

    if (m_pCurrentStream->GetSampleRate() != m_originalFrequency)
        SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

    DWORD playPos;
    m_pDirectSoundBuffer->GetCurrentPosition(&playPos, NULL);
    UInt8 playSlot = (UInt8)(playPos / STREAM_SLOT_SIZE);

    if (playSlot == m_lastSlot)
        return;

    bool bStarved = false;
    if (m_trackStatus == STREAM_STATUS_STARVED)
    {
        bStarved = true;
        if (m_bShouldStop)
        {
            m_pDirectSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_STOPPED;
            m_bShouldStop = false;
            return;
        }
        read = 0;
        m_bShouldStop = true;
    }
    if (!bStarved)
    {
        if (m_bSilenced)
        {
            read = 0;
            m_bSilenced = false;
            m_bNeedSwitch = true;
        }
        else if (m_bNeedSwitch)
        {
            CAEStreamingDecoder *tempStream = m_pNextStream;
            m_pNextStream = NULL;
            m_trackStatus = STREAM_STATUS_PAUSED;
#if defined(GTA_FIXES)
            // A fix of PC's own bug (#4696): PC's (4f2550) calls Stop(false) here, which asks the smooth fade thread
            // to fade the buffer out over 35 ms and stop it at the end. The Play below doesn't cancel that fade (it
            // only does for STREAM_STATUS_STOPPING, and the status is PAUSED), so the fade stops the buffer after it
            // has started the next track: a track at another sample rate from the one before goes silent, and the
            // stream stays on it. The buffer only holds the silence FillBuffer wrote (m_bSilenced), so it is stopped
            // at once, with any fade on it cancelled, as Play and SetReady stop a stopping buffer
            AESmoothFadeThread.CancelFade(m_pDirectSoundBuffer);
            m_pDirectSoundBuffer->Stop();
#else
            Stop(false);
#endif
            PrepareStream(tempStream, 0, false);
            Play(0, 0, 1.0f);
            return;
        }
        else if (!m_bNeedToFinish)
        {
            read = FillBuffer(m_pReadBuffer, STREAM_SLOT_SIZE);
            m_lastWrittenSlot = playSlot;
        }
        else
        {
            m_trackStatus = STREAM_STATUS_STARVED;
            return;
        }
    }

    void *pAudio;
    DWORD dwBytes;
    if (m_pDirectSoundBuffer->Lock(m_lastSlot * STREAM_SLOT_SIZE, STREAM_SLOT_SIZE, &pAudio, &dwBytes, NULL, NULL,
                                   0) >= 0)
    {
        if (read > 0)
            memcpy(pAudio, m_pReadBuffer, read < dwBytes ? read : dwBytes);
        memset((char *)pAudio + read, 0, 0x60000 - read);

        for (unsigned int i = 0; i < dwBytes / 4; i++)
            ((DWORD *)pAudio)[i] |= 0x10001;

        m_pDirectSoundBuffer->Unlock(pAudio, dwBytes, NULL, 0);
    }

    m_lastSlot = playSlot;
}
