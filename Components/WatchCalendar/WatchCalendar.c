#include "WatchCalendar.h"

#define DAY_SECONDS 86400U
#define EPOCH_DAYS 36525U

static bool leap_year(uint16_t year)
{
    return year % 4U == 0 && (year % 100U != 0 || year % 400U == 0);
}

uint8_t WatchCalendar_MonthDays(uint16_t year, uint8_t month)
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    return (uint8_t)(days[month - 1] + (month == 2 && leap_year(year)));
}

static uint16_t year_days(uint16_t year)
{
    return (uint16_t)(365 + leap_year(year));
}

bool WatchCalendar_Encode(const WatchDateTime *t, uint32_t *seconds)
{
    if (!t || !seconds || t->year < WATCH_YEAR_MIN || t->year > WATCH_YEAR_MAX ||
        t->day < 1 || t->day > WatchCalendar_MonthDays(t->year, t->month) ||
        t->hour > 23 || t->minute > 59 || t->second > 59) return false;

    uint32_t days = t->day - 1U;
    for (uint16_t y = WATCH_YEAR_MIN; y < t->year; ++y) days += year_days(y);
    for (uint8_t m = 1; m < t->month; ++m) days += WatchCalendar_MonthDays(t->year, m);
    *seconds = days * DAY_SECONDS + t->hour * 3600U + t->minute * 60U + t->second;
    return true;
}

bool WatchCalendar_Decode(uint32_t seconds, WatchDateTime *t)
{
    uint32_t days = seconds / DAY_SECONDS;
    if (!t || days >= EPOCH_DAYS) return false;

    uint16_t y = WATCH_YEAR_MIN;
    uint8_t m = 1;
    while (days >= year_days(y)) {
        days -= year_days(y);
        ++y;
    }
    uint8_t month_days = WatchCalendar_MonthDays(y, m);
    while (days >= month_days) {
        days -= month_days;
        month_days = WatchCalendar_MonthDays(y, ++m);
    }
    *t = (WatchDateTime){y, m, (uint8_t)(days + 1U), (uint8_t)(seconds / 3600U % 24U),
                         (uint8_t)(seconds / 60U % 60U), (uint8_t)(seconds % 60U)};
    return true;
}
