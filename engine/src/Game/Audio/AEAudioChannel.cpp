#include "AEAudioChannel.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESmoothFadeThread.h"
#include "../Maths/Vector.h"
#include <stdlib.h>
// The EAX 4.0 SDK's eax.h (deps/eax40) under <initguid.h>, as dsound.h's GUIDs are in conversations.cpp: its 22 GUIDs
// (85eedc-85f03c), selectany, which cl writes last defined first, ahead of this file's vtable. This file is the first in
// link order of the two that read them (AEAudioHardwarePC.cpp sets EAXPROPERTYID_EAX40_Context's property 2 to
// EAXPROPERTYID_EAX40_FXSlot0). The asm's labels were unk_85ef9c (EAXPROPERTYID_EAX40_Source), unk_85efdc
// (EAXPROPERTYID_EAX40_FXSlot0) and EAX_GUIDS (EAXPROPERTYID_EAX40_Context)
#include <initguid.h>
#include "../../../deps/eax40/include/eax.h"

// from this binary: Android's channel is written for OpenAL, and this one for DirectSound, so little of it could be kept

int g_numSoundChannelsUsed;

// the values SetReverbAndDepth sets as FXSlot0's property 2 (the original's .data, 48 of them: 0 to 22 and 2, then 1
// to 23 and 3)
// real name unknown: named from its use in CAEAudioChannel::SetReverbAndDepth (was unk_8ac198)
Int32 aReverbEnvironments[48] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 2,
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 3,
};

CAEAudioChannel::CAEAudioChannel(IDirectSound *pDirectSound, UInt16 channelID, UInt32 frequency, UInt16 bitsPerSample)
{
    m_dwFlags = 0;
    m_dwBufferStatus = 0;
    m_pDirectSound = pDirectSound;
    m_channelID = channelID;
    m_WaveFormat.wBitsPerSample = bitsPerSample;
    m_frequency = frequency;
    m_WaveFormat.cbSize = 0;
    m_WaveFormat.nBlockAlign = 2;
    m_WaveFormat.nChannels = 1;
    m_WaveFormat.nSamplesPerSec = frequency;
    m_originalFrequency = frequency;
    m_WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
    m_WaveFormat.nAvgBytesPerSec = (bitsPerSample >> 3) * frequency;
    m_fVol = AE_VOLUME_SILENT;

    m_pDirectSoundBuffer = NULL;
    m_pDirectSound3DBuffer = NULL;

    m_bPaused = false;
    m_bLooping = false;
    m_bShouldStop = false;
}

CAEAudioChannel::~CAEAudioChannel()
{
    if (m_pDirectSoundBuffer)
        g_numSoundChannelsUsed--;

    if (m_pDirectSoundBuffer)
        m_pDirectSoundBuffer->Release();
    m_pDirectSoundBuffer = NULL;

    if (m_pDirectSound3DBuffer)
        m_pDirectSound3DBuffer->Release();
    m_pDirectSound3DBuffer = NULL;
}

// Android's place (AEAudioChannel.cpp:36), ahead of IsBufferPlaying: the forward call holds it to the second pass,
// after CAEAudioChannel's scalar deleting destructor, as the original has it (4d7c00, 4d7c60)
void CAEAudioChannel::SetVolume(float fVolume)
{
    if (m_pDirectSoundBuffer)
    {
        if (IsBufferPlaying() && abs((int)(fVolume - m_fVol)) > 60.0f)
        {
            if (fVolume > m_fVol)
            {
                if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, fVolume, -2, false))
                    AESmoothFadeThread.SetBufferVolume(m_pDirectSoundBuffer, fVolume);
            }
            else
            {
                if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, fVolume, -1, false))
                    AESmoothFadeThread.SetBufferVolume(m_pDirectSoundBuffer, fVolume);
            }
        }
        else
        {
            AESmoothFadeThread.SetBufferVolume(m_pDirectSoundBuffer, fVolume);
        }

        m_fVol = fVolume;
    }
}

void CAEAudioChannel::SetPosition(CVector *pPosition)
{
    if (m_pDirectSoundBuffer && m_pDirectSound3DBuffer)
        m_pDirectSound3DBuffer->SetPosition(pPosition->x, pPosition->y, pPosition->z, DS3D_DEFERRED);
}

float CAEAudioChannel::GetVolume()
{
    return m_fVol;
}

Bool8 CAEAudioChannel::IsBufferPlaying()
{
    return m_dwBufferStatus & DSBSTATUS_PLAYING;
}

UInt32 CAEAudioChannel::GetCurrentPlaybackPosition()
{
    DWORD dwPosition = 0;

    if (m_pDirectSoundBuffer)
        m_pDirectSoundBuffer->GetCurrentPosition(&dwPosition, NULL);

    return dwPosition;
}

Int16 CAEAudioChannel::ConvertFromBytesToMS(UInt32 dwBytes)
{
    // libGTASA's DWARF: ReturnVal (286), its location list starting at -1; the call's row is 289:14, `ReturnVal = `
    Int32 ReturnVal = -1;

    ReturnVal = CAEAudioUtility::ConvertFromBytesToMS(dwBytes, m_WaveFormat.nSamplesPerSec, m_WaveFormat.nChannels);

    return ReturnVal;
}

Int32 CAEAudioChannel::ConvertFromMsToBytes(UInt32 dwMs)
{
    return CAEAudioUtility::ConvertFromMSToBytes(dwMs, m_WaveFormat.nSamplesPerSec, m_WaveFormat.nChannels);
}

// Android's place (AEAudioChannel.cpp:103), ahead of SetFrequency, which holds it to the second pass after SetVolume
// (4d7d00)
void CAEAudioChannel::SetFrequencyScalingFactor(float fScalingFactor)
{
    if (fScalingFactor == 0.0f)
    {
        if (m_pDirectSoundBuffer && !m_bPaused && IsBufferPlaying())
        {
            if (!AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, AE_VOLUME_SILENT, -1, true))
                m_pDirectSoundBuffer->Stop();
        }

        m_bPaused = true;
    }
    else
    {
        SetFrequency(m_originalFrequency * fScalingFactor);

        if (m_bPaused)
        {
            if (m_pDirectSoundBuffer)
            {
                DWORD dwPosition = 0;
                bool bFadeIn;

                m_pDirectSoundBuffer->GetCurrentPosition(&dwPosition, NULL);

                bFadeIn = dwPosition > 0;
                if (bFadeIn)
                    m_pDirectSoundBuffer->SetVolume(DSBVOLUME_MIN);

                m_pDirectSoundBuffer->Play(0, 0, m_bLooping != 0);

                if (bFadeIn && !AESmoothFadeThread.RequestFade(m_pDirectSoundBuffer, m_fVol, -2, false))
                    m_pDirectSoundBuffer->SetVolume((LONG)(m_fVol * 100.0f));
            }

            m_bPaused = false;
        }
    }
}

Bool8 CAEAudioChannel::Lost()
{
    do
    {
        if (m_pDirectSoundBuffer->Restore() == DSERR_BUFFERLOST)
            Sleep(10);
    } while (m_pDirectSoundBuffer->Restore() == DSERR_BUFFERLOST);

    return true;
}

void CAEAudioChannel::SetFrequency(UInt16 frequency)
{
    if (m_frequency != frequency)
    {
        m_frequency = frequency;

        if (m_pDirectSoundBuffer)
            m_pDirectSoundBuffer->SetFrequency(frequency);
    }
}

void CAEAudioChannel::SetOriginalFrequency(UInt16 frequency)
{
    SetFrequency(frequency);

    m_originalFrequency = frequency;
}

Bool8 CAEAudioChannel::SetReverbAndDepth(Int8 Reverb, Int32 Depth)
{
    Int32 ScaledDepth = Depth * 100;
    Bool8 bResult = false;
    IKsPropertySet *pPropertySet;

    if (m_pDirectSoundBuffer && m_pDirectSound3DBuffer && AEAudioHardware.GetEAXState() == 1)
    {
        pPropertySet = NULL;

        if (m_pDirectSound3DBuffer->QueryInterface(IID_IKsPropertySet, (void **)&pPropertySet) >= 0)
        {
            if (pPropertySet->Set(EAXPROPERTYID_EAX40_FXSlot0, 2, NULL, 0, &aReverbEnvironments[Reverb], 4) >= 0 &&
                pPropertySet->Set(EAXPROPERTYID_EAX40_FXSlot0, 5, NULL, 0, &ScaledDepth, 4) >= 0)
                bResult = true;

            if (pPropertySet)
                pPropertySet->Release();
        }
    }

    return bResult;
}

void CAEAudioChannel::UpdateEnvironmentWithSoundType(Bool8 bSomething)
{
    IKsPropertySet *pPropertySet;
    Int32 Value;

    if (m_pDirectSoundBuffer && m_pDirectSound3DBuffer && AEAudioHardware.GetEAXState() == 1)
    {
        pPropertySet = NULL;

        if (m_pDirectSound3DBuffer->QueryInterface(IID_IKsPropertySet, (void **)&pPropertySet) == 0)
        {
            Value = -10000;
            if (bSomething)
                Value = 0;

            pPropertySet->Set(EAXPROPERTYID_EAX40_Source, 7, NULL, 0, &Value, 4);

            if (pPropertySet)
                pPropertySet->Release();
        }
    }
}

void CAEAudioChannel::UpdateStatus()
{
    m_pDirectSoundBuffer->GetStatus(&m_dwBufferStatus);

    if (m_dwBufferStatus & DSBSTATUS_BUFFERLOST)
        Lost();
}
