#pragma once

#include "dma.h"

// the clock's speed a new game starts with: a game minute per real second. Real name unknown: Android has the literal
#define CLOCK_DEFAULT_MS_PER_GAME_MINUTE 1000  // real name unknown

class CClock
{
public:
    static uint8 daysInMonth[12];
    static uint32 ms_nMillisecondsPerGameMinute;
    static uint32 ms_nLastClockTick;
    static uint8 ms_nGameClockMonths;
    static uint8 ms_nGameClockDays;
    static uint8 ms_nGameClockHours;
    static uint8 ms_nGameClockMinutes;
    static uint16 ms_nGameClockSeconds;
    static uint8 CurrentDay;
    static uint8 ms_Stored_nGameClockMonths;
    static uint8 ms_Stored_nGameClockDays;
    static uint8 ms_Stored_nGameClockHours;
    static uint8 ms_Stored_nGameClockMinutes;
    static uint16 ms_Stored_nGameClockSeconds;
    static bool bClockHasBeenStored;
    static void Initialise(uint32 nMillisecondsPerGameMinute);
    static void SetGameClock(uint8 nHours, uint8 nMinutes, uint8 nDay);
    static void NormaliseGameClock();
    static uint32 GetGameClockMinutesUntil(uint8 nHours, uint8 nMinutes);
    static void Update();
    static uint8 GetGameClockMonths() { return ms_nGameClockMonths; }
    static uint8 GetGameClockDays() { return ms_nGameClockDays; }
    static uint8 GetGameClockHours() { return ms_nGameClockHours; }
    static uint8 GetGameClockMinutes() { return ms_nGameClockMinutes; }
    static uint8 GetGameClockSeconds() { return ms_nGameClockSeconds; }
    static bool GetIsTimeInRange(uint8 nStartHour, uint8 nEndHour);
    static float GetMinutesSinceMidnight()
    {
        // the parentheses round the seconds are CTimeCycle::CalcColoursForPoint's (5603d0, matched): it's 9 bytes off
        // without them, and also in Android's order (minutes first, no parentheses)
        return ms_nGameClockHours * 60 + ms_nGameClockMinutes + (ms_nGameClockSeconds / 60.0f);
    }
    static void StoreClock();
    static void RestoreClock();
    static void OffsetClockByADay(Bool bForward);
};
