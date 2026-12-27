#include "BSP_Key.h"
#include "gpio.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

GPIO_TypeDef port_a, port_b;
static GPIO_TypeDef *last_port;
static uint16_t last_pin;
static unsigned reads;
static int cs_high;

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState value)
{
    cs_high = port == GPIOB && port->clock && pin == GPIO_PIN_12 && value == GPIO_PIN_SET;
}

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init)
{
    if (port->clock && init->Mode == GPIO_MODE_INPUT && init->Pull == GPIO_PULLUP)
        port->inputs |= init->Pin;
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin)
{
    ++reads;
    last_port = port;
    last_pin = pin;
    return (port->idr & pin) ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

int main(int argc, char **argv)
{
    static const struct {
        KeyId_t id;
        GPIO_TypeDef *port;
        uint16_t pin;
    } keys[] = {
        {KEY_ID_UP, GPIOB, GPIO_PIN_10},
        {KEY_ID_DOWN, GPIOB, GPIO_PIN_0},
        {KEY_ID_OK, GPIOA, GPIO_PIN_7}
    };
    CHECK(argc == 2);
    int test = atoi(argv[1]);
    if (test >= 1 && test <= 6) {
        int i = (test - 1) / 2;
        bool low = test % 2 != 0;
        port_a.idr = port_b.idr = low ? UINT16_MAX : 0U;
        keys[i].port->idr ^= keys[i].pin;
        CHECK(BSP_Key_Read(keys[i].id) == low);
        CHECK(reads == 1);
        return 0;
    }
    switch (test) {
    case 7:
        CHECK(!BSP_Key_Read(KEY_ID_COUNT));
        CHECK(!BSP_Key_Read((KeyId_t)-1));
        CHECK(!BSP_Key_Read((KeyId_t)42));
        break;
    case 8:
        for (unsigned mask = 0; mask < 8; ++mask) {
            port_a.idr = port_b.idr = UINT16_MAX;
            for (unsigned i = 0; i < 3; ++i)
                if (mask & (1U << i)) keys[i].port->idr ^= keys[i].pin;
            for (unsigned i = 0; i < 3; ++i)
                CHECK(BSP_Key_Read(keys[i].id) == ((mask & (1U << i)) != 0));
        }
        break;
    case 9:
        for (unsigned i = 0; i < 3; ++i) {
            (void)BSP_Key_Read(keys[i].id);
            CHECK(reads == i + 1 && last_port == keys[i].port && last_pin == keys[i].pin);
        }
        break;
    case 10:
        (void)BSP_Key_Read((KeyId_t)-1);
        (void)BSP_Key_Read(KEY_ID_COUNT);
        (void)BSP_Key_Read((KeyId_t)42);
        CHECK(reads == 0);
        break;
    case 11:
        MX_GPIO_Init();
        CHECK(cs_high);
        CHECK(port_a.inputs == GPIO_PIN_7);
        CHECK(port_b.inputs == (GPIO_PIN_0 | GPIO_PIN_10));
        break;
    default:
        return 1;
    }
    return 0;
}
