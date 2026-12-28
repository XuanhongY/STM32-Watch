#ifndef WATCH_TEST_I2C_H
#define WATCH_TEST_I2C_H

#include "stm32f1xx_hal.h"

typedef struct { unsigned unused; } I2C_HandleTypeDef;
#define I2C_MEMADD_SIZE_8BIT 1U
extern I2C_HandleTypeDef hi2c1;

HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *bus, uint16_t addr, uint16_t control,
                                    uint16_t address_size, const uint8_t *bytes, uint16_t length,
                                    uint32_t timeout);
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *bus, uint16_t addr, uint32_t trials,
                                       uint32_t timeout);

#endif
