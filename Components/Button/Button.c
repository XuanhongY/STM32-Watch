#include "Button.h"

bool Button_Init(Button_t *button, const ButtonConfig_t *config)
{
    if (!button) return false;
    *button = (Button_t){0};
    if (!config || !config->press_debounce_ms || !config->release_debounce_ms ||
        !config->long_press_ms || (config->repeat_enabled && !config->repeat_period_ms))
        return false;
    button->config = config;
    return true;
}

static uint32_t elapsed(uint32_t now, uint32_t start)
{
    return (uint32_t)(now - start);
}

/* 释放确认后，用候选起点分类，不把释放消抖计入按住时间。 */
static ButtonEvent_t finish_release(Button_t *button)
{
    button->state = BUTTON_IDLE;
    if (button->long_sent) return BUTTON_EVENT_RELEASE;
    uint32_t held = elapsed(button->edge_ms, button->anchor_ms);
    return BUTTON_EVENT_RELEASE | (held >= button->config->long_press_ms
                                   ? BUTTON_EVENT_LONG : BUTTON_EVENT_SHORT);
}

/* 只处理当前采样，迟到时从本次触发重新计时，不补发历史事件。 */
static ButtonEvent_t update_hold(Button_t *button, uint32_t now_ms)
{
    const ButtonConfig_t *cfg = button->config;
    uint32_t age = elapsed(now_ms, button->anchor_ms);
    if (button->state == BUTTON_PRESSED) {
        if (age < cfg->long_press_ms) return BUTTON_EVENT_NONE;
        button->state = BUTTON_LONG_PRESSED;
        button->long_sent = true;
        button->anchor_ms = now_ms;
        return BUTTON_EVENT_LONG;
    }
    if (!cfg->repeat_enabled || age < cfg->repeat_period_ms) return BUTTON_EVENT_NONE;
    button->anchor_ms = now_ms;
    return BUTTON_EVENT_REPEAT;
}

ButtonEvent_t Button_Update(Button_t *button, bool pressed, uint32_t now_ms)
{
    if (!button || !button->config) return BUTTON_EVENT_NONE;
    const ButtonConfig_t *cfg = button->config;
    switch (button->state) {
    case BUTTON_IDLE:
        if (pressed) {
            button->edge_ms = now_ms;
            button->state = BUTTON_PRESS_DEBOUNCE;
        }
        return BUTTON_EVENT_NONE;
    case BUTTON_PRESS_DEBOUNCE:
        if (!pressed) {
            button->state = BUTTON_IDLE;
        } else if (elapsed(now_ms, button->edge_ms) >= cfg->press_debounce_ms) {
            button->state = BUTTON_PRESSED;
            button->anchor_ms = now_ms;
            button->long_sent = false;
            return BUTTON_EVENT_PRESS;
        }
        return BUTTON_EVENT_NONE;
    case BUTTON_RELEASE_DEBOUNCE:
        if (!pressed) {
            if (elapsed(now_ms, button->edge_ms) < cfg->release_debounce_ms)
                return BUTTON_EVENT_NONE;
            return finish_release(button);
        }
        /* 候选释放被打断，恢复原状态，并立即检查是否跨过阈值。 */
        button->state = button->long_sent ? BUTTON_LONG_PRESSED : BUTTON_PRESSED;
        return update_hold(button, now_ms);
    case BUTTON_PRESSED:
    case BUTTON_LONG_PRESSED:
        if (!pressed) {
            button->edge_ms = now_ms;
            button->state = BUTTON_RELEASE_DEBOUNCE;
            return BUTTON_EVENT_NONE;
        }
        return update_hold(button, now_ms);
    default:
        button->state = BUTTON_IDLE;
        return BUTTON_EVENT_NONE;
    }
}
