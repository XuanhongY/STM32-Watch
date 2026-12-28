#include "ScreenIdle.h"

bool ScreenIdle_Timeout(ScreenIdle *idle, uint32_t now_ms, uint16_t seconds)
{
    if (!seconds || idle->sleeping || idle->held ||
        now_ms - idle->last_activity_ms < (uint32_t)seconds * 1000U) return false;
    idle->sleeping = true;
    return true;
}

bool ScreenIdle_Input(ScreenIdle *idle, uint32_t now_ms, uint8_t held, bool activity)
{
    if (activity || idle->held || held) idle->last_activity_ms = now_ms;
    idle->held = held;
    if (idle->sleeping) {
        if (held) {
            idle->sleeping = false;
            idle->suppress_keys = true;
        }
        return true;
    }
    if (!idle->suppress_keys) return false;
    /* Consume the event that releases the last key as well. */
    if (!held) idle->suppress_keys = false;
    return true;
}
