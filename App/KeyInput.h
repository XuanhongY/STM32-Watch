#ifndef WATCH_KEY_INPUT_H
#define WATCH_KEY_INPUT_H

#include "Button.h"
#include <stddef.h>

typedef struct {
    uint32_t timestamp_ms;
    uint16_t events;
    uint8_t key_id;
    uint8_t pressed_mask;
} KeyEvent_t;

_Static_assert(sizeof(KeyEvent_t) == 8 && offsetof(KeyEvent_t, timestamp_ms) == 0 &&
               offsetof(KeyEvent_t, events) == 4 && offsetof(KeyEvent_t, key_id) == 6 &&
               offsetof(KeyEvent_t, pressed_mask) == 7, "Key FIFO layout");
_Static_assert((BUTTON_EVENT_PRESS | BUTTON_EVENT_RELEASE | BUTTON_EVENT_SHORT |
                BUTTON_EVENT_LONG | BUTTON_EVENT_REPEAT) <= UINT16_MAX, "Key event width");

typedef struct {
    uint32_t scan_count, max_scan_interval_ms, scan_deadline_miss;
    uint32_t event_generated, event_enqueued, repeat_dropped, critical_dropped;
    uint32_t queue_high_watermark, key_stack_min_words, sync_enqueued;
    uint32_t event_consumed, max_event_latency_ms, sync_consumed, app_pressed_mask;
    uint32_t app_stack_min_words, start_failed, max_device_step_ms;
    size_t heap_free_bytes, heap_min_bytes;
} KeyDiagnostics;

/* Halt the target to inspect. Each field has a single writer. */
extern volatile KeyDiagnostics key_diag;

static inline bool KeyEvent_IsRepeat(ButtonEvent_t bits)
{
    return bits == BUTTON_EVENT_REPEAT;
}

/* Start once from defaultTask after GPIO and logging. Single consumer only. */
bool KeyInput_Start(void);
bool KeyInput_Receive(KeyEvent_t *event, uint32_t timeout_ticks);

#endif
