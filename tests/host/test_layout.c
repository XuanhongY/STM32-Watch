#include "KeyInput.h"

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
