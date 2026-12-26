#include "Button.h"
#include <stddef.h>

/* Phase 5 消息草案，仅验证布局。接入队列时改为包含实际的消息头文件。 */
typedef struct {
    uint32_t timestamp_ms;
    uint8_t key_id;
    uint8_t events;
    uint16_t sequence;
} KeyEvent_t;

_Static_assert(sizeof(KeyEvent_t) == 8 && offsetof(KeyEvent_t, key_id) == 4 &&
               offsetof(KeyEvent_t, events) == 5 && offsetof(KeyEvent_t, sequence) == 6,
               "Unexpected key message layout");
_Static_assert((BUTTON_EVENT_PRESS | BUTTON_EVENT_RELEASE | BUTTON_EVENT_SHORT |
                BUTTON_EVENT_LONG | BUTTON_EVENT_REPEAT) <= UINT8_MAX, "Event mask overflow");

#ifdef BUTTON_LAYOUT_PROBE
/* 仅编译为目标文件，用 nm -S 读取目标 ABI 下的 sizeof，不链接到固件。 */
unsigned char size_button[sizeof(Button_t)], size_config[sizeof(ButtonConfig_t)];
unsigned char size_state[sizeof(ButtonState_t)], size_event[sizeof(ButtonEvent_t)];
unsigned char size_message[sizeof(KeyEvent_t)], size_three[sizeof(Button_t[3])];
#else
#include <stdio.h>
int main(void)
{
    printf("Button_t=%zu ButtonConfig_t=%zu ButtonEvent_t=%zu ButtonState_t=%zu "
           "three=%zu KeyEvent_t=%zu\n", sizeof(Button_t), sizeof(ButtonConfig_t),
           sizeof(ButtonEvent_t), sizeof(ButtonState_t), sizeof(Button_t[3]), sizeof(KeyEvent_t));
    return 0;
}
#endif
