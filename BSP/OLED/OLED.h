#ifndef OLED_H
#define OLED_H

#include "main.h"

#define OLED_ADDR           (0x3CU << 1)
#define OLED_WIDTH          128U
#define OLED_HEIGHT         64U
#define OLED_PAGE_NUM       (OLED_HEIGHT / 8U)
#define OLED_COLUMN_OFFSET  2U
#define OLED_CMD            0x00U
#define OLED_DATA           0x40U
#define OLED_TIMEOUT        100U

/* I2C1 初始化后调用。由同一任务管理显存和刷新。 */
HAL_StatusTypeDef OLED_Init(void);
HAL_StatusTypeDef OLED_Update(void);

/* 以下操作只改变软件显存，调用 OLED_Update() 后显示。 */
void OLED_Clear(void);
void OLED_Fill(void);
void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t color);

#endif
