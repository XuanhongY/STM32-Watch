#ifndef WATCH_CALENDAR_H
#define WATCH_CALENDAR_H

#include <stdbool.h>
#include <stdint.h>

enum { WATCH_YEAR_MIN = 2000, WATCH_YEAR_MAX = 2099 };

typedef struct {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
} WatchDateTime;

uint8_t WatchCalendar_MonthDays(uint16_t year, uint8_t month);
bool WatchCalendar_Encode(const WatchDateTime *time, uint32_t *seconds);
bool WatchCalendar_Decode(uint32_t seconds, WatchDateTime *time);

#endif
