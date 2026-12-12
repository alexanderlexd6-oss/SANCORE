#pragma once

#include "dma.h"

// the time step is a 50th of a second (20 ms): a speed per step times this is per second. Real name unknown: Android
// has the literals
#define TIMER_STEPS_PER_SECOND 50.0f  // real name unknown

// GTA_FIXES' frame-rate fixes take PC's default frame limiter's 25 fps as their reference (the user's choice,
// 2026-12-04): a 25 fps frame is 2.0 of time step, so at 25 fps every fix gives what PC gives. A fix of something PC
// does once a frame multiplies a value per time step by CTimer::GetTimeStep(): an amount x a frame is x / 2 a time
// step, a factor f a frame (a damping) is Pow(sqrt(f), time step), a floor or threshold worth one frame is twice its
// value per time step, and an action once a frame is done once every 40 ms of the game clock. Each site names its
// constant, with PC's value a frame in its comment (docs/decompiling.md's Fixes section)

class CTimer
{
public:
    static uint32 m_snTimeInMilliseconds;
    static uint32 m_snTimeInMillisecondsNonClipped;
    static uint32 m_snPreviousTimeInMilliseconds;
    static uint32 m_snPPreviousTimeInMilliseconds;
    static uint32 m_snPPPreviousTimeInMilliseconds;
    static uint32 m_snPPPPreviousTimeInMilliseconds;
    static uint32 m_snPreviousTimeInMillisecondsNonClipped;
    static uint32 m_snTimeInMillisecondsPauseMode;
#if defined(GTA_FIXES)
    // the frame's whole milliseconds of the time step and of the unclipped one, their fractions carried (#4943,
    // GetTimeElapsedInMilliseconds), and the steps they were worked out for
    static uint32 ms_nTimeElapsedInMilliseconds;
    static uint32 ms_nTimeElapsedInMillisecondsNonClipped;
    static float ms_fTimeStepOfElapsed;
    static float ms_fTimeStepNonClippedOfElapsed;
#endif
    static float game_FPS;
    static float ms_fSlowMotionScale;
    static float ms_fTimeScale;
    static float ms_fTimeStep;
    static float ms_fTimeStepNonClipped;
    static float ms_fOldTimeStep;
    static UInt32 m_FrameCounter;
    static bool m_UserPause;
    static bool m_CodePause;
    static bool8 bSlowMotionActive;
    static bool8 bSkipProcessThisFrame;
    static void Initialise();
    static void Shutdown();
    static void Stop();
    static void Update();
    static void UpdateVariables(float timeElapsed);
    static void Suspend();
    static void Resume();
    static uint32 GetTimeInMilliseconds() { return m_snTimeInMilliseconds; }
    static uint32 GetTimeInMillisecondsNonClipped() { return m_snTimeInMillisecondsNonClipped; }
    static uint32 GetPreviousTimeInMilliseconds() { return m_snPreviousTimeInMilliseconds; }
    static uint32 GetPPreviousTimeInMilliseconds() { return m_snPPreviousTimeInMilliseconds; }
    static uint32 GetPPPreviousTimeInMilliseconds() { return m_snPPPreviousTimeInMilliseconds; }
    static uint32 GetPPPPreviousTimeInMilliseconds() { return m_snPPPPreviousTimeInMilliseconds; }
    static uint32 GetPreviousTimeInMillisecondsNonClipped() { return m_snPreviousTimeInMillisecondsNonClipped; }
    // the member, ahead of GetTimeStep as libGTASA's DWARF has them (Timer.h:83, GetTimeStep :90; none of its 90
    // inlined instances nests GetTimeStep): carai.cpp's run has this copy (41bd30) ahead of GetTimeStep's (41bd50),
    // which a call to GetTimeStep turns round (#4475).
    // The explicit cast is libGTASA's (was FAKEMATCH #4823): in its inlined instances (CGangWars::Update's three, rows
    // Timer.h:83) the conversion is at column 65, the multiply at 74, ms_fTimeStep at 77 and the divide at 90. clang
    // puts a conversion at its operand's first column, so the converted value is a bracketed `(1000.0f * (ms_fTimeStep
    // / 50.0f))` starting 9 columns past where `return ` ends (GetTimeInMilliseconds' member, :76, starts 1 past it),
    // room for `(uint32) `. GetTimeElapsedInMillisecondsNonClipped's rows (:87, CTheScripts::Process) have the same
    // shape 10 columns on, its name's extra length. Android's text has no cast. The cast is one compiler temporary,
    // which CTaskSimpleGunControl::ProcessPed (625270) needs for its MagnitudeSqr's z,x,y operand order (op's T512 on
    // #4475); without it that order is x,y,z.
#if defined(GTA_FIXES)
    // A fix of PC's own frame-rate dependence (#4943, GTA_FIXES: docs/decompiling.md). PC's value is the time step
    // truncated to whole milliseconds, so every per-frame countdown and counter that adds or takes it (the HUD's
    // message timers, task and vehicle timers, CStats' counters, the scripts' onscreen clock, about a hundred sites)
    // lost each frame's fraction and ran slow at high frame rates: 1% at 30 fps, 4% at 60, 10% at 300, 30% at 630.
    // UpdateVariables now works out each frame's whole milliseconds once, carrying the fraction to the next frame as
    // the clocks do (#4937), so their sum follows the time step. While something else has set the time step (the
    // collision's sub-steps in CPhysical, a replay or a loaded game's restore), PC's value of that step is given
    static uint32 GetTimeElapsedInMilliseconds()
    {
        if (ms_fTimeStep == ms_fTimeStepOfElapsed)
            return ms_nTimeElapsedInMilliseconds;
        return (uint32)((ms_fTimeStep / TIMER_STEPS_PER_SECOND) * 1000.0f);
    }
#else
    static uint32 GetTimeElapsedInMilliseconds() { return (uint32)((ms_fTimeStep / TIMER_STEPS_PER_SECOND) * 1000.0f); }
#endif
    static float GetTimeElapsedInSeconds() { return GetTimeElapsedInMilliseconds() / 1000.0f; }
    // the member, as Android's: script.cpp's run has this copy (4633b0) and no GetTimeStepInSecondsNonClipped (the
    // first is 5328a0), and the original has no GetTimeStepNonClipped at all. Without the brackets 4633b0 differs
    // (inl4, #3751)
#if defined(GTA_FIXES)
    // as GetTimeElapsedInMilliseconds (#4943), for the unclipped time step
    static uint32 GetTimeElapsedInMillisecondsNonClipped()
    {
        if (ms_fTimeStepNonClipped == ms_fTimeStepNonClippedOfElapsed)
            return ms_nTimeElapsedInMillisecondsNonClipped;
        return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND) * 1000.0f;
    }
#else
    static uint32 GetTimeElapsedInMillisecondsNonClipped()
    {
        return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND) * 1000.0f;
    }
#endif
    // GetTimeScale's body ahead of SetTimeScale's: the original's copies in cheat.cpp's run are GetTimeScale (4383e0)
    // then SetTimeScale (4383f0). libGTASA declares SetTimeScale first (Timer.h:88, GetTimeScale :89) but defines it
    // after the class (:115). Defined after the class here, it changes PedGroup's count-fragile 5f8180 (9 bytes), so
    // the two swap places in the class instead (#3750, phi)
    static float GetTimeScale() { return ms_fTimeScale; }
    static void SetTimeScale(float fTimeScale) { ms_fTimeScale = fTimeScale; }
    // libGTASA's place (Timer.h:90), after GetTimeScale and ahead of SetTimeStep (#4475)
    static float GetTimeStep() { return ms_fTimeStep; }
    // PC's: Android's `timeStep > 0.00001f ? timeStep : 0.00001f` stores either arm with an integer mov, where
    // CPhysical::ApplySpeed and ProcessCollision pick the value on the x87 stack and store it once (#6)
    static void SetTimeStep(float timeStep)
    {
        if (timeStep <= 0.00001f)
            timeStep = 0.00001f;
        ms_fTimeStep = timeStep;
    }
    static float GetTimeStepNonClipped() { return ms_fTimeStepNonClipped; }
    static float GetTimeStepInSeconds() { return (ms_fTimeStep / TIMER_STEPS_PER_SECOND); }
    static float GetTimeStepInSecondsNonClipped() { return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND); }
    static float GetOldTimeStep() { return ms_fOldTimeStep; }
    // libGTASA's DWARF declares it here (Timer.h:96) and nothing has code for it; PC's copy is script.obj's 4633d0,
    // `xor eax, eax; ret`, after GetTimeElapsedInMillisecondsNonClipped's 4633b0 (stb's 2026-11-27-1331, #3751). Its
    // IL moves every later .pch record 0x56 on, which Ped.h's readers take with ~CAEPedWeaponAudioEntity's (pch7)
    static uint32 GetDebugTimer() { return 0; }
    static uint32 GetCyclesPerMillisecond();
    static uint32 GetCyclesPerFrame();
    static uint32 GetCurrentTimeInCycles();
    static uint32 GetCurrentTimeInMilleseconds() { return GetCurrentTimeInCycles() / GetCyclesPerMillisecond(); }
    static uint32 GetCurrentTimeInPauseMode() { return m_snTimeInMillisecondsPauseMode; }
    static bool GetIsSlowMotionActive();
    static void StartUserPause();
    static void EndUserPause();
};

// either pause. libGTASA's rows put all of a `CTimer::m_UserPause || CTimer::m_CodePause` test (both loads and both
// branches) at one column, where the two written out have a column each: a macro (#2777). real name unknown: named
// from what it tests
#define TIMER_PAUSED (CTimer::m_UserPause || CTimer::m_CodePause)
// and neither: the rows put a negated test's code at the condition's first column too, where `!TIMER_PAUSED` has it
// one column on (after the `!`) and `TIMER_NOT_PAUSED` adds the comparison's column inside an `&&`. real name
// unknown: named from what it tests
#define TIMER_NOT_PAUSED (!CTimer::m_UserPause && !CTimer::m_CodePause)
