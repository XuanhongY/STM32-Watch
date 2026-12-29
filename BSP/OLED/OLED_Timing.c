#include "OLED_Timing.h"
#include "main.h"

#ifdef WATCH_UI_TIMING
volatile WatchUiTiming watch_ui_timing;

void OLED_TimingInit(void)
{
    watch_ui_timing.ticks_per_second = 1000U;
#if defined(__CORTEX_M) && (__CORTEX_M == 3U)
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    if (DWT->CTRL & DWT_CTRL_NOCYCCNT_Msk) return;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    uint32_t start = DWT->CYCCNT;
    __NOP();
    if (DWT->CYCCNT != start) {
        watch_ui_timing.uses_cycles = true;
        watch_ui_timing.ticks_per_second = SystemCoreClock;
    }
#endif
}

uint32_t OLED_TimingNow(void)
{
#if defined(__CORTEX_M) && (__CORTEX_M == 3U)
    if (watch_ui_timing.uses_cycles) return DWT->CYCCNT;
#endif
    return HAL_GetTick();
}

void OLED_TimingRecord(volatile WatchTimingStats *stats, uint32_t start, bool success)
{
    uint32_t elapsed = OLED_TimingNow() - start;
    if (!success) {
        if (stats->failures != UINT32_MAX) ++stats->failures;
        return;
    }
    if (stats->count == UINT32_MAX) return;
    if (!stats->count || elapsed < stats->min_ticks) stats->min_ticks = elapsed;
    if (elapsed > stats->max_ticks) stats->max_ticks = elapsed;
    stats->last_ticks = elapsed;
    stats->total_ticks += elapsed;
    ++stats->count;
}
#endif
