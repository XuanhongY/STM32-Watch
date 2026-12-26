#include "BSP_Key.h"
#include "main.h"

bool BSP_Key_Read(KeyId_t id)
{
    switch (id) {
    case KEY_ID_UP:
        return HAL_GPIO_ReadPin(KEY_UP_GPIO_Port, KEY_UP_Pin) == GPIO_PIN_RESET;
    case KEY_ID_DOWN:
        return HAL_GPIO_ReadPin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin) == GPIO_PIN_RESET;
    case KEY_ID_OK:
        return HAL_GPIO_ReadPin(KEY_OK_GPIO_Port, KEY_OK_Pin) == GPIO_PIN_RESET;
    default:
        return false;
    }
}
