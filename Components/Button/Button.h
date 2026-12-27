#ifndef WATCH_BUTTON_H
#define WATCH_BUTTON_H

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t ButtonEvent_t;
enum {
    BUTTON_EVENT_NONE    = 0U,
    BUTTON_EVENT_PRESS   = 1U << 0,
    BUTTON_EVENT_RELEASE = 1U << 1,
    BUTTON_EVENT_SHORT   = 1U << 2,
    BUTTON_EVENT_LONG    = 1U << 3,
    BUTTON_EVENT_REPEAT  = 1U << 4
};

typedef enum {
    BUTTON_IDLE,
    BUTTON_PRESS_DEBOUNCE,
    BUTTON_PRESSED,
    BUTTON_LONG_PRESSED,
    BUTTON_RELEASE_DEBOUNCE
} ButtonState_t;

typedef struct {
    uint16_t press_debounce_ms;
    uint16_t release_debounce_ms;
    uint16_t long_press_ms;
    uint16_t repeat_period_ms;
    bool repeat_enabled;
} ButtonConfig_t;

#define BUTTON_CONFIG_DEFAULT(repeat) {20U, 20U, 800U, 150U, (repeat)}

/* 每键一个对象。内部字段由组件维护，调用方无需直接访问。 */
typedef struct {
    const ButtonConfig_t *config;
    uint32_t edge_ms;
    uint32_t anchor_ms; /* 确认按下时间，长按后复用为最近一次触发时间 */
    uint8_t state;
    bool long_sent;
} Button_t;

/* 配置在对象使用期间必须保持有效且不变。失败时非空对象失效。 */
bool Button_Init(Button_t *button, const ButtonConfig_t *config);

/* true 表示按下。传入单调递增、允许回绕的毫秒数，返回本次事件组合。 */
ButtonEvent_t Button_Update(Button_t *button, bool pressed, uint32_t now_ms);

#endif
