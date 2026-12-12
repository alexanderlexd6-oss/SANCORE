// PC only: the Windows Media decoder (AEWMADecoder.cpp), for the user track player, and its DLL, loaded for it. Android
// doesn't have it. PC's declaration needs the Windows Media Format SDK's wmsdk.h included first, as its includers do
#pragma once

#include "AEStreamingDecoder.h"

// 0x20038 bytes
class CAEWMADecoder : public CAEStreamingDecoder
{
#if defined(PLATFORM_LINUX)
    // the Linux port's: FFmpeg reading the track's data stream, as wmvcore's sync reader reads it on PC
    // (port/linux/audio/usertracks_ffmpeg.cpp, which defines it)
    bool m_bInitialised;
    struct tPortAudioFile *m_pFile;
#else
    bool m_bInitialised;  // 0x08
    QWORD m_cnsSampleTime;  // 0x10: the last sample's
    QWORD m_cnsSampleDuration;  // 0x18
    uint8 m_Buffer[0x20000];  // 0x20: what was left of the last sample
    unsigned long m_nBufferedBytes;  // 0x20020
    WORD m_wAudioStreamNum;  // 0x20024
    long m_nSampleRate;  // 0x20028
    long m_nLengthMs;  // 0x2002c
    IWMSyncReader *m_pReader;  // 0x20030

    HRESULT GetAudioStreamNumber(IWMProfile *pProfile);
#endif

public:
    CAEWMADecoder(CAEDataStream *dataStream);
    virtual bool Initialise();
    virtual long FillBuffer(void *, unsigned long);
    virtual long GetStreamLengthMs();
    virtual long GetStreamPlayTimeMs();
    virtual void SetCursor(unsigned long);
    virtual long GetSampleRate();
    virtual ~CAEWMADecoder();
    virtual int GetStreamID();
};

bool loadWmvcore();
void unloadWmvcore();
