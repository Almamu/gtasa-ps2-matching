#include "Game/Core/Clock.h"

// 0x22CD30; the PC version's source, unchanged
void CClock::NormaliseGameClock()
{
    while (ms_nGameClockSeconds >= CLOCK_SECONDS_PER_MINUTE)
    {
        ms_nGameClockSeconds -= CLOCK_SECONDS_PER_MINUTE;
        ms_nGameClockMinutes++;
    }
    while (ms_nGameClockMinutes >= CLOCK_MINUTES_PER_HOUR)
    {
        ms_nGameClockMinutes -= CLOCK_MINUTES_PER_HOUR;
        ms_nGameClockHours++;
    }
    while (ms_nGameClockHours >= CLOCK_HOURS_PER_DAY)
    {
        ms_nGameClockDays++;
        ms_nGameClockHours -= CLOCK_HOURS_PER_DAY;
    }
    while (ms_nGameClockDays > CLOCK_MAX_DAYS_PER_MONTH)
    {
        ms_nGameClockMonths++;
        ms_nGameClockDays = 1;
    }
    while (ms_nGameClockMonths > CLOCK_MONTHS_PER_YEAR)
        ms_nGameClockMonths = 1;
}
