#include "UIEvent.h"
#include "BSP_Key.h"

UIEvent UIEvent_Map(const KeyEvent_t *key)
{
    if (!key || key->key_id >= KEY_ID_COUNT) return UI_EVENT_NONE;
    uint16_t bits = key->events;
    if (key->key_id == KEY_ID_OK) {
        if (bits & BUTTON_EVENT_LONG) return UI_EVENT_BACK;
        if (bits & BUTTON_EVENT_SHORT) return UI_EVENT_CONFIRM;
        return UI_EVENT_NONE;
    }
    bool up = key->key_id == KEY_ID_UP;
    if (bits & BUTTON_EVENT_RELEASE) return UI_EVENT_NONE;
    if (bits & BUTTON_EVENT_PRESS) return up ? UI_EVENT_PREV : UI_EVENT_NEXT;
    if (bits & BUTTON_EVENT_REPEAT) return up ? UI_EVENT_PREV_REPEAT : UI_EVENT_NEXT_REPEAT;
    return UI_EVENT_NONE;
}

void UIEvent_OnTransition(UIEventGate *gate, const KeyEvent_t *key)
{
    if (gate && key) *gate = (UIEventGate){key->timestamp_ms, key->pressed_mask, true};
}

bool UIEvent_Accept(UIEventGate *gate, const KeyEvent_t *key)
{
    if (!gate || !key) return false;
    /* A release can carry SHORT or LONG. Filter against the pre-release mask. */
    uint8_t previous = gate->held;
    gate->held &= key->pressed_mask;
    if (gate->transitioned && key->timestamp_ms == gate->timestamp) {
        /* Later messages in this scan can introduce another held key. */
        gate->held = key->pressed_mask;
        return false;
    }
    gate->transitioned = false;
    return key->events && key->key_id < KEY_ID_COUNT && !(previous & (1U << key->key_id));
}
