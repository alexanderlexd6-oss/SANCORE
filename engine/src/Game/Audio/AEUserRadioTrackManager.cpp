// PC only: the user track player (the asm's userTracksStuff, b6b970), which scans "User Tracks" in My Documents into
// sa-ufiles.dat (the paths) and sa-utrax.dat (where each one is in it), and makes a decoder for one. Written from the
// asm. The member names are what the labels and the other files' declarations already call them.
// The file is named after libGTASA's AEUserRadioTrackManager.cpp, a unit with no code and only the C library's types in
// its DWARF, as AEPCBankLoader.cpp's and AEPCTrackLoader.cpp's are (#3751), so all of it is under a PC define. The
// original's objects sort in plain ASCII order within a folder, and this object's code (4f2ee0), .rdata (860178), EH
// tables (8934e4), .data (8cbab8), .bss (b6b96c) and initialisers (84cd40) all sit between AETwinLoopSoundManager.cpp's
// and AEVehicleAudioEntity.cpp's, where that name sorts (#3750, nam). The class keeps the asm's name: PC's isn't known.
#include <windows.h>
// the original's file defines ShlGuid.h's 145 GUIDs (isguids.h's three among them) at 860178-860a88, after the
// Windows Media ones and before its strings, in its .rdata's run: ShlGuid.h read under INITGUID gives exactly those,
// in that order (cl emits the later definitions first, so it comes ahead of wmsdk.h), and ShlObj.h reads it only
// without INITGUID, so it comes before that. DirectInput's GUIDs aren't in the run (the original has them at 858634,
// among the first objects' data), so dinput.h, which Frontend.h reads through controllerconfig.h, was read before
// INITGUID. Uuid.lib's shguids.obj has the same GUIDs, which LINK would pull and put among the libraries' data
#include "../FrontEnd/Frontend.h"
// the Linux port has no shell links or Windows Media: its decoders are port/linux/audio/usertracks_ffmpeg.cpp's
#ifndef PLATFORM_LINUX
#include <initguid.h>
#include <shlguid.h>
#include <shlobj.h>
// the Windows Media Format 9 SDK's: the original's file has wmsdkidl.h's 139 GUIDs (EXTERN_GUID's selectany
// definitions) and drmexternals.h's g_wszWMDRM_* strings at 85f440, after its MAX_HORIZ_MOUSE_ACCEL, and the strings'
// pointers start its .data (8cbab8)
#include "../../../deps/wmfsdk9/sdk/include/wmsdk.h"
#endif
#include <stdio.h>
#include <string.h>
#include <vector>
#include "AEAudioUtility.h"
#include "AEDataStream.h"
#include "AEStreamingDecoder.h"
#include "AEWaveDecoder.h"
#include "../RwStuff/MemoryMgr.h"
// the original's file works out Camera.h's MIN_HORIZONTAL_ACCEL at startup (84cd40, #383): its 0.005 at 85f43c comes
// after AETwinLoopSoundManager.cpp's .rdata and before this file's Windows Media GUIDs, and its store, b6b96c, right
// before userTracksStuff
#include "../Core/Camera.h"
#include "AEUserRadioTrackManager.h"
#include "AEVorbisDecoder.h"
#include "AudioFileQT.h"

#include "AEWMADecoder.h"

struct tUserTrackFileType
{
    char m_Extension[8];
    Int32 m_nType;
};

// 8cbb28: an mp3 is QuickTime's, or Windows Media's without it (InitializeUtrax)
tUserTrackFileType audioFileTypes[8] = {
    {".ogg", USER_TRACK_OGG},       {".mp3", USER_TRACK_QUICKTIME}, {".wav", USER_TRACK_WAV},
    {".wma", USER_TRACK_WMA},       {".wmv", USER_TRACK_WMA},       {".aac", USER_TRACK_QUICKTIME},
    {".m4a", USER_TRACK_QUICKTIME}, {".mov", USER_TRACK_QUICKTIME},
};

void CUserTracksStuff::SetScanState(Int32 state)
{
    m_nScanState = state;
}

// FileMgr.h isn't in the unit's precompiled header (precompiled_vtimer.h): its line is where the original's run has
// CFileMgr::GetCurrentDirectory's copy (4f2f70), after this file's first function. Parsed after windows.h, its own
// #undef of GetCurrentDirectory runs here. A build that reads FileMgr.h before windows.h (tools/modern.py's forced
// precompiled.h) skips that #undef, and windows.h's macro would make CFileMgr::GetCurrentDirectory GetCurrentDirectoryA,
// so the file has its own as well (it calls the A functions by name; #4459)
#undef GetCurrentDirectory
#include "../Core/FileMgr.h"

CUserTracksStuff::CUserTracksStuff()
{
    m_pTrackInfo = NULL;
    m_bTracksLoaded = false;
    m_bInitialised = false;
    m_nNumTracks = 0;
    m_nScanState = USER_TRACKS_SCAN_IDLE;
}

CUserTracksStuff userTracksStuff;

CUserTracksStuff::~CUserTracksStuff()
{
}

// AudioEngine's Shutdown calls it
void CUserTracksStuff::Func4f2fb0()
{
    if (m_bTracksLoaded && m_pTrackInfo)
        CMemoryMgr::Free(m_pTrackInfo);
    unloadWmvcore();
    unloadQuickTime();
}

// defined ahead of readSaUtraxDat, which it calls: the forward call holds it to cl 13's second pass, and the original
// has it there, after the first run of the std copies (4f3360-4f35a0) and with CreateDecoder, not right after
// SetLastTrackID (#3750, std)
bool CUserTracksStuff::InitializeUtrax()
{
    m_bTracksLoaded = m_bInitialised = readSaUtraxDat();
    for (Int32 i = 0; i < NUM_USER_TRACK_TYPES; i++)
        m_bDecoderAvailable[i] = false;
    m_bDecoderAvailable[USER_TRACK_OGG] = true;
    m_bDecoderAvailable[USER_TRACK_WAV] = true;
    m_bDecoderAvailable[USER_TRACK_WMA] = loadWmvcore();
    m_bDecoderAvailable[USER_TRACK_QUICKTIME] = loadQuickTime();
    if (!m_bDecoderAvailable[USER_TRACK_QUICKTIME])
        audioFileTypes[1].m_nType = USER_TRACK_WMA;
    return true;
}

bool CUserTracksStuff::readSaUtraxDat()
{
    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("sa-utrax.dat", "rb");
    CFileMgr::SetDir("");
#if defined(GTA_PORT)
    // the ports': a FILE pointer above 2 GB (on 32-bit Linux, one from a thread's malloc arena: the stream thread's) is
    // negative as an s_native; PC's heap is below it
    if (!file)
#else
    if (file <= 0)
#endif
        return false;

    Int32 size = CFileMgr::GetTotalSize(file);

    if (size == 0)
    {
        CFileMgr::CloseFile(file);
        return false;
    }
    m_nNumTracks = (UInt32)size / sizeof(tUserTrackInfo);
    m_pTrackInfo = (tUserTrackInfo *)CMemoryMgr::Malloc(size, 0);
    CFileMgr::Read(file, (char *)m_pTrackInfo, size);
    CFileMgr::CloseFile(file);
    return true;
}

// a new[] copy of the track's path, or NULL
char *CUserTracksStuff::GetTrackPath(Int32 TrackID)
{
    if (TrackID >= m_nNumTracks)
        return NULL;

    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("sa-ufiles.dat", "rb");
    CFileMgr::SetDir("");
#if defined(GTA_PORT)
    if (!file)  // as in readSaUtraxDat
#else
    if (file < 0)
#endif
        return NULL;

    char *pPath = new char[m_pTrackInfo[TrackID].m_nPathLength + 1];

    CFileMgr::Seek(file, m_pTrackInfo[TrackID].m_nPathOffset, SEEK_SET);
    CFileMgr::Read(file, pPath, m_pTrackInfo[TrackID].m_nPathLength);
    CFileMgr::CloseFile(file);
    pPath[m_pTrackInfo[TrackID].m_nPathLength] = '\0';
    return pPath;
}

// where a shortcut goes, a new[] copy, or NULL
char *CUserTracksStuff::RetrievePathFromShortcutFile(const char *pShortcut)
{
#if defined(PLATFORM_LINUX)
    // the Linux port has no shell links: a symbolic link in "User Tracks" stands for a shortcut, and the scan follows
    // it as a file or folder (the port's FindFirstFileA and GetFileAttributesA see through it)
    return NULL;
#else
    IShellLinkA *pShellLink;
    IPersistFile *pPersistFile;
    WIN32_FIND_DATAA FindData;
    WCHAR WidePath[MAX_PATH];

    if (FAILED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkA, (void **)&pShellLink)))
        return NULL;
    if (FAILED(pShellLink->QueryInterface(IID_IPersistFile, (void **)&pPersistFile)))
    {
        pShellLink->Release();
        return NULL;
    }
    MultiByteToWideChar(CP_ACP, 0, pShortcut, -1, WidePath, MAX_PATH);
    if (FAILED(pPersistFile->Load(WidePath, STGM_READ)))
    {
        pPersistFile->Release();
        pShellLink->Release();
        return NULL;
    }

    char *pPath = new char[MAX_PATH];
    HRESULT Result = pShellLink->GetPath(pPath, MAX_PATH, &FindData, SLGP_SHORTPATH);

    pPersistFile->Release();
    pShellLink->Release();
    return SUCCEEDED(Result) ? pPath : NULL;
#endif
}

Int32 CUserTracksStuff::getAudioFileTypeByName(const char *pName)
{
    const char *pExtension = strrchr(pName, '.');

    if (!pExtension)
        return USER_TRACK_NONE;
    for (UInt32 i = 0; i < 8; i++)
    {
        if (!_stricmp(audioFileTypes[i].m_Extension, pExtension))
            return audioFileTypes[i].m_nType;
    }
    return USER_TRACK_NONE;
}

// the next track by the play mode, or -1
Int32 CUserTracksStuff::GetNextTrackID()
{
    if (m_nNumTracks == 0)
        return -1;

    switch (FrontEndMenuManager.m_PrefsPlayMode)
    {
    case AE_PLAY_MODE_RADIO:
    case AE_PLAY_MODE_RANDOM:
    {
        Int32 TrackID;

        do
            TrackID = CAEAudioUtility::GetRandomNumberInRange(0, m_nNumTracks - 1);
        while (m_nNumTracks > 1 && TrackID == FrontEndMenuManager.m_PrefsLastUserTrackID);
        FrontEndMenuManager.m_PrefsLastUserTrackID = TrackID;
        return TrackID;
    }
    case AE_PLAY_MODE_SEQUENTIAL:
        FrontEndMenuManager.m_PrefsLastUserTrackID = (FrontEndMenuManager.m_PrefsLastUserTrackID + 1) % m_nNumTracks;
        return FrontEndMenuManager.m_PrefsLastUserTrackID;
    }
    return -1;
}

bool CUserTracksStuff::IsShortcutFile(const char *pName)
{
    const char *pExtension = strrchr(pName, '.');

    if (pExtension && !_stricmp(pExtension, ".lnk"))
        return true;
    return false;
}

void CUserTracksStuff::CancelScan()
{
    TerminateThread(m_hThread, 0);
    CFileMgr::SetDirMyDocuments();
    DeleteFileA("sa-ufiles.dat");
    DeleteFileA("sa-utrax.dat");
    CFileMgr::SetDir("");
    m_nScanState = USER_TRACKS_SCAN_IDLE;
}

Int8 CUserTracksStuff::GetPlayMode()
{
    return FrontEndMenuManager.m_PrefsPlayMode;
}

void CUserTracksStuff::SetLastTrackID(Int32 TrackID)
{
    if (TrackID != -1)
        FrontEndMenuManager.m_PrefsLastUserTrackID = TrackID;
}

// a decoder for one of the tracks, or NULL
CAEStreamingDecoder *CUserTracksStuff::CreateDecoder(Int32 TrackID)
{
    if (!m_bTracksLoaded)
        return NULL;
#if defined(GTA_FIXES)
    // PC's media scan at startup (AEAudioHardwarePC.cpp's, with the auto scan on) runs before InitializeUtrax, which is
    // what gives .mp3 to Windows Media when QuickTime isn't there, so that scan types an .mp3 QuickTime's and, without
    // QuickTime, it's never played (only a scan from the menu, after InitializeUtrax, types it Windows Media's): such a
    // track's type is taken again from its extension, as the table now has it
    if (TrackID >= 0 && TrackID < m_nNumTracks && m_pTrackInfo[TrackID].m_nType == USER_TRACK_QUICKTIME &&
        !m_bDecoderAvailable[USER_TRACK_QUICKTIME])
    {
        char *pTypePath = GetTrackPath(TrackID);

        if (pTypePath)
        {
            m_pTrackInfo[TrackID].m_nType = getAudioFileTypeByName(pTypePath);
            delete[] pTypePath;
        }
    }
#endif
    if (TrackID < 0 || TrackID >= m_nNumTracks || !m_bDecoderAvailable[m_pTrackInfo[TrackID].m_nType])
        return NULL;

    char *pPath = GetTrackPath(TrackID);

    if (!pPath)
        return NULL;
    CAEStreamingDecoder *pDecoder = NULL;

    if (m_pTrackInfo[TrackID].m_nType == USER_TRACK_QUICKTIME)
        pDecoder = new CAudioFileQT(pPath, TrackID);
    else
    {
        CAEDataStream *pStream = new CAEDataStream(TrackID, pPath, 0, 0, false);

        if (!pStream)
            return NULL;

        CFileMgr::SetDirMyDocuments();
        bool bInitialised = pStream->Initialise();
        CFileMgr::SetDir("");
        if (!bInitialised)
        {
            delete pStream;
            return NULL;
        }

        switch (m_pTrackInfo[TrackID].m_nType)
        {
        case USER_TRACK_OGG:
            pDecoder = new CAEVorbisDecoder(pStream, true);
            break;
        case USER_TRACK_WAV:
            pDecoder = new CAEWaveDecoder(pStream);
            break;
        case USER_TRACK_WMA:
            pDecoder = new CAEWMADecoder(pStream);
            break;
        }
        if (!pDecoder)
            delete pStream;
    }
    return pDecoder;
}

// writes the paths of the tracks in a folder, and in the folders in it, to sa-ufiles.dat, and adds a
// tUserTrackInfo for each one to pTracks; the shortcuts in "User Tracks" itself are followed. The number of tracks
Int32 CUserTracksStuff::writeSaUtraxDat(char *pPath, std::vector<tUserTrackInfo *> *pTracks, s_native file,
                                        Int32 *pOffset, Int32 depth)
{
    WIN32_FIND_DATAA FindData;

    if (depth >= 15)
        return 0;

    char *pSearch = new char[lstrlenA(pPath) + 6];

    lstrcpyA(pSearch, pPath);
    lstrcatA(pSearch, "\\*.*");
    Int32 numTracks = 0;
    HANDLE hFind = FindFirstFileA(pSearch, &FindData);
    delete[] pSearch;
    if (hFind != INVALID_HANDLE_VALUE)
    {
    do
    {
        if (FindData.cFileName[0] == '.')
            continue;
        if (FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            char *pFolder = new char[lstrlenA(pPath) + lstrlenA(FindData.cFileName) + 2];

            lstrcpyA(pFolder, pPath);
            lstrcatA(pFolder, "\\");
            lstrcatA(pFolder, FindData.cFileName);
            numTracks += writeSaUtraxDat(pFolder, pTracks, file, pOffset, depth + 1);
            delete[] pFolder;
        }
        else if (depth == 0 && IsShortcutFile(FindData.cFileName))
        {
            char *pShortcut = new char[lstrlenA(pPath) + lstrlenA(FindData.cFileName) + 2];

            lstrcpyA(pShortcut, pPath);
            lstrcatA(pShortcut, "\\");
            lstrcatA(pShortcut, FindData.cFileName);
            char *pTarget = RetrievePathFromShortcutFile(pShortcut);
            delete[] pShortcut;
            if (!pTarget)
                continue;

            DWORD attributes = GetFileAttributesA(pTarget);

            if (attributes != INVALID_FILE_ATTRIBUTES)
            {
                // the folder falls through to the delete below with the track: its own delete and `continue` give
                // other registers and the track's stores the other way round
                if (attributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    numTracks += writeSaUtraxDat(pTarget, pTracks, file, pOffset, 1);
                }
                else if (getAudioFileTypeByName(pTarget))
                {
                    UInt16 length = lstrlenA(pTarget);
                    tUserTrackInfo *pInfo = new tUserTrackInfo;

                    pInfo->m_nPathOffset = *pOffset;
                    pInfo->m_nPathLength = length;
                    pInfo->m_nType = getAudioFileTypeByName(pTarget);
                    CFileMgr::Write(file, pTarget, length);
                    pTracks->push_back(pInfo);
                    numTracks++;
                    *pOffset += length;
                }
            }
            delete[] pTarget;
        }
        else if (getAudioFileTypeByName(FindData.cFileName))
        {
            char *pFile = new char[lstrlenA(pPath) + lstrlenA(FindData.cFileName) + 2];

            lstrcpyA(pFile, pPath);
            lstrcatA(pFile, "\\");
            lstrcatA(pFile, FindData.cFileName);
            UInt16 length = lstrlenA(pFile);
            tUserTrackInfo *pInfo = new tUserTrackInfo;

            pInfo->m_nPathOffset = *pOffset;
            pInfo->m_nPathLength = length;
            pInfo->m_nType = getAudioFileTypeByName(pFile);
            CFileMgr::Write(file, pFile, length);
            delete[] pFile;
            pTracks->push_back(pInfo);
            numTracks++;
            *pOffset += length;
        }
    } while (FindNextFileA(hFind, &FindData));
    FindClose(hFind);
    }
    return numTracks;
}

// startUtraxThread's thread: the scan of My Documents' "User Tracks"
DWORD WINAPI writeUtraxThread(LPVOID pParam)
{
    CUserTracksStuff *pUserTracks = (CUserTracksStuff *)pParam;
    Int32 offset = 0;

    CoInitialize(NULL);
    std::vector<tUserTrackInfo *> tracks;

    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("sa-ufiles.dat", "wb");

    if (!file)
    {
        pUserTracks->m_nScanState = USER_TRACKS_SCAN_FAILED;
        return 0;
    }

    char *pPath = new char[lstrlenA(CFileMgr::GetCurrentDirectory()) + 15];

    lstrcpyA(pPath, CFileMgr::GetCurrentDirectory());
    lstrcatA(pPath, "\\User Tracks\\");
    Int32 numTracks = pUserTracks->writeSaUtraxDat(pPath, &tracks, file, &offset, 0);
    delete[] pPath;
    CFileMgr::CloseFile(file);
    file = CFileMgr::OpenFile("sa-utrax.dat", "wb");
    if (numTracks == 1)
        CFileMgr::Write(file, (char *)tracks[0], sizeof(tUserTrackInfo));
    for (UInt32 i = 0; i < tracks.size(); i++)
    {
        CFileMgr::Write(file, (char *)tracks[i], sizeof(tUserTrackInfo));
        delete tracks[i];
    }
    CFileMgr::CloseFile(file);
    CFileMgr::SetDir("");
    FrontEndMenuManager.m_PrefsLastUserTrackID = 0;
    pUserTracks->m_nScanState = USER_TRACKS_SCAN_DONE;
    CoUninitialize();
    return 0;
}

// true when the scan has finished, either way; the first call starts it
bool CUserTracksStuff::startUtraxThread()
{
    bool bFinished = false;

    switch (m_nScanState)
    {
    case USER_TRACKS_SCAN_IDLE:
        m_nScanState = USER_TRACKS_SCAN_RUNNING;
        m_hThread = CreateThread(NULL, 0, writeUtraxThread, this, 0, &m_ThreadID);
        return false;
    case USER_TRACKS_SCAN_RUNNING:
        return false;
    case USER_TRACKS_SCAN_DONE:
    case USER_TRACKS_SCAN_FAILED:
        bFinished = true;
        break;
    }
    return bFinished;
}
