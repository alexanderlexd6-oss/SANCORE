// win/osw.cpp for Linux: the game's platform layer (skeleton/platform.h's ps* functions, osw.h's and win.h's), its
// entry point and its main loop, on the port's window layer (platform.h: SDL2, or headless).
//
// It follows osw.cpp's logic where that is the game's: WinMain's state machine (start-up splashes, the two movies,
// the front end, the game), psSelectDevice's choice of a video mode, MainWndProc's handling of focus, keys and the
// mouse, gtaTranslateShiftKey, InitUserDirectories' folders and CGamma. What is Windows' only has no counterpart: the
// single-instance event, sticky keys, the multi-monitor dialog, the CPU, OS, DirectX and memory checks, the code
// checksum and the DVD drive search. The movies are osw.cpp's own code (CreateVideoPlayer and the rest, the movie
// states, their pause on focus) on movie/dshow_ffmpeg.cpp's DirectShow (FFmpeg). DirectInput's mouse and pads are
// osw.cpp's own code, on platform/dinput_port.cpp's DirectInput (the window layer's mouse and pads).
#include <chrono>
#include "platform.h"

#include <windows.h>
#include <d3d9.h>
#include <prerelease/dinput.h>
#include <prerelease/dshow.h>

#include <rwcore.h>
#include <rwplcore.h>

#include <execinfo.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <stdarg.h>
#include <strings.h>
#include <ctype.h>
#include <map>
#include <string>
#include <vector>

#include "Core/Camera.h"
#include "Animation/CutsceneMgr.h"
#include "Core/player.h"
#include "Core/Pools.h"
#include "SaveLoad/GenericGameStorage.h"
#include "FrontEnd/Menus.h"
#include "Vehicles/Vehicle.h"
#include "Peds/PlayerPed.h"
#include "win/GameState.h"
#include "win/osw.h"
#include "win/win.h"
#include "skeleton/skeleton.h"
#include "skeleton/platform.h"
#include "Core/controllerconfig.h"
#include "Core/Pad.h"
#include "Objects/Object.h"
#include "Objects/CutsceneObject.h"
#include "Core/Main.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/loadingscreen.h"
#include "RwStuff/MemoryMgr.h"
#include "RwStuff/setup.h"
#include "SaveLoad/pcsave.h"
#include "Control/script.h"
#include "Control/phones.h"
#include "FrontEnd/hud.h"
#include "Text/messages.h"
#include "Control/conversations.h"
#include "Text/text.h"
#include "Core/FileMgr.h"
#include "Core/Game.h"
#include "Core/Timer.h"
#include "Control/cheat.h"
#include "Control/replay.h"
#include "Audio/AudioEngine.h"
#include "Renderer/PostEffects.h"
#include "Core/Renderer.h"
#include "Renderer/Streaming.h"
#include "Peds/PedIntelligence.h"
#include "Task/TaskGoTo.h"
#include "Task/TaskBasic.h"
#include "Peds/CivilianPed.h"
#include "Peds/PedType.h"
#include "Peds/population.h"
#include "Core/World.h"

// ---- osw.cpp's globals that other units read (osw.h, win.h) ----

extern "C" {
char **arrayOfVideomode;
D3DGAMMARAMP gammaTable;
D3DGAMMARAMP savedGamma;
}
RwBool dontCreateVideoPlayer;
IUnknown *videoFilter;
IVideoWindow *videoWindow;
IMediaEventEx *mediaEvent;
IMediaControl *mediaControl;
IUnknown *graphBuilder;
bool8 bGammaSaved;
int32 PC_Scratch[4096];
uint32 gGameState;
psGlobalType PsGlobal;
RwUInt32 dwTotalVideoMemory = 256u << 20;  // what GetVideoModeStringArray_ weighs a mode against
RwBool bWindowActive;
RwBool bRWInitialised;
RwBool videoModeNotSelected = TRUE;
RwBool ForegroundApp = TRUE;
static RwBool windowMinimised;
static RwInt32 GcurSelVM = -1;
static RwInt32 nVideoModeListSubSystem = -1;
RwMemoryFunctions memFuncs = {CMemoryMgr::Malloc, CMemoryMgr::Free, CMemoryMgr::Realloc, CMemoryMgr::Calloc};
CGamma gamma;
CJoySticks AllValidWinJoys;
float padY1;
float padX1;
float padY2;
float padX2;

#define PSDINPUT ((LPDIRECTINPUT8A)PSGLOBAL(m_field18))
#define PSMOUSE ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field1c))

CGamma::CGamma() {}
CGamma::~CGamma() {}

// osw.cpp's, on the renderer's D3D9 device (stubs/render_null.cpp): the GL ES 2 renderer's takes a gamma ramp, which
// its swap applies (docs/linux-port.md#gamma); the null renderer has no device, as an adapter with no gamma caps
void CGamma::init()
{
    m_field0 = 1;
    m_field4 = 0.5f;
    m_field8 = -1000.0f;
    m_fieldc = 1000.0f;

    // PC D3D9: GetDeviceCaps' D3DCAPS2_FULLSCREENGAMMA and D3DCAPS2_CANCALIBRATEGAMMA, and RwD3D9GetCaps' DeclTypes
    // without D3DDTCAPS_DEC3N: RWMBR has no packed normals to drop
    int count = RwD3D9GetCurrentD3DDevice() != NULL ? 1 : 0;

    if (!count)
    {
        m_field0 = count;
    }
}

void CGamma::setGamma(float fGamma, bool bApply)
{
    fGamma *= 0.7f;

    if (m_field0)
    {
        m_fieldc = fGamma;

        if (fGamma != m_field8)
        {
            m_field8 = fGamma;
        }
        else if (!bApply)
        {
            return;
        }

        IDirect3DDevice9 *device = (IDirect3DDevice9 *)RwD3D9GetCurrentD3DDevice();

        if (device)
        {
            float exponent = 1.0f - fGamma + 0.2f;

            if (!bGammaSaved)
            {
                bGammaSaved = true;
                ((IDirect3DDevice9 *)RwD3D9GetCurrentD3DDevice())->GetGammaRamp(0, &savedGamma);
            }

            for (int i = 0; i < 256; i++)
            {
                WORD value = (WORD)(pow((i + 1) * (1.0f / 256.0f), exponent) * 65535.0);

                gammaTable.blue[i] = value;
                gammaTable.green[i] = value;
                gammaTable.red[i] = value;
            }

            device->SetGammaRamp(0, D3DSGR_CALIBRATE, &gammaTable);
        }
    }
}

void CJoySticks::ClearJoyInfo(int JoyNumber)
{
    JoyStickNum[JoyNumber].wDeviceID = 0;
    JoyStickNum[JoyNumber].bJoyAttachedToPort = false;
    JoyStickNum[JoyNumber].bZAxisPresent = false;
    JoyStickNum[JoyNumber].bZRotPresent = false;
}

CJoySticks::CJoySticks()
{
    for (int JoyNumber = 0; JoyNumber < 2; JoyNumber++)
        ClearJoyInfo(JoyNumber);
}

// ---- the user's folders: "GTA San Andreas User Files" is the port's user folder (paths.cpp) ----

char *InitUserDirectories()
{
    static char gUserFilesDir[256];
    static char gGalleryDir[256];
    static char gUserTracksDir[256];
    snprintf(gUserFilesDir, sizeof(gUserFilesDir), "%s", PortGameUserDirectory());
    snprintf(gGalleryDir, sizeof(gGalleryDir), "%s/Gallery", gUserFilesDir);
    snprintf(gUserTracksDir, sizeof(gUserTracksDir), "%s/User Tracks", gUserFilesDir);
    mkdir(gGalleryDir, 0755);
    mkdir(gUserTracksDir, 0755);
    return gUserFilesDir;
}

// osw.cpp's registry helpers, on settings.ini's [GTA:San Andreas] (the frame limit's FrameLimit under GTA_FIXES, #4932)
LONG ReadRegistryValue(const char *name, void *data, DWORD *type, DWORD size)
{
    if (!PortSettingsGetString("GTA:San Andreas", name, (char *)data, size))
        return -1;
    if (type)
        *type = 1;  // REG_SZ
    return 0;
}

LONG WriteRegistryString(const char *name, const char *value)
{
    PortSettingsSetString("GTA:San Andreas", name, value);
    return 0;
}

LONG WriteRegistryDword(const char *name, DWORD value)
{
    PortSettingsSetInt("GTA:San Andreas", name, (int)value);
    return 0;
}

// ---- skeleton/platform.h ----

void psWindowSetText(const RwChar *text) { PortWindowSetTitle(text); }
void psErrorMessage(const RwChar *message) { PortWindowMessageBox(true, RsGlobal.appName, message); }
void psWarningMessage(const RwChar *message) { PortWindowMessageBox(false, RsGlobal.appName, message); }

RwBool psCameraBeginUpdate(RwCamera *pCamera)
{
    if (!RwCameraBeginUpdate(Scene.camera)) {
        RsEventHandler(rsACTIVATE, (void *)FALSE);
        return FALSE;
    }
    return TRUE;
}

#if defined(GTA_FIXES)
int32 GetFrameLimit();  // Frontend_PC.cpp's: the menu's frame limit, 0 uncapped (#4932)

// osw.cpp's WaitForFrameLimit (#4932, GTA_FIXES), on CLOCK_MONOTONIC: each frame starts 1000 / limit ms after the one
// before, sleeping to the last millisecond or two and spinning through those; a frame late by more than a frame
// starts the count again; uncapped, no wait; a replay's playback or a beat keeps PC's 30 at most
static void WaitForFrameLimit()
{
    static unsigned long long next;
    int32 limit = GetFrameLimit();

    if ((limit == 0 || limit > RsGlobal.maxFPS) &&
        (CReplay::Mode == REPLAY_MODE_PLAYBACK || AudioEngine.IsBeatInfoPresent()))
        limit = RsGlobal.maxFPS;
    if (limit <= 0) {
        next = 0;
        return;
    }
    unsigned long long period = 1000000000ull / limit;
    unsigned long long now = PortNanoseconds();
    if (next == 0 || (long long)(now - next) > (long long)period)
        next = now;
    for (;;) {
        now = PortNanoseconds();
        long long left = (long long)(next - now);
        if (left <= 0)
            break;
        if (left >= 2000000)
            usleep((useconds_t)((left - 1000000) / 1000));
    }
    next += period;
}
#endif

void psCameraShowRaster(RwCamera *camera)
{
    // the port's: the window system's events read at a frame's present if none were for 100 ms. PC's title fades and
    // loading screens (CLoadingScreen's, GS_START_UP's ten seconds and more at vsync) draw with no message loop, and
    // a Wayland compositor calls a window that doesn't answer its pings for a few seconds not responding (#4742);
    // what was read waits in SDL's queue for MessageLoop, as Windows' messages wait for PeekMessage
    PortWindowKeepAlive("a frame's present");
    PortHangBeat();
#if defined(GTA_FIXES)
    // the limit is kept by WaitForFrameLimit (#4932): vsync only for the loading screens, as with PC's limiter off
    if (CLoadingScreen::IsActive())
#else
    if (FrontEndMenuManager.m_PrefsFrameLimiter || CLoadingScreen::IsActive())
#endif
        RwCameraShowRaster(camera, PSGLOBAL(m_field0), rwRASTERFLIPWAITVSYNC);
    else
        RwCameraShowRaster(camera, PSGLOBAL(m_field0), 0);
}

RwUInt32 psTimer() { return GetTickCount(); }

// PC's (osw.cpp) reads the D3D9 front buffer into a 32-bit image. Here it's the camera raster's, through RenderWare
// (the driver's camera lock reads the back buffer, as D3D9's X8R8G8B8, #4579); the null renderer has none (NULL, as
// before: the gallery's JPegCompressScreen and RwGrabScreen need an image)
RwImage *psGrabScreen(RwCamera *camera)
{
    RwRaster *raster = camera ? RwCameraGetRaster(camera) : NULL;
    RwImage *image;

    if (raster == NULL || RwRasterGetWidth(raster) <= 0 || RwRasterGetHeight(raster) <= 0)
        return NULL;
    image = RwImageCreate(RwRasterGetWidth(raster), RwRasterGetHeight(raster), 32);
    if (image == NULL)
        return NULL;
    RwImageAllocatePixels(image);
    if (!RwImageSetFromRaster(image, raster)) {
        RwImageDestroy(image);
        return NULL;
    }
    return image;
}

void psMouseSetVisibility(RwBool visible) { PortWindowShowCursor(visible != FALSE); }

void psMouseSetPos(RwV2d *pos)
{
    PortWindowWarpMouse((int)pos->x, (int)pos->y);
    PSGLOBAL(lastMousePos).x = (RwReal)(LONG)pos->x;
    PSGLOBAL(lastMousePos).y = (RwReal)(LONG)pos->y;
}

RwChar *psPathnameCreate(const RwChar *srcBuffer)
{
    // the game's paths keep Windows' separator: the file calls resolve it (win32.cpp)
    RwChar *dstBuffer = (RwChar *)CMemoryMgr::Malloc(rwstrlen(srcBuffer) + 1, 0);
    if (dstBuffer) {
        RwChar *charToConvert;
        rwstrcpy(dstBuffer, srcBuffer);
        while ((charToConvert = rwstrchr(dstBuffer, '/')))
            *charToConvert = '\\';
    }
    return dstBuffer;
}

void psPathnameDestroy(RwChar *buffer)
{
    if (buffer)
        RwFree(buffer);
}

RwChar psPathGetSeparator() { return '\\'; }
RwMemoryFunctions *psGetMemoryFunctions() { return &memFuncs; }
RwBool psInstallFileSystem() { return TRUE; }
RwBool psNativeTextureSupport() { return RwD3D9DeviceSupportsDXTTexture(); }
void psTerminate() {}
RwBool psAlwaysOnTop(RwBool) { return TRUE; }

// InitialiseLanguage: the locale's language where Windows' gives the user's and the keyboard layout's
static void InitialiseLanguage()
{
    const char *names[] = {getenv("LC_ALL"), getenv("LC_MESSAGES"), getenv("LANG")};
    const char *locale = "";
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (names[i] && *names[i]) {
            locale = names[i];
            break;
        }
    }
    LANGUAGE keyboard = LANGUAGE_ENGLISH;
    if (!strncmp(locale, "fr", 2))
        keyboard = LANGUAGE_FRENCH;
    else if (!strncmp(locale, "de", 2))
        keyboard = LANGUAGE_GERMAN;
    else if (!strncmp(locale, "it", 2))
        keyboard = LANGUAGE_ITALIAN;
    else if (!strncmp(locale, "es", 2))
        keyboard = LANGUAGE_SPANISH;
    // Windows' LANG_ codes, which the movies' choice reads (LANG_FRENCH 0x0c, LANG_GERMAN 0x07, else LANG_ENGLISH 9)
    FrontEndMenuManager.OS_Language = keyboard == LANGUAGE_FRENCH ? 0x0c : keyboard == LANGUAGE_GERMAN ? 0x07 : 0x09;
    FrontEndMenuManager.m_PrefsKeyboardLanguage = keyboard;
    FrontEndMenuManager.m_PrefsLanguage = keyboard == LANGUAGE_SPANISH ? LANGUAGE_SPANISH : LANGUAGE_ENGLISH;
    TheText.Unload(false);
    TheText.Load(false);
}

RwBool psInitialize()
{
    PsGlobal.lastMousePos.y = 0.0f;
    PsGlobal.lastMousePos.x = 0.0f;
    PsGlobal.fullScreen = FALSE;
    PsGlobal.m_field18 = NULL;
    PsGlobal.m_field1c = NULL;
    PsGlobal.m_field20 = NULL;
    PsGlobal.m_field24 = NULL;
    RsGlobal.ps = &PsGlobal;

    CFileMgr::Initialise();
    C_PcSave::SetSaveDirectory(InitUserDirectories());
    InitialiseLanguage();

    gGameState = GS_START_UP;

    FrontEndMenuManager.LoadSettings();
#ifdef __ANDROID__
    // the launcher's language (0 English, 4 Spanish: the game's own numbering)
    if (const char *lang = getenv("GTASA_PORT_LANG"))
        if (*lang)
            FrontEndMenuManager.m_PrefsLanguage = (int8)atoi(lang);
#endif
    TheText.Unload(false);
    return TRUE;
}

// ---- video modes ----

RwInt32 j__RwEngineGetNumVideoModes() { return RwEngineGetNumVideoModes(); }

static RwBool FreeVideoModeList()
{
    RwInt32 numModes = RwEngineGetNumVideoModes();
    if (arrayOfVideomode) {
        for (RwInt32 i = 0; i < numModes; i++)
            RwFree(arrayOfVideomode[i]);
        RwFree(arrayOfVideomode);
        arrayOfVideomode = NULL;
    }
    return TRUE;
}

extern "C" char **GetVideoModeStringArray_()
{
    RwVideoMode vm;
    if (arrayOfVideomode) {
        if (nVideoModeListSubSystem == RwEngineGetCurrentSubSystem())
            return arrayOfVideomode;
        FreeVideoModeList();
    }
    nVideoModeListSubSystem = RwEngineGetCurrentSubSystem();
    RwInt32 numModes = RwEngineGetNumVideoModes();
    arrayOfVideomode = (char **)CMemoryMgr::Calloc(numModes, sizeof(char *), 0);
    for (RwInt32 i = 0; i < numModes; i++) {
        RwEngineGetVideoModeInfo(&vm, i);
        // PC lists 4:3, 5:4 and 16:10 modes only; the port lists every full-screen mode of 640x480 and up
        if ((vm.flags & rwVIDEOMODEEXCLUSIVE) && vm.width >= 640 && vm.height >= 480) {
            char *text = (char *)CMemoryMgr::Calloc(100, 1, 0);
            arrayOfVideomode[i] = text;
            rwsprintf(text, "%lu X %lu X %lu", (unsigned long)vm.width, (unsigned long)vm.height,
                      (unsigned long)vm.depth);
        } else
            arrayOfVideomode[i] = NULL;
    }
    return arrayOfVideomode;
}

// PC's RwD3D9ChangeVideoMode resizes the window with SetWindowPos, whose WM_SIZE (sent at once) resizes the camera
// (rsCAMERASIZE) to the mode's size before SetupBackBufferVertex sizes the post effects' front buffer from it. SDL's
// resize comes at the next message loop, and never while full screen, so the camera's resize is done here, as the
// WM_SIZE would; a windowed resize event of the same size then changes nothing. Without it the front buffer kept the
// old mode's size under a larger camera (#4637)
extern "C" void CSettings__SetCurrentVideoMode(RwInt32 Mode)
{
    RwD3D9ChangeVideoMode(Mode);
    RwVideoMode vm;
    if (bRWInitialised && RwEngineGetVideoModeInfo(&vm, RwEngineGetCurrentVideoMode())) {
        RwRect rect = {0, 0, vm.width, vm.height};
        RsEventHandler(rsCAMERASIZE, &rect);
    }
#if defined(GTA_FIXES)
    // Fix from SilentPatch (MIT, by Silent): the heat haze is set up again for the new resolution. PC sets up the post
    // effects before the screen's new size is in RsGlobal, and HeatHazeFXInit, which sizes the haze's scan and render
    // squares by the HUD scale, does nothing while the haze's type is the one it last set up, so after a change of
    // resolution the haze kept the old one's sizes. Here the size comes first and the type is forgotten
    RsGlobal.screenWidth = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    RsGlobal.screenHeight = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));
    CPostEffects::m_HeatHazeFXTypeLast = -1;
    CPostEffects::SetupBackBufferVertex();
#else
    CPostEffects::SetupBackBufferVertex();
    RsGlobal.screenWidth = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    RsGlobal.screenHeight = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));
#endif
}

RwUInt8 isCurrentModeFullscreen()
{
    RwVideoMode vm;
    RwEngineGetVideoModeInfo(&vm, GcurSelVM);
    return (vm.flags & rwVIDEOMODEEXCLUSIVE) != 0;
}

// osw.cpp's single-monitor path: the front end's resolution if it's a mode, else the first 800x600x32 one
// ---- the start-up selection window (#4686) ----
//
// PC's psSelectDevice shows its device selection dialog (resource 104) only when there's more than one adapter; the
// non-matching builds show it on every start, with the renderer as a third choice. Here it comes before the game's
// window opens, as the window is made for the renderer (GL or Vulkan): PortSelectDevice, from main. The choices are
// saved where osw.cpp keeps its registry values (settings.ini's [GTA:San Andreas]: Renderer, Display), and the mode
// is the menu's resolution (gta_sa.set's, FrontEndMenuManager.m_PrefsResolution), so the next start offers them again.

// stubs/render_null.cpp: the render queue's backends linked in (rq/RQBackend.h, #4685)
bool PortRenderBackendLinked(const char *name);
bool PortRenderBackendSelect(const char *name);

namespace {

// the renderers the Linux port offers (no D3D9: user, 2026-12-01), by the render queue backend's name
const struct
{
    const char *backend;
    const char *label;
} rendererOptions[] = {
#if defined(__APPLE__)
    // macOS: Metal's (#4680); it has no GL ES, and Vulkan only through MoltenVK
    {"metal", "Metal"},
#else
    {"gles2", "OpenGL"},
    {"vulkan", "Vulkan"},
#endif
};

const char SETTINGS_SECTION[] = "GTA:San Andreas";

// the dialog's mode, or -1 when it didn't run: psSelectDevice takes it
RwInt32 dialogMode = -1;
// psSelectDevice changed the menu's resolution to the dialog's: gta_sa.set is saved once WinMain has read the controls
// back from it, since SaveSettings writes the controls too and before that they're still the defaults
bool dialogModeToSave;

// a display's modes, labelled as Resolutions (osw.cpp) labels PC's, with the menu's resolution selected (else 800x600)
void ListDialogModes(PortSelectionDialog *dialog)
{
    PortVideoMode modes[PortSelectionDialog::MAX_ITEMS];
    dialog->numModes = PortWindowGetVideoModes(modes, PortSelectionDialog::MAX_ITEMS);
    dialog->mode = 0;
    for (int i = 0; i < dialog->numModes; i++) {
        float aspect = (float)modes[i].height / modes[i].width;
        const char *kind = aspect == 0.75f || aspect == 0.8f                                 ? " (FULLSCREEN)"
                           : aspect == 0.6f || aspect == 0.625f || aspect == 0.5625f ? " (WIDESCREEN)"
                                                                                       : "";
        snprintf(dialog->modes[i].label, sizeof(dialog->modes[i].label), "%d x %d x %d%s", modes[i].width,
                 modes[i].height, modes[i].depth, kind);
        dialog->modes[i].enabled = true;
        if (modes[i].width == 800 && modes[i].height == 600 && dialog->mode == 0)
            dialog->mode = i;
    }
    if (FrontEndMenuManager.m_PrefsResolutionDisp > 0 && FrontEndMenuManager.m_PrefsResolutionDisp < dialog->numModes)
        dialog->mode = FrontEndMenuManager.m_PrefsResolutionDisp;
}

}  // namespace

// From main, before the game's window: the display, the mode and the renderer, from the window or (headless, one
// renderer as on macOS, or $GTASA_PORT_SELECT=skip) the saved ones. $GTASA_RENDERER names a renderer to select first
// ("gles2", "vulkan"). False for EXIT
bool PortSelectDevice()
{
    static PortSelectionDialog dialog;
    memset(&dialog, 0, sizeof(dialog));
    dialog.listModes = ListDialogModes;

    int display = 0;
    PortSettingsGetInt(SETTINGS_SECTION, "Display", &display);
    dialog.numDisplays = PortWindowGetNumDisplays();
    if (dialog.numDisplays > PortSelectionDialog::MAX_ITEMS)
        dialog.numDisplays = PortSelectionDialog::MAX_ITEMS;
    for (int i = 0; i < dialog.numDisplays; i++) {
        PortWindowGetDisplayName(i, dialog.displays[i].label, sizeof(dialog.displays[i].label));
        dialog.displays[i].enabled = true;
    }
    dialog.display = display >= 0 && display < dialog.numDisplays ? display : 0;
    PortWindowSetDisplay(dialog.display);
    ListDialogModes(&dialog);

    char saved[32] = "";
    PortSettingsGetString(SETTINGS_SECTION, "Renderer", saved, sizeof(saved));
    if (getenv("GTASA_RENDERER"))
        snprintf(saved, sizeof(saved), "%s", getenv("GTASA_RENDERER"));
    dialog.renderer = -1;
    dialog.numRenderers = sizeof(rendererOptions) / sizeof(rendererOptions[0]);
    for (int i = 0; i < dialog.numRenderers; i++) {
        PortSelectionItem &item = dialog.renderers[i];
        item.enabled = PortRenderBackendLinked(rendererOptions[i].backend);
        snprintf(item.label, sizeof(item.label), "%s%s", rendererOptions[i].label,
                 item.enabled ? "" : " (not in this build)");
        if (item.enabled && (dialog.renderer < 0 || strcmp(saved, rendererOptions[i].backend) == 0))
            dialog.renderer = i;
    }

    // what the last start's renderer said (#4745), or that it never finished starting: RendererStarting still names
    // it, so it stopped the game (a crash in its driver, say)
    PortSettingsGetString(SETTINGS_SECTION, "RendererNote", dialog.note, sizeof(dialog.note));
    char starting[32] = "";
    PortSettingsGetString(SETTINGS_SECTION, "RendererStarting", starting, sizeof(starting));
    for (int i = 0; i < dialog.numRenderers; i++)
        if (strcmp(starting, rendererOptions[i].backend) == 0)
            snprintf(dialog.note, sizeof(dialog.note), "%s stopped the game while starting (a crash in its driver?)",
                     rendererOptions[i].label);

    // a build with one renderer has nothing to choose: macOS, whose only one is Metal, starts directly (user,
    // 2026-12-04, #4682), with the choices the window would have preselected: the saved display, the menu's resolution
    // (gta_sa.set's) else 800x600, full screen on the desktop as every mode is. The menu's Display Setup still changes
    // them. Linux and Windows, with several renderers, keep the window
    const char *select = getenv("GTASA_PORT_SELECT");
    bool skip = (select && strcmp(select, "skip") == 0) || dialog.numRenderers <= 1;
    if (!skip) {
        // the window waits for the user, which the hang watchdog doesn't count
        PortHangWaitForUser(true);
        bool chosen = PortWindowSelectionDialog(&dialog);
        PortHangWaitForUser(false);
        if (!chosen)
            return false;
    } else if (dialog.numRenderers <= 1 && getenv("GTASA_PORT_TRACE")) {
        fprintf(stderr, "selection: one renderer, no window\n");
    }

    PortSettingsSetInt(SETTINGS_SECTION, "Display", dialog.display);
    PortWindowSetDisplay(dialog.display);
    dialogMode = dialog.numModes > 0 ? dialog.mode : -1;
    if (const char *m = getenv("GTASA_PORT_MODE")) // the Android launcher's resolution (an index of the game's list)
        if (*m && dialog.numModes > 0 && atoi(m) >= 0 && atoi(m) < dialog.numModes)
            dialogMode = atoi(m);
    if (dialog.renderer >= 0) {
        PortSettingsSetString(SETTINGS_SECTION, "Renderer", rendererOptions[dialog.renderer].backend);
        PortRenderBackendSelect(rendererOptions[dialog.renderer].backend);
    }
    // until the renderer started or said why not (PortRendererStarted, PortRendererStartFailed)
    PortSettingsSetString(SETTINGS_SECTION, "RendererStarting", PortRenderSelected());
    if (getenv("GTASA_PORT_TRACE"))
        fprintf(stderr, "selection: display %d, mode %d, renderer %s\n", dialog.display, dialogMode,
                dialog.renderer >= 0 ? rendererOptions[dialog.renderer].backend : "none");
    return true;
}

// ---- the renderer's start, said (#4745) ----

// The renderer didn't start: what failed, on stderr and in a message box (no black window), with the diagnostics line;
// the game then ends. No other renderer is taken in its place (user, 2026-12-01): the reason is kept for the next
// start's selection window (settings.ini's RendererNote), where the saved renderer stays chosen and the player picks
static void PortRendererStartFailed(const char *why)
{
    PortDiagnosticsPrintLine();
    const char *renderer = strcmp(PortRenderSelected(), "vulkan") == 0  ? "Vulkan"
                           : strcmp(PortRenderSelected(), "metal") == 0 ? "Metal"
                                                                        : "OpenGL";
    char note[256];
    snprintf(note, sizeof(note), "%s didn't start: %s", renderer, why && *why ? why : "(no reason given)");
    PortSettingsSetString(SETTINGS_SECTION, "RendererNote", note);
    PortSettingsSetString(SETTINGS_SECTION, "RendererStarting", "");
    char text[2048];
    snprintf(text, sizeof(text),
             "The %s renderer could not start.\n\n%s\n\nThe graphics drivers for this %d-bit build may be missing "
             "(docs/linux-port.md, Troubleshooting). `gta_sa --diagnose` prints a full report of the system's OpenGL "
             "and Vulkan.",
             renderer, why && *why ? why : "(no reason given)", (int)sizeof(void *) * 8);
    PortWindowMessageBox(true, "GTA: San Andreas", text);
}

// The renderer started: the diagnostics line, and what the selection window says next time (settings.ini's
// RendererNote): that GL ran in software; nothing once the chosen one runs on a GPU
static void PortRendererStarted()
{
    PortDiagnosticsPrintLine();
    char note[256] = "";
    if (strcmp(PortRenderSelected(), "gles2") == 0 && PortDiagnosticsSoftwareGL())
        snprintf(note, sizeof(note), "OpenGL ran in software (%s): no GPU driver?", PortDiagnosticsSoftwareGL());
    PortSettingsSetString(SETTINGS_SECTION, "RendererNote", note);
    PortSettingsSetString(SETTINGS_SECTION, "RendererStarting", "");
}

// ---- the port's screen options (the Android launcher's "Screen and graphics", as environment) ----
extern "C" {
int gPortAspectFix;      // $GTASA_PORT_ASPECT: the game's aspect ratio is the screen's, the HUD keeps its proportions
int gPortCutsceneFull;   // $GTASA_PORT_CUTSCENE_FULL: no black bars in the engine's cutscenes
// the launcher's live graphics settings (nativeApplyGfx): the frame limit (0 uncapped, -1 the game's own), the swap interval
// (-1 the environment's), the quality (0..3), the draw distance (thousandths of the LOD scale, 0 = by quality), the
// automatic optimisation; gPortGfxVersion counts the changes
volatile int gPortFpsLimit = -1, gPortVsyncOverride = -1, gPortQuality = -1, gPortDrawDist, gPortAutoOpt = -1, gPortGfxVersion;
float PortHudMultX(void)
{
    // in the game the HUD is scaled by the screen's height on both axes (and anchored to its edges); the front end, whose
    // pages fill the whole width, keeps the stretch
    if (gPortAspectFix && !FrontEndMenuManager.m_field5c && gGameState == GS_PLAYING_GAME)
        return (float)RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT;
    return (float)RsGlobal.screenWidth / DEFAULT_HUD_WIDTH;
}
}

RwBool psSelectDevice()
{
    RwVideoMode vm;
    if (const char *e = getenv("GTASA_PORT_ASPECT"))
        gPortAspectFix = atoi(e) != 0;
    if (const char *e = getenv("GTASA_PORT_CUTSCENE_FULL"))
        gPortCutsceneFull = atoi(e) != 0;
    if (!RwEngineGetNumSubSystems() || !RwEngineSetSubSystem(RwEngineGetCurrentSubSystem()))
        return FALSE;

    char **modes = GetVideoModeStringArray_();
    RwInt32 numModes = RwEngineGetNumVideoModes();
    // the launcher's resolution: 720 or 1080 lines, in the screen's own proportions (or 16:9 with bars when it asks for that)
    if (const char *lines = getenv("GTASA_PORT_RES_H")) {
        int want = atoi(lines), nw = 0, nh = 0;
        if (want > 0) {
            PortWindowNativeMode(want, &nw, &nh);
            const char *native = getenv("GTASA_PORT_NATIVE");
            bool useNative = !native || atoi(native) != 0;
            int best = -1;
            for (RwInt32 i = 0; i < numModes; i++) {
                RwEngineGetVideoModeInfo(&vm, i);
                if (!(vm.flags & rwVIDEOMODEEXCLUSIVE))
                    continue;
                if (useNative && nw > 0 && vm.width == nw && vm.height == nh) { best = i; break; }
                if (!useNative && vm.height == want && vm.width == want * 16 / 9) { best = i; break; }
            }
            if (best >= 0)
                dialogMode = best;
            fprintf(stderr, "display: %d lines, %s, mode %d (%dx%d)\n", want, useNative ? "the screen's proportions" : "16:9", best, nw, nh);
        }
    }
    if (dialogMode >= 0 && dialogMode < numModes) {
        // the selection window's (#4686), which the menu's resolution then keeps (gta_sa.set)
        GcurSelVM = dialogMode;
        if (FrontEndMenuManager.m_PrefsResolution != dialogMode || FrontEndMenuManager.m_PrefsResolutionDisp != dialogMode) {
            FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = dialogMode;
            dialogModeToSave = true;
        }
    } else if (FrontEndMenuManager.m_PrefsResolutionDisp > 0 && FrontEndMenuManager.m_PrefsResolutionDisp < numModes &&
        modes[FrontEndMenuManager.m_PrefsResolutionDisp]) {
        FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp;
        GcurSelVM = FrontEndMenuManager.m_PrefsResolutionDisp;
    } else {
        GcurSelVM = -1;
        for (RwInt32 i = 0; i < numModes && GcurSelVM < 0; i++) {
            RwEngineGetVideoModeInfo(&vm, i);
            if (vm.width == 800 && vm.height == 600 && vm.depth == 32 && (vm.flags & rwVIDEOMODEEXCLUSIVE))
                GcurSelVM = i;
        }
        if (GcurSelVM < 0) {
            PortWindowMessageBox(true, "GTA: San Andreas", "Cannot find 800x600x32 video mode");
            return FALSE;
        }
    }
    RwEngineGetVideoModeInfo(&vm, GcurSelVM);
    FrontEndMenuManager.CurrentOption = 0;
    if (!RwEngineSetVideoMode(GcurSelVM))
        return FALSE;
    if (vm.flags & rwVIDEOMODEEXCLUSIVE) {
        RsGlobal.screenWidth = vm.width;
        RsGlobal.screenHeight = vm.height;
        PSGLOBAL(fullScreen) = TRUE;
    }
    RwD3D9EngineSetMultiSamplingLevels(FrontEndMenuManager.m_PrefsAntiAliasing);
    return TRUE;
}

// ---- the movies: osw.cpp's player as it is, on movie/dshow_ffmpeg.cpp's DirectShow ----

RwCamera *PortMainCamera() { return Scene.camera; }

void videoPlayerWaitState(OAFilterState state)
{
    OAFilterState current;

    do
    {
        mediaControl->GetState(10, &current);
    } while (state != current);
}

HRESULT videoPlayerEvent()
{
    long code;
    LONG_PTR param1;
    LONG_PTR param2;
    HRESULT hr = S_OK;

    while (SUCCEEDED(mediaEvent->GetEvent(&code, &param1, &param2, 0)))
    {
        hr = mediaEvent->FreeEventParams(code, param1, param2);

        if (code == EC_COMPLETE)
        {
            switch (gGameState)
            {
            case GS_LOGO_MPEG:
                gGameState = GS_INIT_INTRO_MPEG;
                break;

            case GS_INTRO_MPEG:
                gGameState = GS_INIT_ONCE;
                break;
            }

            mediaEvent->SetNotifyWindow(NULL, 0, 0);
        }
    }

    return hr;
}

HRESULT videoPlayerShow()
{
    RECT rect;
    HRESULT hr;

    GetClientRect((HWND)PSGLOBAL(m_field0), &rect);

    hr = videoWindow->SetWindowPosition(rect.left, rect.top, rect.right, rect.bottom);

    if (SUCCEEDED(hr))
    {
        hr = videoWindow->put_MessageDrain((OAHWND)PSGLOBAL(m_field0));
        SetFocus((HWND)PSGLOBAL(m_field0));
    }

    return hr;
}

void ReleaseVideoPlayer()
{
    if (mediaEvent)
    {
        mediaEvent->Release();
    }

    mediaEvent = NULL;

    if (videoFilter)
    {
        videoFilter->Release();
    }

    videoFilter = NULL;

    if (mediaControl)
    {
        mediaControl->Release();
    }

    mediaControl = NULL;

    if (videoWindow)
    {
        videoWindow->Release();
    }

    videoWindow = NULL;

    if (graphBuilder)
    {
        graphBuilder->Release();
    }

    graphBuilder = NULL;
}

void StopVideoPlayer()
{
    if (mediaControl)
    {
        mediaControl->Stop();
    }

    ReleaseVideoPlayer();
}

void CreateVideoPlayer(int cmdShow, const char *file)
{
    WCHAR wideFile[256];
    HRESULT hr;

    UpdateWindow((HWND)PSGLOBAL(m_field0));

    MultiByteToWideChar(CP_ACP, 0, file, -1, wideFile, 255);

    hr = CoInitialize(NULL);

    if (FAILED(hr))
    {
        return;
    }

    hr = CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC, IID_IGraphBuilder, (void **)&graphBuilder);

    if (FAILED(hr))
    {
        return;
    }

    // osw.cpp calls RenderFile through a slot table of its own (IGraphBuilderSlots), for the original's vtable offset
    hr = ((IGraphBuilder *)graphBuilder)->RenderFile(wideFile, NULL);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IMediaControl, (void **)&mediaControl);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IMediaEventEx, (void **)&mediaEvent);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IMediaSeeking, (void **)&videoFilter);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IVideoWindow, (void **)&videoWindow);

    if (FAILED(hr))
    {
        return;
    }

    hr = videoWindow->put_Owner((OAHWND)PSGLOBAL(m_field0));

    if (FAILED(hr))
    {
        return;
    }

    hr = videoWindow->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);

    if (FAILED(hr))
    {
        return;
    }

    hr = mediaEvent->SetNotifyWindow((OAHWND)PSGLOBAL(m_field0), WM_USER + 13, 0);

    if (FAILED(hr))
    {
        return;
    }

    videoPlayerShow();

    hr = mediaControl->Run();

    if (FAILED(hr))
    {
        return;
    }

    SetFocus((HWND)PSGLOBAL(m_field0));
}

// user32's window calls the player makes: the window layer's window is the screen, and has the focus while it plays
extern "C" BOOL WINAPI UpdateWindow(HWND) { return TRUE; }

extern "C" BOOL WINAPI GetClientRect(HWND, LPRECT rect)
{
    rect->left = 0;
    rect->top = 0;
    PortWindowGetDrawableSize((int *)&rect->right, (int *)&rect->bottom);
    return TRUE;
}

extern "C" HWND WINAPI SetFocus(HWND window) { return window; }

// MainWndProc's WM_ACTIVATEAPP, its movie part: a movie pauses while the window is away and plays on when it's back;
// going away while full screen at start-up means no movies
static void ActivateMovie(bool active)
{
    switch (gGameState)
    {
    case GS_START_UP:
        if (!active && PSGLOBAL(fullScreen))
        {
            dontCreateVideoPlayer = TRUE;
        }

        break;

    case GS_LOGO_MPEG:
    case GS_INTRO_MPEG:
    {
        OAFilterState state;

        // the port's: osw.cpp asks a graph that couldn't be made (mediaControl NULL) too
        if (!mediaControl)
        {
            break;
        }

        mediaControl->GetState(10, &state);

        if (!active)
        {
            if (state == 2 && mediaControl)
            {
                if (mediaControl->Pause())
                {
                    OutputDebugStringA("Failed to pause the MPEG");
                }
                else
                {
                    videoPlayerWaitState(1);
                }
            }
        }
        else
        {
            videoPlayerShow();

            if (state != 2 && mediaControl)
            {
                if (mediaControl->Run())
                {
                    OutputDebugStringA("Failed to run the MPEG");
                }
                else
                {
                    videoPlayerWaitState(2);
                    SetFocus((HWND)PSGLOBAL(m_field0));
                }
            }
        }

        break;
    }
    }
}

// ---- focus, input ----

bool IsForeground() { return ForegroundApp != FALSE; }
bool isForegroundWindow() { return ForegroundApp != FALSE; }

// ---- DirectInput: osw.cpp's, as it is, on platform/dinput_port.cpp ----

HRESULT unused_DiCreate8()
{
    HRESULT hr;

    if (!PSGLOBAL(m_field18))
    {
        hr = DirectInput8Create(NULL, DIRECTINPUT_VERSION, IID_IDirectInput8A, &PSGLOBAL(m_field18), NULL);

        if (FAILED(hr))
        {
            return hr;
        }
    }

    return S_OK;
}

long DInput_InitMouseDevice(bool exclusive)
{
    HRESULT hr;
    DWORD flags;

    if (exclusive)
    {
        flags = DISCL_FOREGROUND | DISCL_EXCLUSIVE;
    }
    else
    {
        flags = DISCL_FOREGROUND | DISCL_NONEXCLUSIVE;
    }

    hr = PSDINPUT->CreateDevice(GUID_SysMouse, (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field1c), NULL);

    if (FAILED(hr))
    {
        return hr;
    }

    hr = PSMOUSE->SetDataFormat(&c_dfDIMouse2);

    if (FAILED(hr))
    {
        return hr;
    }

    hr = PSMOUSE->SetCooperativeLevel((HWND)PSGLOBAL(m_field0), flags);

    if (FAILED(hr))
    {
        return hr;
    }

    PSMOUSE->Acquire();

    return S_OK;
}

int CapturePad(unsigned int padID)
{
    DIJOYSTATE2 state;
    LPDIRECTINPUTDEVICE8A *pad = NULL;
    HRESULT hr;

    if (padID == 0)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20);
    }
    else if (padID == 1)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24);
    }

    if (!*pad)
    {
        return 0;
    }

    hr = (*pad)->Poll();

    if (FAILED(hr))
    {
        hr = (*pad)->Acquire();

        while (hr == DIERR_INPUTLOST)
        {
            hr = (*pad)->Acquire();
        }

        if (FAILED(hr))
        {
            return hr;
        }

        hr = (*pad)->Poll();

        if (FAILED(hr))
        {
            return hr;
        }
    }

    hr = (*pad)->GetDeviceState(sizeof(DIJOYSTATE2), &state);

    if (FAILED(hr))
    {
        return hr;
    }

    if (ControlsManager.m_bJoyJustInitialised == true)
    {
        ControlsManager.m_OldJoyState = state;
        ControlsManager.m_NewJoyState = state;
        ControlsManager.m_bJoyJustInitialised = false;
    }
    else
    {
        ControlsManager.m_OldJoyState = ControlsManager.m_NewJoyState;
        ControlsManager.m_NewJoyState = state;
    }

    RsPadEventHandler(rsPADBUTTONUP, &padID);

    if (*pad)
    {
        padX1 = state.lX * 0.0005f;
        padY1 = state.lY * 0.0005f;

        DWORD pov = state.rgdwPOV[0];

        if (LOWORD(pov) != 0xffff)
        {
            float degrees = pov * 0.01f;
            float angle = degrees * 0.017453292f;

            padX1 = sinf(angle);
            padY1 = cosf(angle) * -1.0f;
        }

        if (AllValidWinJoys.JoyStickNum[padID].bZRotPresent && AllValidWinJoys.JoyStickNum[padID].bZAxisPresent)
        {
            padX2 = state.lZ * 0.0005f;
            padY2 = state.lRz * 0.0005f;
        }
    }

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    RsPadEventHandler(rsPADBUTTONUP, &padID);
    RsPadEventHandler(rsPADBUTTONDOWN, &padID);

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    CPad *pPad = CPad::GetPad(padID);

    if (fabs(padX1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftXInvert)
        {
            padX1 = -padX1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickX = padX1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickY = padX1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftYInvert)
        {
            padY1 = -padY1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickY = padY1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickX = padY1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padX2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightXInvert)
        {
            padX2 = -padX2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickX = padX2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickY = padX2 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightYInvert)
        {
            padY2 = -padY2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickY = padY2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickX = padY2 * PAD_STICK_RANGE;
        }
    }

    return 0;
}

HRESULT diPadSetRanges(LPDIRECTINPUTDEVICE8A pad, DWORD padNum)
{
    DIPROPRANGE range;
    DIDEVICEOBJECTINSTANCEA instance;

    instance.dwSize = sizeof(instance);
    range.diph.dwSize = sizeof(DIPROPRANGE);
    range.diph.dwHeaderSize = sizeof(DIPROPHEADER);
    range.diph.dwHow = DIPH_BYOFFSET;
    range.diph.dwObj = DIJOFS_X;
    range.lMin = -2000;
    range.lMax = 2000;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_X, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }
    }

    range.diph.dwObj = DIJOFS_Y;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_Y, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }
    }

    range.diph.dwObj = DIJOFS_Z;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_Z, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }

        AllValidWinJoys.JoyStickNum[padNum].bZAxisPresent = true;
    }

    range.diph.dwObj = DIJOFS_RZ;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_RZ, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }

        AllValidWinJoys.JoyStickNum[padNum].bZRotPresent = true;
    }

    return 0;
}

long DInput8_GetMouseState(DIMOUSESTATE2 *state)
{
    HRESULT hr;

    if (!PSMOUSE)
    {
        return 1;
    }

    ZeroMemory(state, 20);

    hr = PSMOUSE->GetDeviceState(20, state);

    if (FAILED(hr))
    {
        hr = PSMOUSE->Acquire();

        while (hr == DIERR_INPUTLOST)
        {
            hr = PSMOUSE->Acquire();
        }

        ZeroMemory(state, 20);

        return PSMOUSE->GetDeviceState(20, state);
    }

    return S_OK;
}

void DIReleaseMouse()
{
    if (PSMOUSE)
    {
        PSMOUSE->Unacquire();
        PSMOUSE->Release();
        PSGLOBAL(m_field1c) = NULL;
    }
}

// osw.cpp has it as diPadEnum's static; the port keeps it at file scope so that a hot-plug's enumeration
// (ReenumeratePads) starts again from pad 0
static RwInt32 nPadsEnumerated; // real name unknown: named from its use in diPadEnum (was unk_c92468)

BOOL CALLBACK diPadEnum(LPCDIDEVICEINSTANCEA instance, LPVOID context)
{
    LPDIRECTINPUTDEVICE8A *pad = NULL;

    if (nPadsEnumerated == 0)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20);
    }
    else if (nPadsEnumerated == 1)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24);
    }

    if (!PSDINPUT->CreateDevice(instance->guidInstance, pad, NULL))
    {
        if ((*pad)->SetDataFormat(&c_dfDIJoystick2))
        {
            (*pad)->Release();
            return DIENUM_CONTINUE;
        }

        nPadsEnumerated++;

        if ((*pad)->SetCooperativeLevel((HWND)PSGLOBAL(m_field0), DISCL_FOREGROUND | DISCL_NONEXCLUSIVE))
        {
            (*pad)->Release();
            return DIENUM_CONTINUE;
        }

        return nPadsEnumerated != 2;
    }

    return DIENUM_CONTINUE;
}

HRESULT initPads()
{
    HRESULT hr;

    hr = PSDINPUT->EnumDevices(DI8DEVCLASS_GAMECTRL, diPadEnum, NULL, DIEDFL_ATTACHEDONLY);

    if (hr)
    {
        return hr;
    }

    if (PSGLOBAL(m_field20))
    {
        hr = diPadSetRanges((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20), 0);

        if (PSGLOBAL(m_field24))
        {
            hr = diPadSetRanges((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field24), 1);
        }

        return 0;
    }

    return 1;
}

void diPadInit()
{
    DIPROPDWORD property;
    DIDEVCAPS caps;

    int i = 0;
    while (i < 2)
    {
        AllValidWinJoys.ClearJoyInfo(i);
        i++;
    }

    initPads();

    if (PSGLOBAL(m_field20))
    {
        AllValidWinJoys.JoyStickNum[0].bJoyAttachedToPort = true;

        caps.dwSize = sizeof(caps);
        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20))->GetCapabilities(&caps);

        property.diph.dwSize = sizeof(DIPROPDWORD);
        property.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        property.diph.dwObj = 0;
        property.diph.dwHow = 0;

        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20))->GetProperty(DIPROP_VIDPID, &property.diph);

        AllValidWinJoys.JoyStickNum[0].wVendorID = LOWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[0].wProductID = HIWORD(property.dwData);

        ControlsManager.InitDefaultControlConfigJoyPad(32);
    }

    if (PSGLOBAL(m_field24))
    {
        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field24))->GetProperty(DIPROP_VIDPID, &property.diph);

        AllValidWinJoys.JoyStickNum[1].wVendorID = LOWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[1].wProductID = HIWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[1].bJoyAttachedToPort = true;
    }
}

// ---- hot-plug (#4641; the port's: PC finds its pads once, in WinMain) ----

// What WinMain does after diPadInit, for the joypad's bindings: gta_sa.set's, as ControlsManager.LoadSettings reads
// them. Only the JOY_STICK column is taken from the file (the keys and the mouse stay as they are now); a file with
// no joypad binding at all (saved while no pad was plugged in) leaves InitDefaultControlConfigJoyPad's defaults.
static void ReloadSavedPadBindings()
{
    static CControllerConfig now[NUM_OF_CONTROLLER_ACTIONS][MAX_WAYS_OF_CONTROL];
    memcpy(now, ControlsManager.ConfigurationForAction, sizeof(now));

    bool loaded = false;
    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("gta_sa.set", "rb");
    if (file) {
        loaded = ControlsManager.LoadSettings(file);
        CFileMgr::CloseFile(file);
    }
    CFileMgr::SetDir("");

    int saved = 0;
    for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++) {
        if (ControlsManager.ConfigurationForAction[action][JOY_STICK].m_uiActionInitiator != NO_JOYBUTTONS)
            saved++;
    }
    if (!loaded || !saved) {
        memcpy(ControlsManager.ConfigurationForAction, now, sizeof(now));
    } else {
        for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++) {
            for (int type = KEYBOARD; type < MAX_WAYS_OF_CONTROL; type++) {
                if (type != JOY_STICK)
                    ControlsManager.ConfigurationForAction[action][type] = now[action][type];
            }
        }
    }
    fprintf(stderr, "pads: %s\n",
            saved && loaded ? "the joypad bindings saved in gta_sa.set" : "the default joypad bindings");
}

// SDL saw a pad plugged in or unplugged: PC's pads are found again as WinMain finds them (diPadInit, which gives a
// new pad 0 InitDefaultControlConfigJoyPad's defaults), then the saved bindings are put back over the defaults
static void ReenumeratePads()
{
    if (!PSDINPUT)
        return;
    LPDIRECTINPUTDEVICE8A *slots[] = {(LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20),
                                      (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24)};
    for (int i = 0; i < 2; i++) {
        if (*slots[i]) {
            (*slots[i])->Unacquire();
            (*slots[i])->Release();
            *slots[i] = NULL;
        }
    }
    nPadsEnumerated = 0;
    diPadInit();
    ReloadSavedPadBindings();

    // nothing held over from a pad that's gone: its buttons as released, its POV centred
    memset(&ControlsManager.m_OldJoyState, 0, sizeof(ControlsManager.m_OldJoyState));
    memset(&ControlsManager.m_NewJoyState, 0, sizeof(ControlsManager.m_NewJoyState));
    for (int i = 0; i < 4; i++)
        ControlsManager.m_OldJoyState.rgdwPOV[i] = ControlsManager.m_NewJoyState.rgdwPOV[i] = 0xffffffff;
    CPad::GetPad(0)->Clear(false, true);
    CPad::GetPad(1)->Clear(false, true);
    fprintf(stderr, "pads: %d attached\n", (PSGLOBAL(m_field20) != NULL) + (PSGLOBAL(m_field24) != NULL));
}

char *getDvdGamePath() { return NULL; }

extern "C" void gtaTranslateShiftKey(RsKeyCodes *ck, int down)
{
    (void)down;
    *ck = PortWindowIsShiftDown(false) ? rsLSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    *ck = PortWindowIsShiftDown(true) ? rsRSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    *ck = !PortWindowIsShiftDown(false) ? rsLSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYUP, ck);
    *ck = !PortWindowIsShiftDown(true) ? rsRSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYUP, ck);
}

// MainWndProc's cases, for the window layer's events
static void HandleEvent(const PortEvent &event)
{
    switch (event.type) {
    case PORT_EVENT_QUIT:
        RsGlobal.quit = TRUE;
        break;
    case PORT_EVENT_FOCUS:
        if (getenv("GTASA_PORT_TRACE"))
            fprintf(stderr, "SDL2: focus %s\n", event.down ? "gained" : "lost");  // #4681
        if (!event.down) {
            AudioEngine.PauseAllSounds();
            ForegroundApp = FALSE;
            RsEventHandler(rsACTIVATE, (void *)FALSE);
        } else {
            AudioEngine.ResumeAllSounds();
            PortWindowShowCursor(false);
            RsEventHandler(rsACTIVATE, (void *)TRUE);
            CGame::InitAfterLostFocus();
            ForegroundApp = TRUE;
        }
        CPad::GetPad(0)->Clear(false, true);
        CPad::GetPad(1)->Clear(false, true);
        ActivateMovie(event.down);
        break;
    case PORT_EVENT_MINIMISED:
        windowMinimised = event.down;
        break;
    case PORT_EVENT_RESIZE:
        if (bRWInitialised && event.x > 0 && event.y > 0) {
            RwRect rect = {0, 0, event.x, event.y};
            RsEventHandler(rsCAMERASIZE, &rect);
        }
        break;
    case PORT_EVENT_KEY: {
        RsKeyCodes ck = (RsKeyCodes)event.key;
        if (ck != rsNULL)
            RsKeyboardEventHandler(event.down ? rsKEYDOWN : rsKEYUP, &ck);
        else
            gtaTranslateShiftKey(&ck, event.down);
        break;
    }
    case PORT_EVENT_MOUSE_MOVE:
        FrontEndMenuManager.WinMousePosX = event.x;
        FrontEndMenuManager.WinMousePosY = event.y;
        break;
    case PORT_EVENT_PADS_CHANGED:
        ReenumeratePads();
        break;
    default:
        break;
    }
}

#ifdef __ANDROID__
static void PortAndroidApplyLook();
#endif

void MessageLoop()
{
    PortEvent event;
    PortHangBeat();
#ifdef __ANDROID__
    PortAndroidApplyLook();
#endif
    while (PortWindowPollEvent(&event))
        HandleEvent(event);

    // what DirectShow's threads do while a movie plays, and their message to the notify window: MainWndProc's
    // WM_USER + 13
    if (PortDirectShowPump() == WM_USER + 13)
    {
        if (gGameState == GS_INTRO_MPEG || gGameState == GS_LOGO_MPEG)
        {
            videoPlayerEvent();
        }
    }
}

// user32's cursor calls (windows.h's subset): the window's client area is the screen
extern "C" BOOL WINAPI ClientToScreen(HWND, LPPOINT) { return TRUE; }

extern "C" BOOL WINAPI SetCursorPos(int x, int y)
{
    PortWindowWarpMouse(x, y);
    return TRUE;
}

extern "C" int WINAPI ShowCursor(BOOL show)
{
    PortWindowShowCursor(show != FALSE);
    return show ? 0 : -1;
}

// ---- the entry point: osw.cpp's WinMain ----

// $GTASA_PORT_RATE: once a real second in play, the frames drawn and how far the game's clock went in that second
// (CTimer::m_snTimeInMilliseconds, clipped as the world sees it, and the unclipped one), to tell a low frame rate from
// a clock that runs slow (#4645)
bool portRateTrace;
unsigned long long portRateQueueWait, portRateCdWait, portRateCdBytes;
unsigned portRateQueueFlushes, portRateQueueFinishes, portRateCdReads;

unsigned long long PortNanoseconds()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec * 1000000000ull + now.tv_nsec;
}

// a frame of 100 ms or longer, real time (the time step can't tell: it's 0 in the menu, clipped in play): what the
// main thread waited on in it, the render queue's thread and the CD stream, and how much it read (#4681)
static void TraceLongFrame(bool afterAway)
{
    static unsigned long long frameStart, queueWait, cdWait, cdBytes;
    static unsigned queueFlushes, queueFinishes, cdReads;
    unsigned long long now = PortNanoseconds();
    if (frameStart && !afterAway && now - frameStart >= 100000000ull)
        fprintf(stderr,
                "rate: long frame %.0f ms%s: waited %.0f ms on the render queue (%u flushes, %u finishes), %.0f ms on "
                "the CD stream (%u reads, %.0f KB)\n",
                (now - frameStart) / 1e6, FrontEndMenuManager.m_field5c ? " in the menu" : "",
                (portRateQueueWait - queueWait) / 1e6, portRateQueueFlushes - queueFlushes,
                portRateQueueFinishes - queueFinishes, (portRateCdWait - cdWait) / 1e6, portRateCdReads - cdReads,
                (portRateCdBytes - cdBytes) / 1024.0);
    frameStart = now;
    queueWait = portRateQueueWait;
    queueFlushes = portRateQueueFlushes;
    queueFinishes = portRateQueueFinishes;
    cdWait = portRateCdWait;
    cdReads = portRateCdReads;
    cdBytes = portRateCdBytes;
}

// the rate trace's time with the window away (unfocused): since when (0 while it's there), and how long it was away
// in all since the last rate line
static unsigned long long windowAwaySince, windowAway;

static void TraceGameRate()
{
    static uint64 start;
    static uint32 frames, gameStart, nonClippedStart;
    // while the window is away osw.cpp's loop draws nothing (WinMain sleeps 100 ms a turn), and the game opens its
    // menu when it's back (CGame::InitAfterLostFocus): said as such, and the second it fell in started again, rather
    // than counted as a second of a few frames (the user's single-digit "fps" in the menu, #4681)
    bool afterAway = windowAway != 0;
    if (afterAway) {
        if (start)
            fprintf(stderr, "rate: the window was away %.1f s (no frames drawn while it is, as on PC)\n",
                    windowAway / 1e9);
        windowAway = 0;
        start = 0;
    }
    // each frame's length (its unclipped time step) by Idle's MIN_FRAME_TIME of 14 ms: under 2 ms, 2-14 ms, 14 ms or
    // longer (#4654)
    static uint32 lastFrame, shortFrames, midFrames, longFrames;
    if (CTimer::m_FrameCounter != lastFrame) {
        lastFrame = CTimer::m_FrameCounter;
        TraceLongFrame(afterAway);
        float frameMs = CTimer::ms_fTimeStepNonClipped * 20.0f;
        if (frameMs < 2.0f)
            shortFrames++;
        else if (frameMs < 14.0f)
            midFrames++;
        else
            longFrames++;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!start) {
        start = now.QuadPart;
        gameStart = CTimer::m_snTimeInMilliseconds;
        nonClippedStart = CTimer::m_snTimeInMillisecondsNonClipped;
        frames = CTimer::m_FrameCounter;
        return;
    }
    double real = (now.QuadPart - start) / 1e9;
    if (real < 1.0)
        return;
    fprintf(stderr, "rate: %.1f fps, game clock %.0f ms (unclipped %.0f) a real second, timestep %.3f\n",
            (CTimer::m_FrameCounter - frames) / real, (CTimer::m_snTimeInMilliseconds - gameStart) / real,
            (CTimer::m_snTimeInMillisecondsNonClipped - nonClippedStart) / real, CTimer::ms_fTimeStep);
    fprintf(stderr, "rate: frames under 2 ms %u, 2-14 ms %u, 14 ms or longer %u\n", shortFrames, midFrames,
            longFrames);
    shortFrames = midFrames = longFrames = 0;
    start = now.QuadPart;
    gameStart = CTimer::m_snTimeInMilliseconds;
    nonClippedStart = CTimer::m_snTimeInMillisecondsNonClipped;
    frames = CTimer::m_FrameCounter;
}

// the hang watchdog's line on the game (hang_watchdog.cpp, #4843)
static void DescribeGameForHang(char *text, unsigned size)
{
    snprintf(text, size, "game state %u, frame %u, game time %u ms%s%s", (unsigned)gGameState,
             (unsigned)CTimer::m_FrameCounter, (unsigned)CTimer::m_snTimeInMilliseconds,
             FrontEndMenuManager.m_field5c ? ", in the menu" : "", CLoadingScreen::IsActive() ? ", loading" : "");
}

// A crash prints the game state and a backtrace to stderr (no Windows crash dialog to fall back on)
static void CrashHandler(int signal)
{
    void *frames[64];
    char text[64];
    int length = snprintf(text, sizeof(text), "signal %d in game state %u\n", signal, (unsigned)gGameState);
    if (write(2, text, length) < 0) {
    }
    backtrace_symbols_fd(frames, backtrace(frames, 64), 2);
    _exit(128 + signal);
}

#if !defined(__APPLE__)  // Mach-O has no __executable_start: macOS keeps libSystem's handler
// a hardened toolchain's stack protector names the function whose frame was overrun, which glibc's doesn't
extern "C" char __executable_start;
#ifdef __ANDROID__
#include <unwind.h>
struct PortUnwind { int n; };
static _Unwind_Reason_Code PortUnwindStep(struct _Unwind_Context *ctx, void *arg)
{
    PortUnwind *u = (PortUnwind *)arg;
    uintptr_t pc = _Unwind_GetIP(ctx);
    char text[96];
    int length = snprintf(text, sizeof(text), "  frame %d: offset 0x%lx\n", u->n, (unsigned long)(pc - (uintptr_t)&__executable_start));
    if (write(2, text, length) < 0) {
    }
    return ++u->n >= 24 ? _URC_END_OF_STACK : _URC_NO_REASON;
}
#endif
extern "C" void __stack_chk_fail(void)
{
#ifdef __ANDROID__
    PortUnwind u = {0};
    _Unwind_Backtrace(PortUnwindStep, &u);
#endif
    char text[128];
    int length = snprintf(text, sizeof(text), "stack overrun in the function at %p (base %p, game state %u)\n",
                          __builtin_return_address(0), (void *)&__executable_start, (unsigned)gGameState);
    if (write(2, text, length) < 0) {
    }
    _exit(134);
}
#endif

#ifdef __ANDROID__
// SDL's Android entry point: SDLActivity's thread loads libmain.so and calls SDL_main (SDL_main.h's own rename, with
// no SDL.h pulled into this file)
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char **argv);
#define main SDL_main
#endif
int main(int argc, char **argv)
{
#ifdef __ANDROID__
    // gta-sa-recomp: the launcher names a log file ($GTASA_LOG); the engine's messages (stderr, stdout) go to it
    if (const char *log = getenv("GTASA_LOG")) {
        if (freopen(log, "w", stderr)) {
            setvbuf(stderr, NULL, _IONBF, 0);
            dup2(fileno(stderr), fileno(stdout));
        }
    }
#endif
    bool8 firstRun = true;
    RwV2d pos;
    uint32 lastState = ~0u;
    bool trace = getenv("GTASA_PORT_TRACE") != NULL;
    bool rateTrace = portRateTrace = getenv("GTASA_PORT_RATE") != NULL;
    int cmdShow = 1;  // WinMain's (SW_SHOWNORMAL): CreateVideoPlayer takes it and doesn't use it

    // the window and GL context only, then out (CI's check of the renderer's start with no game files)
    if (getenv("GTASA_PORT_RENDER_CHECK"))
        return PortWindowRenderCheck();
    // the system's GL, EGL and Vulkan, reported and out (#4745): no game files needed
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "--diagnose") == 0)
            return PortDiagnose();

    // the game's folder, before anything reads it (CFileMgr::Initialise takes the working directory)
    if (!PortSelectDataDirectory(&argc, argv))
        return 1;

    {
        // on a stack of its own, as a crash may be the stack's
        static char crashStack[65536];
        stack_t alternate;
        alternate.ss_sp = crashStack;
        alternate.ss_size = sizeof(crashStack);
        alternate.ss_flags = 0;
        sigaltstack(&alternate, NULL);
        struct sigaction action;
        memset(&action, 0, sizeof(action));
        action.sa_handler = CrashHandler;
        action.sa_flags = SA_ONSTACK | SA_RESETHAND;
        sigaction(SIGSEGV, &action, NULL);
        sigaction(SIGBUS, &action, NULL);
        sigaction(SIGFPE, &action, NULL);
        sigaction(SIGABRT, &action, NULL);
    }
    PortHangWatchdogStart(DescribeGameForHang);

    if (!PortWindowInitialise())
        return 1;

    if (RsEventHandler(rsINITIALIZE, NULL) == rsEVENTERROR)
        return 1;

    for (int i = 1; i < argc; i++)
        RsEventHandler(rsPREINITCOMMANDLINE, argv[i]);

    // the non-matching builds' selection window, on every start (#4686; none on macOS, which has one renderer):
    // EXIT ends the game here, as PC's dialog's does in psSelectDevice
    if (!PortSelectDevice()) {
        RsEventHandler(rsTERMINATE, NULL);
        return 0;
    }

    PSGLOBAL(m_field0) = PortWindowCreate(RsGlobal.appName, RsGlobal.screenWidth, RsGlobal.screenHeight, false);
    // no window for the renderer (no GL path worked, or SDL can't make a Vulkan window): said, and out (#4745)
    if (!PSGLOBAL(m_field0)) {
        PortRendererStartFailed(PortWindowLastError());
        RsEventHandler(rsTERMINATE, NULL);
        return 1;
    }
    // the window class's WM_SETCURSOR: no system cursor over the window (the menus draw their own)
    PortWindowShowCursor(false);

    ControlsManager.MakeControllerActionsBlank();
    ControlsManager.InitDefaultControlConfiguration();
    if (SUCCEEDED(unused_DiCreate8())) {
        DInput_InitMouseDevice(false);
        diPadInit();
    }
    ControlsManager.InitDefaultControlConfigMouse(MousePointerStateHelper.GetMouseSetUp(),
                                                  FrontEndMenuManager.m_ControlMethod == 0);

    if (!RsEventHandler(rsRWINITIALIZE, PSGLOBAL(m_field0))) {
        PortWindowDestroy();
        PortRendererStartFailed(PortRenderFailure());
        RsEventHandler(rsTERMINATE, NULL);
        return 1;
    }
    PortRendererStarted();

    for (int i = 1; i < argc; i++)
        RsEventHandler(rsCOMMANDLINE, argv[i]);

    {
        RwRect rect = {0, 0, RsGlobal.screenWidth, RsGlobal.screenHeight};
        RsEventHandler(rsCAMERASIZE, &rect);
    }

    PortWindowShow();

    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("gta_sa.set", "rb");
    if (file) {
        if (!ControlsManager.LoadSettings(file))
            ControlsManager.ReinitControls();
        CFileMgr::CloseFile(file);
    }
    CFileMgr::SetDir("");
    // the selection window's resolution, now that the controls in memory are the file's (see dialogModeToSave)
    if (dialogModeToSave) {
        dialogModeToSave = false;
        FrontEndMenuManager.SaveSettings();
    }

    while (true) {
        pos.x = RsGlobal.screenWidth * 0.5f;
        pos.y = RsGlobal.screenHeight * 0.5f;
        bRWInitialised = TRUE;
        RsMouseSetPos(&pos);
        gamma.init();

        while (!RsGlobal.quit && !FrontEndMenuManager.m_WantsToRestartGame) {
            MessageLoop();
            if (RsGlobal.quit)
                break;
            if (!ForegroundApp) {
                if (rateTrace && !windowAwaySince)
                    windowAwaySince = PortNanoseconds();
                bWindowActive = FALSE;
                Sleep(100);
                continue;
            }
            if (windowAwaySince) {
                windowAway += PortNanoseconds() - windowAwaySince;
                windowAwaySince = 0;
            }

            if (trace && gGameState != lastState)
                fprintf(stderr, "game state %u\n", (unsigned)(lastState = gGameState));
            switch (gGameState) {
            case GS_START_UP:
                CLoadingScreen::LoadSplashes(true, false);
                CLoadingScreen::Init(true, true);
                CLoadingScreen::DoPCTitleFadeIn();
                CLoadingScreen::DoPCTitleFadeOut();
                CLoadingScreen::Shutdown(false);
                CLoadingScreen::LoadSplashes(true, true);
                CLoadingScreen::Init(true, true);
                CLoadingScreen::DoPCTitleFadeIn();
                CLoadingScreen::DoPCTitleFadeOut();
                CLoadingScreen::Shutdown(false);
                gGameState = GS_INIT_LOGO_MPEG;
                break;
            case GS_INIT_LOGO_MPEG:
                if (!dontCreateVideoPlayer)
                {
                    CreateVideoPlayer(cmdShow, "movies\\Logo.mpg");
                }

                gGameState = GS_LOGO_MPEG;
                break;

            // osw.cpp's skip test, one copy per state as there. The port's addition: a movie whose graph couldn't
            // be made (no file, no decoder, the null build's DirectShow) is skipped; osw.cpp waits for a key there
            case GS_LOGO_MPEG:
                CPad::UpdatePads();

                if (dontCreateVideoPlayer || !mediaControl || ControlsManager.GetJoyButtonJustDown() ||
                    CPad::GetPad(0)->NewState.CheckForInput() || CPad::GetPad(0)->GetLeftMouseButtonJustDown() ||
                    CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->GetKeyJustDown(' ') ||
                    CPad::GetPad(0)->GetAltJustDown() || CPad::GetPad(0)->GetTabJustDown())
                {
                    gGameState++;
                }

                break;

            case GS_INTRO_MPEG:
                CPad::UpdatePads();

                if (dontCreateVideoPlayer || !mediaControl || ControlsManager.GetJoyButtonJustDown() ||
                    CPad::GetPad(0)->NewState.CheckForInput() || CPad::GetPad(0)->GetLeftMouseButtonJustDown() ||
                    CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->GetKeyJustDown(' ') ||
                    CPad::GetPad(0)->GetAltJustDown() || CPad::GetPad(0)->GetTabJustDown())
                {
                    gGameState++;
                }

                break;

            case GS_INIT_INTRO_MPEG:
                if (mediaControl)
                {
                    mediaControl->Stop();
                }

                ReleaseVideoPlayer();

                if (FrontEndMenuManager.OS_Language == 0x0c || FrontEndMenuManager.OS_Language == 0x07)
                {
                    CreateVideoPlayer(cmdShow, "movies\\GTAtitlesGER.mpg");
                }
                else
                {
                    CreateVideoPlayer(cmdShow, "movies\\GTAtitles.mpg");
                }

                gGameState = GS_INTRO_MPEG;
                break;

            case GS_INIT_ONCE:
                if (mediaControl)
                {
                    mediaControl->Stop();
                }

                ReleaseVideoPlayer();

                CLoadingScreen::Init(true, false);
                CLoadingScreen::DoPCTitleFadeIn();
                if (!CGame::InitialiseEssentialsAfterRW())
                    RsGlobal.quit = TRUE;
                CGame::InitialiseCoreDataAfterRW();
                gGameState = GS_INIT_FRONTEND;
                break;
            case GS_INIT_FRONTEND:
                FrontEndMenuManager.m_field33 = true;
                FrontEndMenuManager.m_MainMenu = true;
                if (videoModeNotSelected) {
                    FrontEndMenuManager.m_PrefsResolution = GcurSelVM;
                    FrontEndMenuManager.m_PrefsResolutionDisp = GcurSelVM;
                    videoModeNotSelected = FALSE;
                }
                gGameState = GS_FRONTEND;
                CLoadingScreen::DoPCTitleFadeOut();
                break;
            case GS_FRONTEND:
                if (!windowMinimised)
                    RsEventHandler(rsFRONTENDIDLE, NULL);
                // a test run (no input): $GTASA_PORT_PLAY leaves the menu at once, as "start game" does. The menu
                // also ends the user pause its opening started (CMenuManager's exit, Frontend.cpp), or the game's
                // timer stays paused: no fade in (DoFade returns), and a dark screen over the last loading screen.
                // The exit also sets the brightness's gamma ramp
                if (getenv("GTASA_PORT_PLAY") && FrontEndMenuManager.m_field5c) {
                    FrontEndMenuManager.m_field5c = false;
                    CTimer::EndUserPause();
                    gamma.setGamma(FrontEndMenuManager.m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
                }
#ifdef __ANDROID__
                // the launcher's Continue: the newest save (GTASA_PORT_LOAD_SLOT is its file's number, GTASAsf<n>.b), loaded
                // as the menu's Load Game does (Frontend.cpp's SCR_LOAD_WARNING)
                {
                    static bool loadTried;
                    const char *slotEnv = getenv("GTASA_PORT_LOAD_SLOT");
                    if (slotEnv && atoi(slotEnv) > 0 && !loadTried && FrontEndMenuManager.m_field5c) {
                        loadTried = true;
                        int slot = atoi(slotEnv) - 1;
                        PcSaveHelper.PopulateSlotInfo();
                        if (CGenericGameStorage::CheckSlotDataValid(slot)) {
                            fprintf(stderr, "launcher: loading save slot %d\n", slot + 1);
                            FrontEndMenuManager.m_field15f = (int8)slot;
                            FrontEndMenuManager.m_field32 = true;
                            CGame::bMissionPackGame = 0;
                            FrontEndMenuManager.WantsToLoad = true;
                        } else
                            fprintf(stderr, "launcher: save slot %d is not valid, the menu stays\n", slot + 1);
                    }
                }
#endif
                if (FrontEndMenuManager.m_field5c && !FrontEndMenuManager.WantsToLoad)
                    break;
                gGameState = GS_INIT_PLAYING_GAME;
                if (!FrontEndMenuManager.WantsToLoad)
                    break;
                // fall through, as osw.cpp's does
            case GS_INIT_PLAYING_GAME:
                AudioEngine.StartLoadingTune();
                InitialiseGame();
                gGameState = GS_PLAYING_GAME;
                FrontEndMenuManager.m_MainMenu = false;
                AudioEngine.InitialisePostLoading();
                // a test run's: $GTASA_PORT_FRAMELIMITER=0 or 1 sets the menu's frame limiter whatever the settings
                // say, to measure with it off (#4654)
                if (const char *limiter = getenv("GTASA_PORT_FRAMELIMITER"))
                    FrontEndMenuManager.m_PrefsFrameLimiter = atoi(limiter) != 0;
                // the Android launcher's FPS limit: 30, 45 or 60, or 0 for no limit
                if (const char *cap = getenv("GTASA_PORT_MAXFPS")) {
                    int fps = atoi(cap);
                    if (fps > 0) {
                        RsGlobal.maxFPS = fps;
                        gPortFpsLimit = fps;
                        FrontEndMenuManager.m_PrefsFrameLimiter = true;
                    } else
                        FrontEndMenuManager.m_PrefsFrameLimiter = false;
                }
                break;
            case GS_PLAYING_GAME: {
#if defined(GTA_FIXES)
                if (bRWInitialised) {  // the frame limit (#4932)
                    WaitForFrameLimit();
                    RsEventHandler(rsIDLE, (void *)TRUE);
                }
#else
                float cycles = (float)CTimer::GetCurrentTimeInCycles();
                float ms = cycles / (float)CTimer::GetCyclesPerMillisecond();
                if (bRWInitialised &&
                    ((!FrontEndMenuManager.m_PrefsFrameLimiter && CReplay::Mode != REPLAY_MODE_PLAYBACK &&
                      !AudioEngine.IsBeatInfoPresent()) ||
                     1000.0f / RsGlobal.maxFPS < ms))
                    RsEventHandler(rsIDLE, (void *)TRUE);
                // the port's: osw.cpp spins through the frame limiter's wait (a core at 100% for the 25 fps of
                // RsGlobal.maxFPS); this sleeps through it but its last millisecond, so the frame starts when it
                // did (#4654)
                else if (bRWInitialised && 1000.0f / RsGlobal.maxFPS - ms > 2.0f)
                    usleep((useconds_t)((1000.0f / RsGlobal.maxFPS - ms - 1.0f) * 1000.0f));
#endif
                if (rateTrace)
                    TraceGameRate();
                // a test pad file's "mode <n>": the menu's resolution change (Frontend_PC.cpp's), for tests of the
                // renderers' mode changes in play (#4719)
                int testMode = PortTakeTestModeRequest();
                if (testMode >= 0 && testMode < RwEngineGetNumVideoModes()) {
                    FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = testMode;
                    CSettings__SetCurrentVideoMode(testMode);
                    CPostEffects::DoScreenModeDependentInitializations();
                }
                break;
            }
            }
            bWindowActive = TRUE;
        }

        bRWInitialised = FALSE;
        FrontEndMenuManager.UnloadTextures();
        if (!FrontEndMenuManager.m_WantsToRestartGame)
            break;

        CCheat::ResetCheats();
        CPad::StopPadsShaking();
        CTimer::Stop();
        if (FrontEndMenuManager.WantsToLoad) {
            CGame::ShutDownForRestart();
            CGame::InitialiseWhenRestarting();
            FrontEndMenuManager.WantsToLoad = false;
        } else if (firstRun) {
            CTimer::Stop();
            gGameState = FrontEndMenuManager.m_field5e == 1 ? GS_INIT_FRONTEND : GS_INIT_PLAYING_GAME;
        } else {
            CCheat::ResetCheats();
            CGame::ShutDownForRestart();
            CTimer::Stop();
            CGame::InitialiseWhenRestarting();
        }
        firstRun = false;
        FrontEndMenuManager.m_field5e = false;
        FrontEndMenuManager.m_WantsToRestartGame = false;
    }

    if (gGameState == GS_PLAYING_GAME)
        CGame::Shutdown();
    // osw.cpp shuts the audio engine down whatever the state, but it is only initialised in GS_INIT_ONCE
    // (CGame::InitialiseCoreDataAfterRW). Quitting during the start-up movies would reach Shutdown's
    // ReportFrontendAudioEvent, which reads CAEAudioEntity::m_pAudioEventVolumes while it is still NULL: a crash
    // in the original too (AddAudioEvent at 0x4dd5a3). The port skips it until the engine has been set up (#4563).
    if (gGameState > GS_INIT_ONCE)
        AudioEngine.Shutdown();
    FreeVideoModeList();
    RsEventHandler(rsRWTERMINATE, NULL);
    PortWindowDestroy();
    RsEventHandler(rsTERMINATE, NULL);
    PortWindowShutdown();
    CMemoryMgr::Shutdown();
    return 0;
}


// ---- the launcher's mini CLEO: loads <game>/cleo/*.cs as extra script threads and answers the few CLEO commands the
// popular scripts use. The PC exe's memory is not here, so 0A8C / 0A8D on the cheat flags (0x969130 + id) are mapped to
// the engine's flags; any other address reads 0 and ignores writes. Texts come from cleo/cleo_text/*.fxt.
static std::vector<UInt8 *> cleoBufs;
static std::map<std::string, std::string> cleoTexts;
static std::map<int, int> cleoShared;
static unsigned char cleoKeys[256];
static bool cleoLoadedOnce;

bool PortCleoOwnsScript(const CRunningScript *s)
{
    for (size_t i = 0; i < cleoBufs.size(); i++)
        if (s->BaseAddressOfThisScript == cleoBufs[i])
            return true;
    return false;
}

const char *PortCleoText(const char *id)
{
    if (cleoTexts.empty())
        return NULL;
    std::map<std::string, std::string>::iterator it = cleoTexts.find(id);
    return it == cleoTexts.end() ? NULL : it->second.c_str();
}

extern "C" void PortCleoKey(int vk, int down)
{
    if (vk >= 0 && vk < 256)
        cleoKeys[vk] = down ? 1 : 0;
}

static void CleoLog(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[cleo] ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}

static bool CleoHasExt(const std::string &n, const char *ext)
{
    size_t l = strlen(ext);
    if (n.size() < l)
        return false;
    for (size_t i = 0; i < l; i++)
        if (tolower((unsigned char)n[n.size() - l + i]) != ext[i])
            return false;
    return true;
}

static std::string CleoFindDir(const std::string &parent, const char *name)
{
    DIR *d = opendir(parent.c_str());
    if (!d)
        return "";
    std::string found;
    while (struct dirent *e = readdir(d))
        if (strcasecmp(e->d_name, name) == 0)
            found = parent + "/" + e->d_name;
    closedir(d);
    return found;
}

static void CleoLoadTexts(const std::string &dir)
{
    DIR *d = opendir(dir.c_str());
    if (!d)
        return;
    while (struct dirent *e = readdir(d)) {
        if (!CleoHasExt(e->d_name, ".fxt"))
            continue;
        FILE *f = fopen((dir + "/" + e->d_name).c_str(), "r");
        if (!f)
            continue;
        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            size_t n = strlen(line);
            while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
                line[--n] = 0;
            char *sp = strchr(line, ' ');
            if (line[0] == '#' || line[0] == ';' || !sp)
                continue;
            *sp = 0;
            cleoTexts[line] = sp + 1;
        }
        fclose(f);
    }
    closedir(d);
}

// starts every script of cleo/ (those already running are left alone)
static void CleoStart()
{
    const char *data = getenv("GTASA_DATA");
    if (!data)
        return;
    std::string dir = CleoFindDir(data, "cleo");
    if (dir.empty())
        return;
    if (!cleoLoadedOnce) {
        std::string t = CleoFindDir(dir, "cleo_text");
        if (!t.empty())
            CleoLoadTexts(t);
    }
    DIR *d = opendir(dir.c_str());
    if (!d)
        return;
    while (struct dirent *e = readdir(d)) {
        std::string n = e->d_name;
        if (!CleoHasExt(n, ".cs") && !CleoHasExt(n, ".cs3") && !CleoHasExt(n, ".cs4"))
            continue;
        FILE *f = fopen((dir + "/" + n).c_str(), "rb");
        if (!f)
            continue;
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        UInt8 *buf = (UInt8 *)calloc(size + 64, 1);
        fread(buf, 1, size, f);
        fclose(f);
        cleoBufs.push_back(buf);
        CRunningScript *sc = CTheScripts::StartNewScript(buf);
        if (sc) {
            sc->BaseAddressOfThisScript = buf;
            strcpy(sc->ScriptName, "cleo");
            CleoLog("started %s (%ld bytes)", n.c_str(), size);
        } else
            CleoLog("no free script slot for %s", n.c_str());
    }
    closedir(d);
    cleoLoadedOnce = true;
}

// once a frame: starts the scripts when the game is running and again after a load wiped them
static void CleoTick()
{
    static int frame;
    static bool enabled = getenv("GTASA_PORT_CLEO") != NULL;
    if (!enabled || (++frame % 90) != 0)
        return;
    if (gGameState != GS_PLAYING_GAME || !FindPlayerPed(-1))
        return;
    bool alive = false;
    for (CRunningScript *s = CTheScripts::pActiveScripts; s && !alive; s = s->pNext)
        if (PortCleoOwnsScript(s))
            alive = true;
    if (alive)
        return;
    for (size_t i = 0; i < cleoBufs.size(); i++)
        free(cleoBufs[i]);
    cleoBufs.clear();
    cleoShared.clear();
    CleoStart();
}

int PortCleoCommand(CRunningScript *sc, int cmd)
{
    switch (cmd) {
    case 0x0A8C: {  // write_memory address size value virtual_protect
        sc->CollectParameters(4);
        unsigned addr = (unsigned)ScriptParams[0];
        int size = ScriptParams[1];
        int value = ScriptParams[2];
        if (addr >= 0x969130 && addr < 0x969130 + 92) {
            bool8 *flags = CCheat::PortFlagsForCleo();
            for (int i = 0; i < size && addr - 0x969130 + i < 92; i++)
                flags[addr - 0x969130 + i] = (value >> (8 * i)) & 0xff;
        }
        return 0;
    }
    case 0x0A8D: {  // read_memory address size virtual_protect -> var
        sc->CollectParameters(3);
        unsigned addr = (unsigned)ScriptParams[0];
        int size = ScriptParams[1], v = 0;
        if (addr >= 0x969130 && addr < 0x969130 + 92) {
            bool8 *flags = CCheat::PortFlagsForCleo();
            for (int i = 0; i < size && i < 4 && addr - 0x969130 + i < 92; i++)
                v |= (int)flags[addr - 0x969130 + i] << (8 * i);
        }
        ScriptParams[0] = v;
        sc->StoreParameters(1);
        return 0;
    }
    case 0x0A95:  // enable_thread_saving: the scripts are never saved
        return 0;
    case 0x0AB0:  // key_pressed
        sc->CollectParameters(1);
        sc->UpdateCompareFlag(ScriptParams[0] >= 0 && ScriptParams[0] < 256 && cleoKeys[ScriptParams[0]]);
        return 0;
    case 0x0AB3:  // set_cleo_shared_var
        sc->CollectParameters(2);
        cleoShared[ScriptParams[0]] = ScriptParams[1];
        return 0;
    case 0x0AB4: {  // get_cleo_shared_var
        sc->CollectParameters(1);
        ScriptParams[0] = cleoShared[ScriptParams[0]];
        sc->StoreParameters(1);
        return 0;
    }
    default:
        CleoLog("command %04X is not supported: the script is stopped", cmd);
        sc->RemoveScriptFromList(&CTheScripts::pActiveScripts);
        sc->AddScriptToList(&CTheScripts::pIdleScripts);
        sc->ShutdownThisScript();
        return 1;
    }
}

#ifdef __ANDROID__
// For the touch overlay (android_pad.cpp): the game's menu is up, so the touch goes to the menu (SDL's mouse) and not to the pad
extern "C" int PortAndroidMenuActive()
{
    return FrontEndMenuManager.m_field5c ? 1 : 0;
}

// 0 playing, 1 the menu, 2 a cutscene (only the skip button then), 3 loading (nothing)
static int portNearModel, portNearType;   // the nearest vehicle within 4 m: its model and type (the enter button's icon)

extern int PortPhoneInfo();
extern int PortPickupNear();
extern void PortPickupSwap();
static int pickupSwapRequest;
extern "C" void PortAndroidPickupSwap() { pickupSwapRequest = 1; }
extern "C" { volatile int gPortUiShiftOn = 0; volatile int gPortUiOffsetX = 0; volatile int gPortUiOffsetY = 0; }

extern "C" int PortAndroidUiMode()
{
    if (FrontEndMenuManager.m_field5c)
        return 1;
    if (CLoadingScreen::IsActive() || (gGameState != GS_PLAYING_GAME && gGameState != GS_FRONTEND))
        return 3;  // loading: no controls
    if (CCutsceneMgr::IsCutsceneRunning())
        return 2;
    // a script has taken the controls away (a conversation sitting in a car...): 6, no control buttons
    if (CPad::GetPad(0)->DisablePlayerControls & (0x1 | 0x20 | 0x80 | 0x100)) {
        // 6: a scene (only the phone's buttons); 7: a menu inside a building (check and X); 8: a street stall (check only)
        if (TheCamera.m_WideScreenOn || CPedToPlayerConversations::m_State != CPedToPlayerConversations::P2PSTATE_INACTIVE || (PortPhoneInfo() & 3))
            return 6;
        return 7;
    }
    if (FindPlayerVehicle(-1, false))
        return 4;  // playing in a vehicle
    // on foot: 5 with a vehicle within 4 metres (the enter button then shows)
    CPlayerPed *player = FindPlayerPed(-1);
    if (player) {
        CVector at = player->GetPosition();
        CVehiclePool &pool = CPools::GetVehiclePool();
        float best = 16.0f;
        portNearModel = 0;
        for (int i = pool.GetSize() - 1; i >= 0; i--) {
            CVehicle *v = pool.GetSlot(i);
            if (!v || v->GetStatus() == STATUS_WRECKED || v->m_nHealth <= 0.0f)
                continue;
            CVector d = v->GetPosition() - at;
            float dist = d.x * d.x + d.y * d.y + d.z * d.z;
            if (dist < best) {
                best = dist;
                portNearModel = (int)v->GetModelIndex();
                portNearType = (int)v->GetVehicleType();
            }
        }
        if (portNearModel)
            return 5;
    }
    return 0;
}
#endif

#ifdef __ANDROID__
extern int androidLookDx, androidLookDy;

// Once a frame (MessageLoop): the touch camera drag turns the on-foot camera, as the mouse does on PC (Beta and Alpha
// of the active camera) but whatever the control method is. In a vehicle, aiming or a cutscene the drag is dropped
static int androidFrames;
extern "C" int PortAndroidFrames() { return androidFrames; }

static int statsPending;  // frames left to switch the pause menu to the stats page (the launcher's CJ button)
extern "C" void PortAndroidOpenStats() { statsPending = 600; }

// Phone / conversation state for the tick and the cross: 1 a phone rings close by, 2 the player is in a call, 4 a conversation is open
extern int PortPhoneInfo();
extern void PortPhoneAction(int what);
static int phoneRequest;
extern "C" void PortAndroidPhoneAction(int what) { phoneRequest = what; }

extern "C" int PortAndroidPhone()
{
    int mask = PortPhoneInfo();
    if (CPedToPlayerConversations::m_State != CPedToPlayerConversations::P2PSTATE_INACTIVE)
        mask |= 4;
    // the mobile phone rings: the help text asks for the "answer phone" key (shown as TAB / the pad's button)
    if (CHud::HelpMessageShown()) {
        char key[1024], tmp[1024];  // the key expansion can run past 400 characters
        memset(key, 0, sizeof(key));
        memset(tmp, 0, sizeof(tmp));
        CMessages::GxtStringCopy(key, (char *)"~k~~PED_ANSWER_PHONE~", 64);
        CMessages::InsertPlayerControlKeysInString(key);
        CMessages::GxtStringCopy(tmp, CHud::m_HelpMessageToPrint, 400);
        if (key[0] && strstr(tmp, key))
            mask |= 8;
    }
    return mask;
}

// the CLEO menu's "press 1-6" prompt is on screen (its help text CHT26)
extern "C" int PortAndroidCleoDigits()
{
    const char *t = PortCleoText("CHT26");
    if (!t || !CHud::HelpMessageShown())
        return 0;
    // compare the text before its first control tag (expanding ~k~ keys in a long text overflowed the buffer)
    int n = 0;
    while (t[n] && t[n] != '~' && n < 60)
        n++;
    if (n < 6)
        return 0;
    return strncmp(CHud::m_HelpMessageToPrint, t, n) == 0 ? 1 : 0;
}

// What the touch buttons show: out[0] the weapon in hand, 1 and 2 the nearest vehicle's model and type (on foot), 3 and 4 the one driven
extern "C" void PortAndroidEquip(int *out)
{
    CPlayerPed *p = FindPlayerPed(-1);
    out[0] = p ? (int)p->GetWeapon()->m_eWeaponType : 0;
    out[1] = portNearModel; out[2] = portNearType;
    CVehicle *v = FindPlayerVehicle(-1, false);
    out[3] = v ? (int)v->GetModelIndex() : 0;
    out[4] = v ? (int)v->GetVehicleType() : 0;
    // a vending machine within two metres (on foot): the check button shows
    out[6] = p && !v ? PortPickupNear() : 0;
    out[5] = 0;
    if (p && !v) {
        CVector at = p->GetPosition();
        CObjectPool &op = CPools::GetObjectPool();
        for (int i = op.GetSize() - 1; i >= 0; i--) {
            CObject *o = op.GetSlot(i);
            if (!o)
                continue;
            int mdl = (int)o->GetModelIndex();
            if (mdl != 955 && mdl != 956 && mdl != 1209 && mdl != 1775 && mdl != 1776)
                continue;
            CVector d = o->GetPosition() - at;
            if (d.x * d.x + d.y * d.y + d.z * d.z < 4.0f) {
                out[5] = 1;
                break;
            }
        }
    }
}

// 1 when the weapon in hand is a gun (the fire button's icon is then the shot)
extern "C" int PortAndroidHasGun()
{
    CPlayerPed *p = FindPlayerPed(-1);
    if (!p)
        return 0;
    int t = (int)p->GetWeapon()->m_eWeaponType;
    return ((t >= WEAPONTYPE_GRENADE && t <= WEAPONTYPE_MINIGUN && t != WEAPONTYPE_FREEFALL_BOMB) || (t >= WEAPONTYPE_SPRAYCAN && t <= WEAPONTYPE_CAMERA)) ? 1 : 0;
}

// The vehicle the player drives: bit 1 in one, 2 bike (forward and side shots), 4 has nitro, 8 a gun in hand; bits 8+ = vehicle type + 1
extern "C" int PortAndroidVeh()
{
    CVehicle *v = FindPlayerVehicle(-1, false);
    if (!v)
        return 0;
    int r = 1;
    int t = v->GetVehicleType();
    if (t == 9)
        r |= 2;  // VEHICLE_TYPE_BIKE
    if (v->m_nNitroBoosts > 0)
        r |= 4;
    if (PortAndroidHasGun())
        r |= 8;
    int mdl = (int)v->GetModelIndex();
    if (mdl == 425 || mdl == 520)
        r |= 16;  // Hunter, Hydra: missiles
    if (mdl == 425 || mdl == 520 || mdl == 476 || mdl == 447)
        r |= 32;  // Hunter, Hydra, Rustler, Seasparrow: guns
    if (t == 2)
        r |= 64;  // quad
    if (t == 10)
        r |= 128; // bicycle
    return r | ((t + 1) << 8);
}

// Numbers for the achievements: out[0] money, 1 wanted stars, 2 armour, 3 minutes played, 4 people killed, 5 respect, 6 times arrested, 7 sex appeal, 8 on foot/in vehicle type, 9 health
extern "C" void PortAndroidAchv(int *out)
{
    CPlayerPed *p = FindPlayerPed(-1);
    for (int i = 0; i < 10; i++)
        out[i] = 0;
    if (!p)
        return;
    CPlayerInfo *pi = p->GetPlayerInfoForThisPlayerPed();
    out[0] = pi ? (int)pi->Score : 0;
    out[1] = p->GetWantedLevel();
    out[2] = (int)p->m_nArmour;
    out[3] = (int)(CTimer::m_snTimeInMillisecondsNonClipped / 60000);
    out[4] = (int)CStats::GetStatValue(PEOPLE_KILLED_BY_PLAYER);
    out[5] = (int)CStats::GetStatValue(RESPECT_TOTAL);
    out[6] = (int)CStats::GetStatValue(TIMES_ARRESTED);
    out[7] = (int)CStats::GetStatValue(SEX_APPEAL);
    CVehicle *v = FindPlayerVehicle(-1, false);
    out[8] = v ? v->GetVehicleType() + 1 : 0;
    out[9] = (int)p->m_nHealth;
}

static int tuneRequest;
extern "C" void PortAndroidMissionTune() { tuneRequest = 1; }

// The in-game panel (GameActivity): freeze / unfreeze the game behind it
extern "C" void PortAndroidPause(int on)
{
    if (on)
        CTimer::StartUserPause();
    else
        CTimer::EndUserPause();
}

// 0 saved; 1 on a mission; 2 cutscene; 3 in a vehicle; 4 not standing still; 5 not playing; 6 the save failed
static int DoAndroidSave(int slot)
{
    if (FrontEndMenuManager.m_field5c || gGameState != GS_PLAYING_GAME || CLoadingScreen::IsActive())
        return 5;
    if (CCutsceneMgr::IsCutsceneRunning())
        return 2;
    CPlayerPed *player = FindPlayerPed(-1);
    if (!player)
        return 5;
    if (FindPlayerVehicle(-1, false))
        return 3;
    if (CTheScripts::IsPlayerOnAMission())
        return 1;
    CVector v = player->GetMoveSpeed();
    if (v.x * v.x + v.y * v.y + v.z * v.z > 0.0004f)
        return 4;
    int8 r = PcSaveHelper.SaveSlot((int8)slot);
    PcSaveHelper.PopulateSlotInfo();
    return r == NO_ERR_SUCCESS ? 0 : 6;
}

// The save runs on the game's thread (MessageLoop -> PortAndroidApplyLook): the launcher asks, then polls the result (-1 = pending)
static int saveRequest = -1, saveResult = -1;
extern "C" void PortAndroidSave(int slot) { saveResult = -1; saveRequest = slot; }
extern "C" int PortAndroidSaveResult() { return saveResult; }

static void PortCoopGameTick();

// The launcher's graphics quality and automatic optimisation, real ones: the quality sets the game's draw distance (the
// engine's own LOD scale), and with the optimisation on, the draw distance follows the frame rate -- down a step while
// the game runs under its target, back up once it has run at it for a while -- so a phone that cannot hold the frame rate
// (or is getting hot) draws less rather than stuttering. The game's speed is untouched.
static void PortAutoTune()
{
    static int state;   // 0 not read, 1 on, -1 off
    static float baseLod, curLod;
    static int target, goodWindows, frames, seenVersion;
    static bool autoOpt;
    static std::chrono::steady_clock::time_point windowStart;
    if (state == -1)
        return;
    int quality = 1, drawMilli = 0, fps = 60;
    bool opt = true;
    if (gPortGfxVersion == 0) {   // the launcher's start-up values, as environment
        const char *q = getenv("GTASA_PORT_QUALITY");   // 0 low, 1 medium, 2 high, 3 automatic
        if (!q) { state = -1; return; }
        quality = atoi(q);
        const char *ao = getenv("GTASA_PORT_AUTOOPT");
        opt = !ao || atoi(ao) != 0;
        const char *cap = getenv("GTASA_PORT_MAXFPS");
        fps = cap && atoi(cap) > 0 ? atoi(cap) : 60;
        if (const char *dd = getenv("GTASA_PORT_DRAWDIST"))
            drawMilli = atoi(dd);
    } else {                      // changed from the in-game settings
        quality = gPortQuality < 0 ? 1 : gPortQuality;
        drawMilli = gPortDrawDist;
        opt = gPortAutoOpt != 0;
        fps = gPortFpsLimit > 0 ? gPortFpsLimit : 60;
    }
    if (state == 0 || seenVersion != gPortGfxVersion) {
        if (state == 0 && (!FindPlayerPed(-1) || gGameState != GS_PLAYING_GAME || CLoadingScreen::IsActive()))
            return;
        seenVersion = gPortGfxVersion;
        autoOpt = opt;
        target = fps;
        baseLod = quality == 0 ? LOD_MIN : quality == 2 ? 1.5f : quality == 3 ? 1.5f : 1.2f;
        curLod = quality == 3 ? 1.2f : baseLod;
        if (drawMilli > 0) {   // a draw distance of the player's own
            baseLod = drawMilli / 1000.0f;
            curLod = baseLod;
        }
        FrontEndMenuManager.m_PrefsLOD = curLod;
        CRenderer::SetLodDistanceScale(curLod);
        fprintf(stderr, "quality: %d, draw distance %.2f, optimisation %s, target %d fps\n", quality, curLod, autoOpt ? "on" : "off", target);
        state = 1;
        goodWindows = 0; frames = 0;
        windowStart = std::chrono::steady_clock::now();
        return;
    }
    if (!autoOpt)
        return;
    int ui = PortAndroidUiMode();
    auto now = std::chrono::steady_clock::now();
    if (ui == 1 || ui == 3 || ui == 2) {   // menu, loading, cutscene: not measured
        frames = 0; windowStart = now; goodWindows = 0;
        return;
    }
    frames++;
    if (now - windowStart < std::chrono::seconds(3))
        return;
    float seconds = std::chrono::duration<float>(now - windowStart).count();
    float measured = frames / seconds;
    frames = 0; windowStart = now;
    if (measured < target * 0.88f && curLod > LOD_MIN) {
        curLod = curLod - 0.1f < LOD_MIN ? LOD_MIN : curLod - 0.1f;
        goodWindows = 0;
        CRenderer::SetLodDistanceScale(curLod);
        fprintf(stderr, "quality: %.1f fps under the %d target, draw distance down to %.2f\n", measured, target, curLod);
    } else if (measured >= target * 0.96f) {
        if (++goodWindows >= 3 && curLod < baseLod) {
            curLod = curLod + 0.05f > baseLod ? baseLod : curLod + 0.05f;
            goodWindows = 0;
            CRenderer::SetLodDistanceScale(curLod);
            fprintf(stderr, "quality: steady at %.1f fps, draw distance up to %.2f\n", measured, curLod);
        }
    } else
        goodWindows = 0;
}

extern "C" { volatile int gPortAutoAim = -1; }

static void PortAndroidApplyLook()
{
    if (gPortAutoAim < 0) {
        const char *e = getenv("GTASA_PORT_AUTOAIM");
        gPortAutoAim = (e && e[0] == '1') ? 1 : 0;  // free camera unless auto aim is switched on
    }
    // auto aim: the pad's lock-on (the mouse way, free aim, is off); off: free aim
    CCamera::m_bUseMouse3rdPerson = gPortAutoAim ? false : true;
    if (pickupSwapRequest) {
        pickupSwapRequest = 0;
        PortPickupSwap();
    }
    CleoTick();
    PortAutoTune();
    PortCoopGameTick();
    if (tuneRequest) {
        tuneRequest = 0;
        AudioEngine.PreloadBeatTrack(11);
        AudioEngine.PlayPreloadedBeatTrack(true);
    }
    if (phoneRequest) {
        PortPhoneAction(phoneRequest);
        phoneRequest = 0;
    }
    if (saveRequest >= 0) {
        int sl = saveRequest;
        saveRequest = -1;
        saveResult = DoAndroidSave(sl);
    }
    androidFrames++;
    if (statsPending > 0) {
        statsPending--;
        if (FrontEndMenuManager.m_field5c && FrontEndMenuManager.GetCurrentScreenForPort() == SCR_PAUSEMENU) {
            FrontEndMenuManager.SwitchToNewScreen(SCR_STATS);
            statsPending = 0;
        }
    }
    int dx = __atomic_exchange_n(&androidLookDx, 0, __ATOMIC_SEQ_CST);
    int dy = __atomic_exchange_n(&androidLookDy, 0, __ATOMIC_SEQ_CST);
    if ((!dx && !dy) || gGameState != GS_PLAYING_GAME || FrontEndMenuManager.m_field5c || CCutsceneMgr::IsCutsceneRunning())
        return;
    CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    if (cam.Mode != CCam::MODE_FOLLOWPED || FindPlayerVehicle(-1, false))
        return;
    cam.Beta -= dx * 0.006f;
    cam.Alpha += dy * 0.005f;
    if (cam.Alpha > 0.7853982f)
        cam.Alpha = 0.7853982f;
    else if (cam.Alpha < -1.5620697f)
        cam.Alpha = -1.5620697f;
    while (cam.Beta > 3.1415927f)
        cam.Beta -= 6.2831855f;
    while (cam.Beta < -3.1415927f)
        cam.Beta += 6.2831855f;
}
#endif


// ---------------------------------------------------------------------------------------------------------------------
// The two-phone co-op (launcher: Multiplayer). The network side is coop/PortCoop.cpp (SA:COOP's protocol and server);
// this is the game side: it sends our player's state and shows the other players as peds that walk to where they are.
extern "C" {
int PortCoopBegin(int host, const char *addr, int port, const char *name, const char *dataDir, int maxPlayers);
void PortCoopEnd();
int PortCoopPump(int ingame);
void PortCoopSend(const float *st, const int *iv);
int PortCoopRemoteCount();
int PortCoopRemote(int index, int *id, char *name, int nameSize, float *st, int *iv, unsigned *ageMs);
const char *PortCoopStatus();
}

struct CoopPed {
    int id;
    CPed *ped;
    uint32_t lastTask;
};
static std::vector<CoopPed> coopPeds;
static int coopStarted;   // 0 not yet, 1 started
static const int kCoopModel = 7;  // a plain civilian (MALE01) stands for the other player until the look is synced

static void CoopRemovePed(CoopPed &c)
{
    if (c.ped) {
        CWorld::Remove(c.ped);
        delete c.ped;
        CPopulation::ms_nTotalMissionPeds--;
        c.ped = nullptr;
    }
}

static CPed *CoopMakePed(const CVector &at)
{
    CCivilianPed *ped = new CCivilianPed(PEDTYPE_CIVMALE, kCoopModel);
    ped->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f), false);
    ped->SetCharCreatedBy(MISSION_CHAR);
    ped->m_nPedFlags.bAllowMedicsToReviveMe = false;
    ped->m_nPedFlags.bNeverEverTargetThisPed = true;
    ped->SetPosition(at);
    ped->SetOrientation(0.0f, 0.0f, 0.0f);
    CWorld::Add(ped);
    CPopulation::ms_nTotalMissionPeds++;
    return ped;
}

static void PortCoopGameTick()
{
    const char *mode = getenv("GTASA_COOP");
    if (!mode || !*mode)
        return;
    CPlayerPed *p = FindPlayerPed(-1);
    int ui = PortAndroidUiMode();
    bool playing = p && (ui == 0 || ui == 4 || ui == 5);
    if (!coopStarted) {
        if (!playing)
            return;
        coopStarted = 1;
        const char *addr = getenv("GTASA_COOP_ADDR");
        const char *port = getenv("GTASA_COOP_PORT");
        const char *name = getenv("GTASA_COOP_NAME");
        const char *dir = getenv("GTASA_COOP_DIR");
        fprintf(stderr, "co-op: %s, address %s, port %s\n", mode, addr ? addr : "-", port ? port : "7788");
        const char *mx = getenv("GTASA_COOP_MAX");
        PortCoopBegin(strcmp(mode, "host") == 0, addr, port ? atoi(port) : 7788, name, dir, mx ? atoi(mx) : 2);
    }
    int state = PortCoopPump(playing ? 1 : 0);
    // a joiner that gets no answer (the host is still loading) tries again every few seconds
    if (state == 3 && strcmp(mode, "host") != 0) {
        static std::chrono::steady_clock::time_point failedAt;
        static bool waiting; static int tries;
        auto nowT = std::chrono::steady_clock::now();
        if (!waiting) { waiting = true; failedAt = nowT; }
        else if (nowT - failedAt > std::chrono::seconds(4) && tries < 60) {
            waiting = false; tries++;
            fprintf(stderr, "co-op: trying again (%d)\n", tries);
            PortCoopEnd();
            const char *addr = getenv("GTASA_COOP_ADDR"), *port = getenv("GTASA_COOP_PORT");
            PortCoopBegin(0, addr, port ? atoi(port) : 7788, getenv("GTASA_COOP_NAME"), getenv("GTASA_COOP_DIR"), 2);
        }
    }
    static int lastState = -1;
    if (state != lastState) {
        lastState = state;
        fprintf(stderr, "co-op: state %d (%s)\n", state, PortCoopStatus());
    }
    if (!playing || state != 2)
        return;

    // ---- ours: the position, the speed and what we hold
    {
        CVector pos = p->GetPosition();
        CVector sp = p->GetMoveSpeed() * 50.0f;
        float st[7] = { pos.x, pos.y, pos.z, sp.x, sp.y, sp.z, p->GetHeading() };
        int iv[9] = { (int)p->m_nHealth, (int)p->m_nArmour, (int)p->GetWeapon()->m_eWeaponType, p->GetWeapon()->m_nAmmoTotal,
                      p->m_nPedFlags.bIsDucking ? 1 : 0, (int)p->m_eMoveState, (int)CGame::currArea, 0, 0 };
        PortCoopSend(st, iv);
    }

    // ---- theirs: one ped each, walking to where the other player is
    uint32_t now = (uint32_t)CTimer::GetTimeInMilliseconds();
    int n = PortCoopRemoteCount();
    std::vector<int> seen;
    for (int i = 0; i < n; i++) {
        int id, iv[9];
        char name[40];
        float st[7];
        unsigned age;
        if (!PortCoopRemote(i, &id, name, sizeof(name), st, iv, &age))
            continue;
        seen.push_back(id);
        CoopPed *c = nullptr;
        for (auto &e : coopPeds)
            if (e.id == id)
                c = &e;
        CVector target(st[0], st[1], st[2]);
        if (!c) {
            if (!CStreaming::HasModelLoaded(kCoopModel)) {
                CStreaming::RequestModel(kCoopModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
                CStreaming::LoadAllRequestedModels(false);
                if (!CStreaming::HasModelLoaded(kCoopModel))
                    continue;
            }
            CoopPed made;
            made.id = id;
            made.ped = CoopMakePed(target);
            made.lastTask = 0;
            coopPeds.push_back(made);
            c = &coopPeds.back();
        }
        CPed *ped = c->ped;
        if (!ped)
            continue;
        ped->m_nHealth = 100.0f;
        CVector cur = ped->GetPosition();
        CVector d = target - cur;
        float dist = sqrtf(d.x * d.x + d.y * d.y);
        if (dist > 15.0f || fabsf(d.z) > 6.0f) {
            ped->Teleport(target, false);
            c->lastTask = 0;
            continue;
        }
        if (now - c->lastTask < 120)
            continue;
        c->lastTask = now;
        float speed = sqrtf(st[3] * st[3] + st[4] * st[4]);
        int ms = speed < 0.4f ? PEDMOVE_STILL : speed < 2.2f ? PEDMOVE_WALK : speed < 5.0f ? PEDMOVE_RUN : PEDMOVE_SPRINT;
        CVector aim(st[0] + st[3] * 0.35f, st[1] + st[4] * 0.35f, st[2]);
        if (ms == PEDMOVE_STILL) {
            if (dist < 0.6f)
                continue;
            ms = PEDMOVE_WALK;
            aim = target;
        }
        ped->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexGoToPointAndStandStill(ms, aim, 0.5f, 2.0f, false, true), true);
    }
    for (size_t i = 0; i < coopPeds.size();) {
        bool keep = false;
        for (int id : seen)
            if (id == coopPeds[i].id)
                keep = true;
        if (!keep) {
            CoopRemovePed(coopPeds[i]);
            coopPeds.erase(coopPeds.begin() + i);
        } else {
            i++;
        }
    }
}
