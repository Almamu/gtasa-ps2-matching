#ifndef CLOCK_H
#define CLOCK_H

#include "types.h"

#define CLOCK_SECONDS_PER_MINUTE 60  // real name unknown
#define CLOCK_MINUTES_PER_HOUR 60  // real name unknown
#define CLOCK_HOURS_PER_DAY 24  // real name unknown
#define CLOCK_MONTHS_PER_YEAR 12  // real name unknown
#define CLOCK_MAX_DAYS_PER_MONTH 31  // real name unknown

class CClock
{
public:
    static uint8 daysInMonth[CLOCK_MONTHS_PER_YEAR];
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

    static void NormaliseGameClock();
};

#endif
