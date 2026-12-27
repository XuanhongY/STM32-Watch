#ifndef OLED_H
#define OLED_H

#include "main.h"
#include <stdbool.h>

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
/* 像素矩形，自动裁剪。空区域返回 HAL_OK。纵向按相交的 8 行页同步。 */
HAL_StatusTypeDef OLED_UpdateArea(int16_t x, int16_t y, int16_t w, int16_t h);

/* 立即发送控制命令，不修改软件显存。关屏不切断供电。 */
HAL_StatusTypeDef OLED_DisplayOn(void);
HAL_StatusTypeDef OLED_DisplayOff(void);
HAL_StatusTypeDef OLED_SetContrast(uint8_t contrast); /* 0..255，初始值 128 */
HAL_StatusTypeDef OLED_SetInvert(uint8_t enable);     /* 0 正常，非零全屏反色 */

/* 以下操作只改变软件显存，调用 OLED_Update() 后显示。 */
void OLED_Clear(void);
void OLED_Fill(void);
void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t color);
/* Exactly OLED_WIDTH bytes in native SH1106 page order. */
bool OLED_SetPage(uint8_t page, const uint8_t data[OLED_WIDTH]);

#endif
