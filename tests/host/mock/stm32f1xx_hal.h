#ifndef TEST_GPIO_HAL_H
#define TEST_GPIO_HAL_H

#include <stdint.h>
typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
uint32_t HAL_GetTick(void);

typedef struct {
    uint16_t idr;
    uint32_t inputs;
    int clock;
} GPIO_TypeDef;
extern GPIO_TypeDef port_a, port_b;
#define GPIOA (&port_a)
#define GPIOB (&port_b)
#define GPIO_PIN_0  0x0001U
#define GPIO_PIN_7  0x0080U
#define GPIO_PIN_10 0x0400U
#define __HAL_RCC_GPIOA_CLK_ENABLE() (port_a.clock = 1)
#define __HAL_RCC_GPIOB_CLK_ENABLE() (port_b.clock = 1)
#define __HAL_RCC_GPIOD_CLK_ENABLE() ((void)0)

typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
typedef struct { uint32_t Pin, Mode, Pull; } GPIO_InitTypeDef;
#define GPIO_MODE_INPUT 0U
#define GPIO_NOPULL 0U
#define GPIO_PULLUP 1U

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);

#endif
