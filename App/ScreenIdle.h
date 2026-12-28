#ifndef WATCH_SCREEN_IDLE_H
#define WATCH_SCREEN_IDLE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t last_activity_ms;
    uint8_t held;
    bool sleeping;
    bool suppress_keys;
} ScreenIdle;

/* Returns true once when the display should be turned off. Zero means Never. */
bool ScreenIdle_Timeout(ScreenIdle *idle, uint32_t now_ms, uint16_t seconds);
/* Returns true if the event must be withheld from page navigation. */
bool ScreenIdle_Input(ScreenIdle *idle, uint32_t now_ms, uint8_t held, bool activity);

#endif
