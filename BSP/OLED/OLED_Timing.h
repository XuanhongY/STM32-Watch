#ifndef WATCH_OLED_TIMING_H
#define WATCH_OLED_TIMING_H

#ifdef WATCH_UI_TIMING
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t total_ticks;
    uint32_t count, min_ticks, max_ticks, last_ticks, failures;
} WatchTimingStats;

typedef struct {
    uint32_t ticks_per_second;
    bool uses_cycles;
    WatchTimingStats menu_draw, full_flush, partial_flush, page_switch;
    WatchTimingStats menu_transfer;
    uint32_t menu_missed_frames;
    WatchTimingStats list_draw;
    uint32_t list_missed_frames;
    WatchTimingStats slide_draw;
    uint32_t slide_missed_frames;
} WatchUiTiming;

extern volatile WatchUiTiming watch_ui_timing;

void OLED_TimingInit(void);
uint32_t OLED_TimingNow(void);
void OLED_TimingRecord(volatile WatchTimingStats *stats, uint32_t start, bool success);
#endif

#endif
