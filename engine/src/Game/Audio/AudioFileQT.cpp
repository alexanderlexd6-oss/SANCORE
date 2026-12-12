// PC only: the QuickTime decoder, for the user's tracks that Windows Media and the others can't read, through
// QuickTime for Windows (QTML) and a sound converter on the movie's first sound track. Android doesn't have it. Written
// from the asm.
#include <stddef.h>
#include "AEDataStream.h"
#include "AEStreamingDecoder.h"
// the original's file works out Camera.h's MIN_HORIZONTAL_ACCEL at startup (84cb50, #383): its 0.005 at 85f36c comes
// right before CAudioFileQT's vtable, and its store, b61d74, right after g_quickTimeLoaded
#include "../Core/Camera.h"
#include "AudioFileQT.h"

// the rest of QuickTime 6's, as far as the decoder goes: QTML's functions are C ones
enum
{
    noErr = 0,
    siUnknownInfoType = -231,
    invalidTrack = -2009,
    invalidMedia = -2008,
    variableCompression = -2,
    // deps/qt6sdk's CIncludes: Files.h's, then Sound.h's
    fsRdPerm = 0x01,
    siClientAcceptsVBR = 'cvbr',
    siDecompressionParams = 'wave',
    kSoundNotCompressed = 'NONE',
    kExtendedSoundData = (1 << 14),
    kExtendedSoundSampleCountNotValid = 1L << 0,
    kExtendedSoundBufferSizeValid = 1L << 1,
    kExtendedSoundCommonFrameSizeValid = 1L << 3
};

#pragma pack(push, 2)
struct FSSpec
{
    short vRefNum;
    long parID;
    unsigned char name[256];
};

struct FInfo
{
    OSType fdType;
    OSType fdCreator;
    unsigned short fdFlags;
    struct
    {
        short v;
        short h;
    } fdLocation;
    short fdFldr;
};

struct SoundDescription
{
    long descSize;
    OSType dataFormat;
    long resvd1;
    short resvd2;
    short dataRefIndex;
    short version;
    short revlevel;
    long vendor;
    short numChannels;
    short sampleSize;
    short compressionID;
    short packetSize;
    UnsignedFixed sampleRate;
};
#pragma pack(pop)

typedef SoundDescription **SoundDescriptionHandle;

extern "C" OSErr InitializeQTML(long flag);
extern "C" void TerminateQTML();
extern "C" OSErr EnterMovies();
extern "C" void ExitMovies();
extern "C" OSErr GetMoviesError();
extern "C" OSErr MemError();
extern "C" Handle NewHandle(long byteCount);
extern "C" void DisposeHandle(Handle h);
extern "C" long GetHandleSize(Handle h);
extern "C" void HLock(Handle h);
extern "C" void HUnlock(Handle h);
extern "C" void MoveHHi(Handle h);
extern "C" Ptr NewPtr(long byteCount);
extern "C" void DisposePtr(Ptr p);
extern "C" void BlockMoveData(const void *srcPtr, void *destPtr, long byteCount);
extern "C" OSErr NativePathNameToFSSpec(char *inName, FSSpec *outFile, long flags);
extern "C" OSErr FSpGetFInfo(const FSSpec *spec, FInfo *fndrInfo);
extern "C" OSErr OpenMovieFile(const FSSpec *fileSpec, short *resRefNum, signed char permission);
extern "C" OSErr CloseMovieFile(short resRefNum);
extern "C" OSErr NewMovieFromFile(Movie *theMovie, short resRefNum, short *resId, unsigned char *resName,
                                  short newMovieFlags, Boolean *dataRefWasChanged);
extern "C" void DisposeMovie(Movie theMovie);
extern "C" Track GetMovieIndTrackType(Movie theMovie, long index, OSType trackType, long flags);
extern "C" Media GetTrackMedia(Track theTrack);
extern "C" TimeValue GetMediaDuration(Media theMedia);
extern "C" void GetMediaSampleDescription(Media theMedia, long index, SoundDescriptionHandle descH);
extern "C" OSErr GetMediaSample(Media theMedia, Handle dataOut, long maxSizeToGrow, long *size, TimeValue time,
                                TimeValue *sampleTime, TimeValue *durationPerSample, Handle sampleDescriptionH,
                                long *sampleDescriptionIndex, long maxNumberOfSamples, long *numberOfSamples,
                                short *sampleFlags);
extern "C" OSErr GetSoundDescriptionExtension(SoundDescriptionHandle desc, Handle *extension, OSType idType);
extern "C" OSErr SoundConverterOpen(const SoundComponentData *inputFormat, const SoundComponentData *outputFormat,
                                    SoundConverter *sc);
extern "C" OSErr SoundConverterClose(SoundConverter sc);
extern "C" OSErr SoundConverterSetInfo(SoundConverter sc, OSType selector, void *infoPtr);
extern "C" OSErr SoundConverterBeginConversion(SoundConverter sc);
extern "C" OSErr SoundConverterFillBuffer(SoundConverter sc, SoundConverterFillBufferDataUPP fillBufferDataUPP,
                                          void *fillBufferDataRefCon, void *outputBuffer,
                                          unsigned long outputBufferByteSize, unsigned long *bytesWritten,
                                          unsigned long *framesWritten, unsigned long *outputFlags);

// what the sound track's description gives, where the decoder reads it
struct tQTSoundInfo
{
    long _pad0;
    long numChannels;  // 0x04
    UnsignedFixed sampleRate;  // 0x08
    unsigned char _padC[0x28 - 0xc];
    OSType format;  // 0x28
    unsigned char _pad2C[0x38 - 0x2c];
    short compressionID;  // 0x38
    unsigned char _pad3A[0x3e - 0x3a];
    short sampleSize;  // 0x3e
    long _pad40;
};

#if defined(GTASA_PORT_NO_QUICKTIME)
// A build without QuickTime for Windows to link (the IDE projects' Normal|x64: QuickTime has no 64-bit build, #4835),
// as on a PC without QuickTime: loadQuickTime is false, so InitializeUtrax leaves the QuickTime decoder unavailable,
// .mp3 goes to Windows Media and CreateDecoder makes no CAudioFileQT (.aac, .m4a and .mov aren't played). The class is
// here for the CreateDecoder that names it, with what PC's members return when Initialise has failed
CAudioFileQT::CAudioFileQT(char *pPath, int TrackID) : CAEStreamingDecoder(NULL)
{
    m_pPath = pPath;
    m_bInitialised = false;
    m_nTrackID = TrackID;
}

int CAudioFileQT::GetStreamID()
{
    return m_nTrackID;
}

CAudioFileQT::~CAudioFileQT()
{
    if (m_pPath)
        delete m_pPath;
}

bool loadQuickTime()
{
    return false;
}

void unloadQuickTime()
{
}

bool CAudioFileQT::Initialise()
{
    return false;
}

long CAudioFileQT::FillBuffer(void *, unsigned long)
{
    return -1;
}

long CAudioFileQT::GetSampleRate()
{
    return -1;
}

void CAudioFileQT::SetCursor(unsigned long)
{
}

long CAudioFileQT::GetStreamLengthMs()
{
    return -1;
}

long CAudioFileQT::GetStreamPlayTimeMs()
{
    return -1;
}
#else
bool g_quickTimeLoaded;

CAudioFileQT::CAudioFileQT(char *pPath, int TrackID) : CAEStreamingDecoder(NULL)
{
    m_pPath = pPath;
    m_bInitialised = false;
    m_Movie = NULL;
    m_Media = NULL;
    m_nTrackID = TrackID;
}

int CAudioFileQT::GetStreamID()
{
    return m_nTrackID;
}

CAudioFileQT::~CAudioFileQT()
{
    if (m_pPath)
        delete m_pPath;
    if (m_bInitialised)
    {
        DisposeMovie(m_Movie);
        DisposeHandle(m_FillData.hSource);
        SoundConverterClose(m_SoundConverter);
    }
}

// QuickTime is PC only, so the original's layout is the evidence for this order: its `??_G` (4e7c50) comes out at the
// end of cl 13's first pass, ahead of loadQuickTime (4e7c70) and Initialise (4e7cb0), so both were held, and a
// function is held when it calls one defined after it (docs/symptoms/2026-11-28-0533-cpx-*). Defined here, ahead of
// StartQuickTime and GetMovieMedia, they are; the prototypes are what that order needs
OSErr StartQuickTime();
OSErr GetMovieMedia(char *pPath, Movie *outMovie, Media *outMedia);
OSErr GetSoundDescription(Media media, Ptr *outAtom, tQTSoundInfo *outInfo);
Boolean FillBufferDataProc(SoundComponentData **outData, void *inRefCon);

bool loadQuickTime()
{
    return StartQuickTime() == noErr;
}

void unloadQuickTime()
{
    ExitMovies();
    TerminateQTML();
}

bool CAudioFileQT::Initialise()
{
    tQTSoundInfo info;
    Ptr pAtom = NULL;

    if (GetMovieMedia(m_pPath, &m_Movie, &m_Media) != noErr)
        return false;
    if (GetSoundDescription(m_Media, &pAtom, &info) != noErr)
        return false;

    m_InputFormat.flags = 0;
    m_InputFormat.format = info.format;
    m_InputFormat.numChannels = info.numChannels;
    m_InputFormat.sampleSize = info.sampleSize;
    m_InputFormat.sampleRate = info.sampleRate;
    m_InputFormat.sampleCount = 0;
    m_InputFormat.buffer = NULL;
    m_InputFormat.reserved = 0;

    m_OutputFormat.flags = 0;
    m_OutputFormat.format = kSoundNotCompressed;
    m_OutputFormat.numChannels = 2;
    m_OutputFormat.sampleSize = 16;
    m_OutputFormat.sampleRate = 44100 << 16;
    m_OutputFormat.sampleCount = 0;
    m_OutputFormat.buffer = NULL;
    m_OutputFormat.reserved = 0;

    m_FillData.isSourceVBR = info.compressionID == variableCompression;

    if (SoundConverterOpen(&m_InputFormat, &m_OutputFormat, &m_SoundConverter) != noErr)
        return false;

    SoundConverterSetInfo(m_SoundConverter, siClientAcceptsVBR, (void *)true);
    OSErr err = SoundConverterSetInfo(m_SoundConverter, siDecompressionParams, pAtom);
    if (pAtom)
        DisposePtr(pAtom);
    if (err != siUnknownInfoType && err != noErr)
        return false;

    if (SoundConverterBeginConversion(m_SoundConverter) != noErr)
        return false;

    m_FillData.sourceMedia = m_Media;
    m_FillData.getMediaAtThisTime = 0;
    m_FillData.sourceDuration = GetMediaDuration(m_Media);
    m_FillData.isThereMoreSource = true;
    m_FillData.maxBufferSize = 0x10000;
    m_FillData.hSource = NewHandle(m_FillData.maxBufferSize);
    if (MemError() != noErr)
        return false;
    MoveHHi(m_FillData.hSource);
    HLock(m_FillData.hSource);

    m_FillData.compData.desc = m_InputFormat;
    m_FillData.compData.desc.buffer = (unsigned char *)*m_FillData.hSource;
    m_FillData.compData.desc.flags = kExtendedSoundData;
    m_FillData.compData.recordSize = sizeof(ExtendedSoundComponentData);
    m_FillData.compData.extendedFlags = kExtendedSoundSampleCountNotValid | kExtendedSoundBufferSizeValid;
    if (m_FillData.isSourceVBR)
        m_FillData.compData.extendedFlags |= kExtendedSoundCommonFrameSizeValid;
    m_FillData.compData.bufferSize = 0;

    m_FillBufferUPP = FillBufferDataProc;
    m_nSampleRate = 44100;
    m_fSamplesPerMs = 44.1f;
    m_nLengthMs = m_FillData.sourceDuration * (1.0f / 44.1f);

    m_bInitialised = true;
    if (GetStreamLengthMs() < 7000)
        m_bInitialised = false;
    return m_bInitialised;
}

long CAudioFileQT::FillBuffer(void *pBuffer, unsigned long size)
{
    unsigned long bytesWritten = 0;
    unsigned long framesWritten = 0;
    unsigned long outputFlags = 0;

    if (!m_bInitialised)
        return -1;

    SoundConverterFillBuffer(m_SoundConverter, m_FillBufferUPP, &m_FillData, pBuffer, size, &bytesWritten,
                             &framesWritten, &outputFlags);
    return bytesWritten;
}

long CAudioFileQT::GetSampleRate()
{
    if (m_bInitialised == false)
        return -1;
    else
        return m_nSampleRate;
}

void CAudioFileQT::SetCursor(unsigned long ms)
{
    if (m_bInitialised)
        m_FillData.getMediaAtThisTime = ms * m_fSamplesPerMs;
}

long CAudioFileQT::GetStreamLengthMs()
{
    if (m_bInitialised)
        return m_nLengthMs;
    return -1;
}

long CAudioFileQT::GetStreamPlayTimeMs()
{
    if (m_bInitialised)
        return m_FillData.getMediaAtThisTime / m_fSamplesPerMs;
    return -1;
}

// nothing calls it: loadQuickTime has its own copy
OSErr StartQuickTime()
{
    OSErr err;

    if (!g_quickTimeLoaded)
    {
        err = InitializeQTML(0);
        if (err != noErr)
            return err;
        err = EnterMovies();
        if (err != noErr)
            return err;
    }
    g_quickTimeLoaded = true;
    return noErr;
}

// the movie in the file at the path, and its first sound track's media
// Every error leaves through one `bail:` return, the error idiom of Apple's QuickTime sample code, so most likely the
// original's (maintainer, #3296, closing #2827). QuickTime is PC only, so libGTASA has nothing for this function. The
// original's `mov eax, 0FFFFF827h` is a variable's 32-bit def, not
// a returned constant (`mov ax`, #2568), so invalidTrack shares its return with other defs; with all four failures on
// that return, cl splits it per def before colouring, so FSpGetFInfo's and OpenMovieFile's results stay in eax,
// NewMovieFromFile's leaves through the 16-bit `mov ax, si`, and esi's save stays after the early tests (#2597). The
// direct `return err;`/`return invalidTrack;` text gives `mov ax`, and the forms with only some failures on `bail` put
// esi's save at the entry or make the last copy `mov eax, esi`. VC10 compiles this text to Steam's copy (4f2c60) byte
// for byte, as it did the direct returns, so Steam doesn't choose between them. Forms tried are on #127.
// (fm-2827, 2026-11-18) Flat `if (err == noErr) { ... }` blocks in sequence, one per call, with the track test inside
// the last one or in a block of its own, are the nested form's 66 bytes (esi saved at the entry). The body in a
// `do { ... break; } while (0);` with each `goto bail;` a `break;` matches, but it is the same jump spelled otherwise.
OSErr GetMovieMedia(char *pPath, Movie *outMovie, Media *outMedia)
{
    FSSpec file;
    FInfo info;
    short refNum;
    short resID;
    Movie movie = NULL;
    Boolean wasChanged;
    OSErr err;

    NativePathNameToFSSpec(pPath, &file, 0);
    err = FSpGetFInfo(&file, &info);
    if (err != noErr)
        goto bail;

    resID = 0;
    err = OpenMovieFile(&file, &refNum, fsRdPerm);
    if (err != noErr)
        goto bail;
    err = NewMovieFromFile(&movie, refNum, &resID, NULL, 1, &wasChanged);
    CloseMovieFile(refNum);
    if (err != noErr)
        goto bail;

    Track track = GetMovieIndTrackType(movie, 1, 'soun', 1);
    if (!track)
    {
        err = invalidTrack;
        goto bail;
    }

    *outMedia = GetTrackMedia(track);
    if (!*outMedia)
        err = invalidMedia;
    *outMovie = movie;
bail:
    return err;
}

// the sound track's format, and its decompression atom if it has one
OSErr GetSoundDescription(Media media, Ptr *outAtom, tQTSoundInfo *outInfo)
{
    Handle extension;
    OSErr err;

    SoundDescriptionHandle desc = (SoundDescriptionHandle)NewHandle(0);
    GetMediaSampleDescription(media, 1, desc);
    err = GetMoviesError();
    if (err == noErr)
    {
        extension = NewHandle(0);
        if (GetSoundDescriptionExtension(desc, &extension, siDecompressionParams) == noErr)
        {
            long size = GetHandleSize(extension);
            HLock(extension);
            *outAtom = NewPtr(size);
            err = MemError();
            BlockMoveData(*extension, *outAtom, size);
            HUnlock(extension);
        }
        else
            err = noErr;

        outInfo->format = (*desc)->dataFormat;
        outInfo->numChannels = (*desc)->numChannels;
        outInfo->sampleSize = (*desc)->sampleSize;
        outInfo->sampleRate = (*desc)->sampleRate;
        outInfo->compressionID = (*desc)->compressionID;
    }

    if (extension)
        DisposeHandle(extension);
    if (desc)
        DisposeHandle((Handle)desc);
    return err;
}

// the sound converter's callback: the next samples of the sound track
Boolean FillBufferDataProc(SoundComponentData **outData, void *inRefCon)
{
    tQTFillBufferData *pFillData = (tQTFillBufferData *)inRefCon;

    if (pFillData->getMediaAtThisTime >= pFillData->sourceDuration)
    {
        pFillData->isThereMoreSource = false;
        pFillData->compData.desc.buffer = NULL;
        pFillData->compData.desc.sampleCount = 0;
        pFillData->compData.bufferSize = 0;
        pFillData->compData.commonFrameSize = 0;
    }

    if (pFillData->isThereMoreSource)
    {
        long sourceBytesReturned;
        long numberOfSamples;
        TimeValue sourceReturnedTime;
        TimeValue durationPerSample;

        OSErr err = GetMediaSample(pFillData->sourceMedia, pFillData->hSource, pFillData->maxBufferSize,
                                   &sourceBytesReturned, pFillData->getMediaAtThisTime, &sourceReturnedTime,
                                   &durationPerSample, NULL, NULL, 0, &numberOfSamples, NULL);
        if (err != noErr || sourceBytesReturned == 0)
        {
            pFillData->isThereMoreSource = false;
            pFillData->compData.desc.buffer = NULL;
            pFillData->compData.desc.sampleCount = 0;
            pFillData->compData.bufferSize = 0;
            pFillData->compData.commonFrameSize = 0;
        }

        pFillData->getMediaAtThisTime = sourceReturnedTime + durationPerSample * numberOfSamples;
        pFillData->compData.desc.sampleCount = durationPerSample * numberOfSamples;
        pFillData->compData.bufferSize = sourceBytesReturned;
        if (pFillData->isSourceVBR)
            pFillData->compData.commonFrameSize = sourceBytesReturned / numberOfSamples;
    }

    *outData = &pFillData->compData.desc;
    return pFillData->isThereMoreSource;
}
#endif
