// gta-sa-recomp (Android): the on-screen controls' game controller.
//
// The touch overlay (com.gtasapc.recomp.GameActivity, Java) calls these to press the buttons and move the sticks of a
// virtual SDL game controller (SDL_JoystickAttachVirtualEx, the way window_sdl2.cpp's $GTASA_PORT_TEST_PAD does), which
// the Linux port's pad code then reads like a real PS2-layout pad: SDL_CONTROLLER_BUTTON_A is cross, B circle, X
// square, Y triangle, the shoulders L1 and R1, the triggers L2 and R2, the stick clicks L3 and R3.
#ifdef __ANDROID__
#include <SDL.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

namespace {

pthread_mutex_t padLock = PTHREAD_MUTEX_INITIALIZER;
SDL_Joystick *pad;
bool failed;

// The pad exists once SDL's joystick subsystem does (the game starts it with its window); until then presses are dropped
SDL_Joystick *EnsurePad()
{
    if (pad && SDL_JoystickGetAttached(pad))
        return pad;
    pad = NULL;
    if (!SDL_WasInit(SDL_INIT_JOYSTICK))
        return NULL;
    SDL_VirtualJoystickDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    desc.naxes = SDL_CONTROLLER_AXIS_MAX;
    desc.nbuttons = SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1;
    desc.name = "Controles tactiles";
    int device = SDL_JoystickAttachVirtualEx(&desc);
    if (device < 0 || !(pad = SDL_JoystickOpen(device))) {
        if (!failed)
            fprintf(stderr, "touch pad: %s\n", SDL_GetError());
        failed = true;
        pad = NULL;
        return NULL;
    }
    // SDL reads a trigger's travel from the axis's whole range: 0 would be half pressed (L2 and R2, "look left" and "look right" in a car, held for ever)
    SDL_JoystickSetVirtualAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
    SDL_JoystickSetVirtualAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
    fprintf(stderr, "touch pad: virtual game controller attached\n");
    return pad;
}

}  // namespace

extern "C" {

JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativePadButton(JNIEnv *, jclass, jint button, jboolean down)
{
    pthread_mutex_lock(&padLock);
    static int traced;
    if (SDL_Joystick *joystick = EnsurePad()) {
        int ok = SDL_JoystickSetVirtualButton(joystick, button, down ? 1 : 0);
        if (traced++ < 40)
            fprintf(stderr, "touch pad: button %d %s -> %d\n", (int)button, down ? "down" : "up", ok);
    } else if (traced++ < 40)
        fprintf(stderr, "touch pad: button %d dropped (no pad yet)\n", (int)button);
    pthread_mutex_unlock(&padLock);
}

// The overlay calls this every moment until it is true, so the pad is there (and the game has it) before the first touch
JNIEXPORT jboolean JNICALL Java_com_gtasapc_recomp_GameActivity_nativePadInit(JNIEnv *, jclass)
{
    pthread_mutex_lock(&padLock);
    bool ok = EnsurePad() != NULL;
    pthread_mutex_unlock(&padLock);
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativePadAxis(JNIEnv *, jclass, jint axis, jint value)
{
    pthread_mutex_lock(&padLock);
    if (SDL_Joystick *joystick = EnsurePad())
        SDL_JoystickSetVirtualAxis(joystick, axis, (Sint16)value);
    pthread_mutex_unlock(&padLock);
}

}  // extern "C"
#endif

extern "C" int PortAndroidMenuActive();

extern "C" JNIEXPORT jboolean JNICALL Java_com_gtasapc_recomp_GameActivity_nativeMenuActive(JNIEnv *, jclass)
{
    return PortAndroidMenuActive() ? JNI_TRUE : JNI_FALSE;
}

extern "C" int PortAndroidUiMode();

extern "C" JNIEXPORT jint JNICALL Java_com_gtasapc_recomp_GameActivity_nativeUiMode(JNIEnv *, jclass)
{
    return PortAndroidUiMode();
}

int androidLookDx, androidLookDy;  // the drag, taken once a frame by osw_linux.cpp's PortAndroidApplyLook

extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativeLook(JNIEnv *, jclass, jint dx, jint dy)
{
    __atomic_fetch_add(&androidLookDx, (int)dx, __ATOMIC_SEQ_CST);
    __atomic_fetch_add(&androidLookDy, (int)dy, __ATOMIC_SEQ_CST);
}

extern "C" void PortAndroidOpenStats();

extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativeOpenStats(JNIEnv *, jclass)
{
    PortAndroidOpenStats();
}

extern "C" void PortCleoKey(int vk, int down);
extern "C" volatile int gPortAutoAim;
extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativeAutoAim(JNIEnv *, jclass, jint on)
{
    gPortAutoAim = on ? 1 : 0;
}

extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativeCleoKey(JNIEnv *, jclass, jint vk, jboolean down)
{
    PortCleoKey(vk, down ? 1 : 0);
}

extern "C" void PortAndroidPhoneAction(int what);
extern "C" int PortAndroidCleoDigits();
extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativePhoneAction(JNIEnv *, jclass, jint what)
{
    PortAndroidPhoneAction(what);
}

extern "C" JNIEXPORT jint JNICALL Java_com_gtasapc_recomp_GameActivity_nativeCleoDigits(JNIEnv *, jclass)
{
    return PortAndroidCleoDigits();
}

extern "C" int PortAndroidPhone();
extern "C" JNIEXPORT jint JNICALL Java_com_gtasapc_recomp_GameActivity_nativePhone(JNIEnv *, jclass)
{
    return PortAndroidPhone();
}

extern "C" int PortAndroidHasGun();
extern "C" JNIEXPORT jint JNICALL Java_com_gtasapc_recomp_GameActivity_nativeHasGun(JNIEnv *, jclass)
{
    return PortAndroidHasGun();
}

extern "C" void PortAndroidPause(int on);
extern "C" void PortAndroidSave(int slot);
extern "C" int PortAndroidSaveResult();

extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativePause(JNIEnv *, jclass, jint on)
{
    PortAndroidPause(on);
}

extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativeSave(JNIEnv *, jclass, jint slot)
{
    PortAndroidSave(slot);
}

extern "C" JNIEXPORT jint JNICALL Java_com_gtasapc_recomp_GameActivity_nativeSaveResult(JNIEnv *, jclass)
{
    return PortAndroidSaveResult();
}

extern "C" int PortAndroidFrames();

extern "C" JNIEXPORT jint JNICALL Java_com_gtasapc_recomp_GameActivity_nativeFrames(JNIEnv *, jclass)
{
    return PortAndroidFrames();
}

extern "C" int PortAndroidVeh();
extern "C" JNIEXPORT jint JNICALL Java_com_gtasapc_recomp_GameActivity_nativeVeh(JNIEnv *, jclass)
{
    return PortAndroidVeh();
}

extern "C" void PortAndroidAchv(int *out);
extern "C" JNIEXPORT jintArray JNICALL Java_com_gtasapc_recomp_GameActivity_nativeAchv(JNIEnv *env, jclass)
{
    int v[10];
    PortAndroidAchv(v);
    jintArray a = env->NewIntArray(10);
    env->SetIntArrayRegion(a, 0, 10, v);
    return a;
}

extern "C" void PortAndroidMissionTune();
extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativeMissionTune(JNIEnv *, jclass)
{
    PortAndroidMissionTune();
}

extern "C" volatile int gPortFpsLimit, gPortVsyncOverride, gPortQuality, gPortDrawDist, gPortAutoOpt, gPortGfxVersion;

// the launcher's settings, live: the frame limit, the swap interval (0/1), the draw distance (thousandths, 0 by quality),
// the automatic optimisation (0/1) and the quality (0..3)
extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativeApplyGfx(JNIEnv *, jclass, jint fps, jint drawMilli, jint vsync, jint autoOpt, jint quality)
{
    gPortFpsLimit = fps;
    gPortVsyncOverride = vsync;
    gPortDrawDist = drawMilli;
    gPortAutoOpt = autoOpt;
    gPortQuality = quality;
    gPortGfxVersion = gPortGfxVersion + 1;
}

extern "C" void PortAndroidPickupSwap();
extern "C" JNIEXPORT void JNICALL Java_com_gtasapc_recomp_GameActivity_nativePickupSwap(JNIEnv *, jclass)
{
    PortAndroidPickupSwap();
}

extern "C" void PortAndroidEquip(int *out);
extern "C" JNIEXPORT jintArray JNICALL Java_com_gtasapc_recomp_GameActivity_nativeEquip(JNIEnv *env, jclass)
{
    int v[7] = { 0, 0, 0, 0, 0, 0, 0 };
    PortAndroidEquip(v);
    jintArray a = env->NewIntArray(7);
    env->SetIntArrayRegion(a, 0, 7, v);
    return a;
}
