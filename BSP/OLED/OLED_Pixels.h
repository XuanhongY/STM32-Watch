#ifndef WATCH_OLED_PIXELS_H
#define WATCH_OLED_PIXELS_H

#include <stdbool.h>
#include <stdint.h>

#define OLED_WIDTH 128U
#define OLED_HEIGHT 64U
#define OLED_PAGE_NUM (OLED_HEIGHT / 8U)

void OLED_Clear(void);
void OLED_Fill(void);
void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t color);
/* 越界返回 false。 */
bool OLED_GetPixel(int16_t x, int16_t y);
/* 复制恰好 OLED_WIDTH B 的原生页数据。 */
bool OLED_SetPage(uint8_t page, const uint8_t data[OLED_WIDTH]);
void OLED_InvertArea(int16_t x, int16_t y, int16_t w, int16_t h);
/* Pixels remain in page-local coordinates. Zero restores the full viewport. */
void OLED_SetViewportX(int16_t offset);
/* Move the physical framebuffer and clear the newly exposed columns. */
void OLED_ShiftHorizontal(int16_t distance);

#endif
