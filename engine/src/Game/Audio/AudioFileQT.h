// PC only: the QuickTime decoder (AudioFileQT.cpp), for the user's tracks that Windows Media and the others can't
// read. Android doesn't have it.
#pragma once

#include "AEStreamingDecoder.h"

// QuickTime 6's, as far as the decoder goes: QTML's functions are C ones
typedef short OSErr;
typedef unsigned long OSType;
typedef long TimeValue;
typedef unsigned long UnsignedFixed;
typedef unsigned char Boolean;
typedef char *Ptr;
typedef char **Handle;
typedef struct MovieType **Movie;
typedef struct TrackType **Track;
typedef struct MediaType **Media;
typedef struct OpaqueSoundConverter *SoundConverter;

struct SoundComponentData
{
    long flags;
    OSType format;
    short numChannels;
    short sampleSize;
    UnsignedFixed sampleRate;
    long sampleCount;
    unsigned char *buffer;
    long reserved;
};

struct ExtendedSoundComponentData
{
    SoundComponentData desc;
    long recordSize;
    long extendedFlags;
    long bufferSize;
    long frameCount;
    long *frameSizesArray;
    long commonFrameSize;
    void *extensionsPtr;
    long extensionsSize;
    unsigned long bufferFlags;
    unsigned long bufferFlagsMask;
};

typedef Boolean (*SoundConverterFillBufferDataUPP)(SoundComponentData **outData, void *inRefCon);

// what the sound converter's callback reads the sound track with, as in QuickTime's samples
struct tQTFillBufferData
{
    ExtendedSoundComponentData compData;  // 0x00
    Handle hSource;  // 0x44
    Media sourceMedia;  // 0x48
    TimeValue getMediaAtThisTime;  // 0x4c
    TimeValue sourceDuration;  // 0x50
    unsigned long maxBufferSize;  // 0x54
    Boolean isThereMoreSource;  // 0x58
    Boolean isSourceVBR;  // 0x59
};

// 0xc4 bytes
class CAudioFileQT : public CAEStreamingDecoder
{
    char *m_pPath;  // 0x08
    bool m_bInitialised;  // 0x0c
#if defined(PLATFORM_LINUX) || defined(GTASA_PORT_USERTRACKS_FFMPEG)
    // the Linux port's, and the IDE projects' Normal|x64's (#4835): FFmpeg in place of QuickTime's movie, media and
    // sound converter (port/linux/audio/usertracks_ffmpeg.cpp)
    struct tPortAudioFile *m_pFile;
#else
    Movie m_Movie;  // 0x10
    Media m_Media;  // 0x14
    SoundConverter m_SoundConverter;  // 0x18
    SoundComponentData m_InputFormat;  // 0x1c
    SoundComponentData m_OutputFormat;  // 0x38
    tQTFillBufferData m_FillData;  // 0x54
    SoundConverterFillBufferDataUPP m_FillBufferUPP;  // 0xb0
#endif
    int m_nTrackID;  // 0xb4
    long m_nLengthMs;  // 0xb8
    long m_nSampleRate;  // 0xbc
    float m_fSamplesPerMs;  // 0xc0

public:
    CAudioFileQT(char *pPath, int TrackID);
    virtual bool Initialise();
    virtual long FillBuffer(void *, unsigned long);
    virtual long GetStreamLengthMs();
    virtual long GetStreamPlayTimeMs();
    virtual void SetCursor(unsigned long);
    virtual long GetSampleRate();
    virtual ~CAudioFileQT();
    virtual int GetStreamID();
};

// QuickTime's DLLs (PC only): loaded for the user track player
bool loadQuickTime();
void unloadQuickTime();
