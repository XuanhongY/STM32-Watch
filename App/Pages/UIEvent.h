#ifndef WATCH_UI_EVENT_H
#define WATCH_UI_EVENT_H

#include "KeyInput.h"

typedef enum {
    UI_EVENT_NONE, UI_EVENT_PREV, UI_EVENT_NEXT, UI_EVENT_CONFIRM, UI_EVENT_BACK,
    UI_EVENT_PREV_REPEAT, UI_EVENT_NEXT_REPEAT
} UIEvent;

typedef struct {
    uint32_t timestamp;
    uint8_t held;
    bool transitioned;
} UIEventGate;

/* Zero-initialize once. Filter every FIFO entry, including SYNC, before mapping.
 * Call OnTransition only after a successful page change. */
bool UIEvent_Accept(UIEventGate *gate, const KeyEvent_t *key);
void UIEvent_OnTransition(UIEventGate *gate, const KeyEvent_t *key);
UIEvent UIEvent_Map(const KeyEvent_t *key);

#endif
