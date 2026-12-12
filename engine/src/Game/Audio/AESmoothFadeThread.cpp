#include "AESmoothFadeThread.h"
#include "AEAudioUtility.h"
#include "../Maths/Maths.h"
#include <prerelease/dsound.h>

#include "AEAudioChannel.h"

CAESmoothFadeThread::CAESmoothFadeThread()
    : m_Thread(INVALID_HANDLE_VALUE),
      unk_4(0),
      m_bInitialised(false),
      m_bActive(false),
      m_numRequests(0),
      m_lastRequest(0)
{
    m_currentTime = 0;
    m_nSmoothFades = 0;
}

CAESmoothFadeThread::~CAESmoothFadeThread()
{
}

void CAESmoothFadeThread::InitialiseRequestSlots()
{
    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        m_fadeRequests[i].oalSource = NULL;
    }
}

void CAESmoothFadeThread::Start()
{
    m_bActive = true;
    ResumeThread(m_Thread);
}

void CAESmoothFadeThread::Stop()
{
    m_bActive = false;
}

void CAESmoothFadeThread::WaitForExit()
{
    WaitForSingleObject(m_Thread, INFINITE);
}

void CAESmoothFadeThread::CancelFade(IDirectSoundBuffer *oalSource)
{
    if (m_bSmoothFadesDisabled)
        return;

    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
            m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
    }
}

// volDiff's difference is bracketed: without the brackets cl stores it right after the switch's first compare, where
// the original keeps it until currentVol and startVol are stored
bool CAESmoothFadeThread::RequestFade(IDirectSoundBuffer *oalSource, float finishVolume, Int16 duration, bool shouldStop)
{
    bool foundSlot;
    float currentVol;
    int slot;
    DWORD status;
    LONG volume;

    foundSlot = false;

    if (!m_bInitialised || m_bSmoothFadesDisabled)
        return false;

    oalSource->GetStatus(&status);
    if (!(status & DSBSTATUS_PLAYING))
        return false;

    oalSource->GetVolume(&volume);
    currentVol = volume * 0.01f;

    if (currentVol == finishVolume || CMaths::Eq(currentVol, finishVolume, 0.01f))
    {
        if (shouldStop)
            oalSource->Stop();

        return true;
    }

    for (int i = 0; i < m_nSmoothFades; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_IDLE)
        {
            if (!foundSlot)
            {
                foundSlot = true;
                slot = i;
            }
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[i].oalSource == oalSource &&
                duration - (m_currentTime - m_fadeRequests[i].timeRequested) > 1)
            {
                slot = i;
                foundSlot = true;
                break;
            }
        }
    }

    if (foundSlot)
    {
        if (m_fadeRequests[slot].state == AE_FADE_STATE_ACTIVE)
        {
            if (m_fadeRequests[slot].shouldStop)
                return true;
        }
        else
        {
            g_numSoundChannelsUsed++;
            oalSource->AddRef();
            m_fadeRequests[slot].oalSource = oalSource;
        }

        m_fadeRequests[slot].currentVol = currentVol;
        m_fadeRequests[slot].startVol = currentVol;
        m_fadeRequests[slot].finishVol = finishVolume;
        m_fadeRequests[slot].volDiff = (finishVolume - currentVol);
        m_fadeRequests[slot].shouldStop = shouldStop;

        switch (duration)
        {
        case -1:
            if ((status & DSBSTATUS_LOCHARDWARE) == DSBSTATUS_LOCHARDWARE)
                duration = 20;
            else
                duration = 30;
            break;
        case -2:
            if ((status & DSBSTATUS_LOCHARDWARE) == DSBSTATUS_LOCHARDWARE)
                duration = 20;
            else
                duration = 28;
            break;
        }

        m_fadeRequests[slot].duration = duration;
        m_fadeRequests[slot].timeRequested = m_currentTime;
        m_fadeRequests[slot].state = AE_FADE_STATE_ACTIVE;
    }

    return foundSlot;
}

void CAESmoothFadeThread::SetBufferVolume(IDirectSoundBuffer *oalSource, float volume)
{
    if (!m_bSmoothFadesDisabled)
    {
        for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
        {
            if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource == oalSource)
            {
                if (m_fadeRequests[i].shouldStop)
                    return;

                if (volume == m_fadeRequests[i].finishVol || CMaths::Eq(m_fadeRequests[i].finishVol, volume, 0.01f))
                    return;

                m_fadeRequests[i].state = AE_FADE_STATE_CANCELLED;
                break;
            }
        }
    }

    oalSource->SetVolume((LONG)(volume * 100.0f));
}

void CAESmoothFadeThread::Service()
{
    float currentVol;
    LONG volume = 0;

    m_currentTime = (UInt32)CAEAudioUtility::GetCurrentTimeInMilliseconds();

    for (int i = 0; i < MAX_SMOOTH_FADE_REQUESTS; i++)
    {
        if (m_fadeRequests[i].state == AE_FADE_STATE_ACTIVE && m_fadeRequests[i].oalSource)
        {
            if (m_currentTime >= m_fadeRequests[i].timeRequested)
            {
                if (m_currentTime - m_fadeRequests[i].timeRequested >= m_fadeRequests[i].duration)
                {
                    m_fadeRequests[i].oalSource->GetVolume(&volume);
                    currentVol = volume * 0.01f;

                    if (m_fadeRequests[i].shouldStop || currentVol == m_fadeRequests[i].currentVol ||
                        CMaths::Eq(currentVol, m_fadeRequests[i].currentVol, 0.01f))
                    {
                        m_fadeRequests[i].oalSource->SetVolume((LONG)(m_fadeRequests[i].finishVol * 100.0f));

                        if (m_fadeRequests[i].shouldStop)
                            m_fadeRequests[i].oalSource->Stop();
                    }

                    g_numSoundChannelsUsed--;

                    if (m_fadeRequests[i].oalSource)
                        m_fadeRequests[i].oalSource->Release();

                    m_fadeRequests[i].oalSource = NULL;
                    m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
                }
                else
                {
                    float LinearVolDiff = CMaths::Pow(10.0f, m_fadeRequests[i].volDiff / 20.0f) - 1.0f;

                    currentVol =
                        (float)(m_currentTime - m_fadeRequests[i].timeRequested) / m_fadeRequests[i].duration;
                    m_fadeRequests[i].currentVol =
                        m_fadeRequests[i].startVol + CMaths::Log10(currentVol * LinearVolDiff + 1.0f) * 20.0f;
                    m_fadeRequests[i].oalSource->SetVolume((LONG)(m_fadeRequests[i].currentVol * 100.0f));
                }
            }
        }
        else if (m_fadeRequests[i].state == AE_FADE_STATE_CANCELLED)
        {
            g_numSoundChannelsUsed--;

            if (m_fadeRequests[i].oalSource)
                m_fadeRequests[i].oalSource->Release();

            m_fadeRequests[i].oalSource = NULL;
            m_fadeRequests[i].state = AE_FADE_STATE_IDLE;
        }
    }
}

DWORD CAESmoothFadeThread::SmoothFadeProc(LPVOID param)
{
    // the thread's parameter is the object (the DWARF's name for it)
    CAESmoothFadeThread *_this = (CAESmoothFadeThread *)param;

    while (_this->m_bActive)
    {
        _this->Service();
        Sleep(1);
    }

    return 0;
}

bool CAESmoothFadeThread::Initialise()
{
    InitialiseRequestSlots();

    m_Thread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)SmoothFadeProc, this, CREATE_SUSPENDED, &unk_4);
    if (m_Thread == INVALID_HANDLE_VALUE)
    {
        m_bInitialised = false;
        return false;
    }

    SetThreadPriority(m_Thread, THREAD_PRIORITY_NORMAL);
    m_bSmoothFadesDisabled = false;
    m_bInitialised = true;
    return true;
}
