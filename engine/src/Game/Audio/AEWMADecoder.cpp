// PC only: the Windows Media decoder, for the user's tracks, through the Windows Media Format SDK's synchronous reader
// in wmvcore.dll, which is loaded when the tracks are. Android doesn't have it. Written from the asm.
#include <string.h>
// before windows.h, whose MoveMemory is a macro
#include "../RwStuff/MemoryMgr.h"
#include "AEDataStream.h"
#include "AEStreamingDecoder.h"

// the Windows Media Format 9 SDK's: the original's file has drmexternals.h's 28 g_wszWMDRM_* pointers as its .data
// (8cc208), and its GUIDs are AEUserRadioTrackManager.cpp's, the first file to define them
#include "../../../deps/wmfsdk9/sdk/include/wmsdk.h"

typedef HRESULT(STDMETHODCALLTYPE *WMCreateSyncReaderFunc)(IUnknown *pUnkCert, DWORD dwRights,
                                                           IWMSyncReader **ppSyncReader);

// the two the other way round from before: the precompiled header lays out the last defined first, and the original
// has hWmvcore first (b6bad4)
// wmvcore.dll's WMCreateSyncReader, once it's loaded
WMCreateSyncReaderFunc wmvcoreLoaded;
HMODULE hWmvcore;

#include "AEWMADecoder.h"

CAEWMADecoder::CAEWMADecoder(CAEDataStream *dataStream) : CAEStreamingDecoder(dataStream)
{
    m_bInitialised = false;
    m_nBufferedBytes = 0;
}

int CAEWMADecoder::GetStreamID()
{
    return m_pStream->m_ID;
}

CAEWMADecoder::~CAEWMADecoder()
{
    if (m_bInitialised)
    {
        m_pReader->Close();
        m_pReader->Release();
    }
}

// The loop tests hr first: cl rotates that test and then threads both copies away (hr is known at each of them), so
// `total < size` stays one test at the loop's top and the arm that sets total = size goes through it
// (docs/symptoms/2026-11-15-0431-a-loop-whose-first-test-is-known-keeps-its-second-test-at-the-top.md)
long CAEWMADecoder::FillBuffer(void *pBuffer, unsigned long size)
{
    INSSBuffer *pSample = NULL;
    DWORD dwFlags = 0;
    DWORD dwOutputNum = 0;
    WORD wStreamNum = 0;
    DWORD cbSample = 0;
    unsigned long total = 0;
    BYTE *pSampleData = NULL;
    HRESULT hr = S_OK;

    if (m_nBufferedBytes > 0 && m_nBufferedBytes < size)
    {
        memcpy(pBuffer, m_Buffer, m_nBufferedBytes);
        total = m_nBufferedBytes;
        m_nBufferedBytes = 0;
    }
    else if (m_nBufferedBytes > 0)
    {
        memcpy(pBuffer, m_Buffer, size);
        memcpy(m_Buffer, &m_Buffer[size], m_nBufferedBytes - size);
        total = size;
        m_nBufferedBytes -= size;
    }

    while (SUCCEEDED(hr) && total < size)
    {
        hr = m_pReader->GetNextSample(m_wAudioStreamNum, &pSample, &m_cnsSampleTime, &m_cnsSampleDuration, &dwFlags,
                                      &dwOutputNum, &wStreamNum);
        if (SUCCEEDED(hr) && m_wAudioStreamNum == wStreamNum)
        {
            unsigned long left = size - total;
            pSample->GetBufferAndLength(&pSampleData, &cbSample);
            memcpy((uint8 *)pBuffer + total, pSampleData, cbSample < left ? cbSample : left);
            if (cbSample > left)
            {
                m_nBufferedBytes = cbSample - left;
                if (m_nBufferedBytes > sizeof(m_Buffer))
                    m_nBufferedBytes = sizeof(m_Buffer);
                memcpy(m_Buffer, &pSampleData[left], m_nBufferedBytes);
            }
            else
                m_nBufferedBytes = 0;
            total += cbSample < left ? cbSample : left;
            pSample->Release();
        }
    }
    return total;
}

// right after FillBuffer, as AEWaveDecoder.cpp and AEVorbisDecoder.cpp define theirs: its call to the later
// GetAudioStreamNumber holds it past `scalar deleting dtor', where the original's has it (502c40, then Initialise)
bool CAEWMADecoder::Initialise()
{
    bool bResult = false;
    IWMProfile *pProfile = NULL;
    WMT_STREAM_SELECTION selection = WMT_ON;
    WMT_ATTR_DATATYPE type = WMT_TYPE_QWORD;
    DWORD dwOutputNum;
    IWMOutputMediaProps *pProps;
    DWORD cbMediaType;
    IWMHeaderInfo3 *pHeaderInfo;
    WORD wCount;
    DWORD cbDuration;
    QWORD cnsDuration;

    CoInitialize(NULL);
    if (wmvcoreLoaded && SUCCEEDED(wmvcoreLoaded(NULL, 0, &m_pReader)))
    {
        if (SUCCEEDED(m_pReader->OpenStream(m_pStream)))
        {
            if (SUCCEEDED(m_pReader->QueryInterface(IID_IWMProfile, (void **)&pProfile)))
            {
                HRESULT hr = GetAudioStreamNumber(pProfile);
                if (pProfile)
                    pProfile->Release();
                pProfile = NULL;
                if (SUCCEEDED(hr))
                {
                    m_pReader->SetStreamsSelected(1, &m_wAudioStreamNum, &selection);
                    m_pReader->SetReadStreamSamples(m_wAudioStreamNum, FALSE);
                    m_pReader->SetRange(0, 0);
                    m_pReader->GetOutputNumberForStream(m_wAudioStreamNum, &dwOutputNum);
                    if (SUCCEEDED(m_pReader->GetOutputProps(dwOutputNum, &pProps)))
                    {
                        pProps->GetMediaType(NULL, &cbMediaType);
                        WM_MEDIA_TYPE *pMediaType = (WM_MEDIA_TYPE *)CMemoryMgr::Malloc(cbMediaType, 0);
                        pProps->GetMediaType(pMediaType, &cbMediaType);
                        WAVEFORMATEX *pFormat = (WAVEFORMATEX *)pMediaType->pbFormat;
                        if (pFormat && pFormat->nChannels == 2 && pFormat->wBitsPerSample == 16)
                        {
                            m_nSampleRate = pFormat->nSamplesPerSec;
                            if (SUCCEEDED(m_pReader->QueryInterface(IID_IWMHeaderInfo3, (void **)&pHeaderInfo)))
                            {
                                cbDuration = sizeof(cnsDuration);
                                pHeaderInfo->GetAttributeIndices(0, L"Duration", NULL, NULL, &wCount);
                                WORD *pIndices = (WORD *)operator new(wCount * sizeof(WORD));
                                pHeaderInfo->GetAttributeIndices(0, L"Duration", NULL, pIndices, &wCount);
                                pHeaderInfo->GetAttributeByIndexEx(0, pIndices[0], NULL, &wCount, &type, NULL,
                                                                   (BYTE *)&cnsDuration, &cbDuration);
                                m_nLengthMs = (long)(cnsDuration / 10000);
                                operator delete(pIndices);
                                pHeaderInfo->Release();
                                m_bInitialised = true;
                                if (GetStreamLengthMs() >= 7000)
                                    bResult = true;
                            }
                        }
                        CMemoryMgr::Free(pMediaType);
                    }
                    pProps->Release();
                }
            }
        }
        else
        {
            if (m_pReader)
                m_pReader->Release();
            m_pReader = NULL;
        }
    }
    m_bInitialised = bResult;
    return bResult;
}

// the SDK's samples' GetStreamNumbers, for the audio stream alone
HRESULT CAEWMADecoder::GetAudioStreamNumber(IWMProfile *pProfile)
{
    IWMStreamConfig *pStream = NULL;
    DWORD dwStreams = 0;
    GUID streamType;
    HRESULT hr;

    if (!pProfile)
        return E_INVALIDARG;

    hr = pProfile->GetStreamCount(&dwStreams);
    if (FAILED(hr))
        return hr;

    m_wAudioStreamNum = 0;
    for (DWORD i = 0; i < dwStreams; i++)
    {
        hr = pProfile->GetStream(i, &pStream);
        if (FAILED(hr))
            break;

        WORD wStreamNum = 0;
        hr = pStream->GetStreamNumber(&wStreamNum);
        if (FAILED(hr))
            break;
        hr = pStream->GetStreamType(&streamType);
        if (FAILED(hr))
            break;

        if (WMMEDIATYPE_Audio == streamType)
        {
            m_wAudioStreamNum = wStreamNum;
            break;
        }

        if (pStream)
            pStream->Release();
        pStream = NULL;
    }

    if (m_wAudioStreamNum == 0)
        hr = E_INVALIDARG;
    return hr;
}

long CAEWMADecoder::GetSampleRate()
{
    if (m_bInitialised)
        return m_nSampleRate;
    return -1;
}

long CAEWMADecoder::GetStreamLengthMs()
{
    if (m_bInitialised)
        return m_nLengthMs;
    return -1;
}

long CAEWMADecoder::GetStreamPlayTimeMs()
{
    if (m_bInitialised)
        return (m_cnsSampleTime + m_cnsSampleDuration) * 0.0001f;
    return -1;
}

void CAEWMADecoder::SetCursor(unsigned long ms)
{
    if (m_bInitialised)
        m_pReader->SetRange(ms * 10000, 0);
}

bool loadWmvcore()
{
    IWMSyncReader *pReader;

    if (wmvcoreLoaded)
        return true;

    hWmvcore = LoadLibraryA("wmvcore.dll");
    if (hWmvcore == INVALID_HANDLE_VALUE)
        return false;

    wmvcoreLoaded = (WMCreateSyncReaderFunc)GetProcAddress(hWmvcore, "WMCreateSyncReader");
    if (!wmvcoreLoaded)
    {
        FreeLibrary(hWmvcore);
        return false;
    }

    if (SUCCEEDED(wmvcoreLoaded(NULL, 0, &pReader)))
    {
        pReader->Release();
        return true;
    }
    wmvcoreLoaded = NULL;
    return false;
}

void unloadWmvcore()
{
    if (wmvcoreLoaded)
    {
        FreeLibrary(hWmvcore);
        wmvcoreLoaded = NULL;
    }
}

// WMCreateSyncReader through the loaded DLL; nothing calls it
HRESULT CreateSyncReader(IUnknown *pUnkCert, DWORD dwRights, IWMSyncReader **ppSyncReader)
{
    if (!wmvcoreLoaded)
        return E_UNEXPECTED;
    return wmvcoreLoaded(pUnkCert, dwRights, ppSyncReader);
}
