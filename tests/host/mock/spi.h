#ifndef TEST_SPI_H
#define TEST_SPI_H
#include "main.h"
typedef struct { unsigned instance; } SPI_HandleTypeDef;
extern SPI_HandleTypeDef hspi2;
uint32_t __get_IPSR(void);
HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *, const uint8_t *, uint8_t *, uint16_t, uint32_t);
#endif
