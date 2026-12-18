#ifndef OLED_GFX_H
#define OLED_GFX_H
#include "OLED.h"

#define OLED_WHITE 1U
#define OLED_BLACK 0U

/* 坐标从左上角开始，w/h 表示像素数。绘制后统一调用 OLED_Update()。 */
void OLED_DrawHLine(int16_t x, int16_t y, int16_t w, uint8_t c);
void OLED_DrawVLine(int16_t x, int16_t y, int16_t h, uint8_t c);
void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c);
void OLED_DrawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                       int16_t x2, int16_t y2, uint8_t c);
void OLED_FillRectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c);
void OLED_DrawRectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c);
void OLED_DrawCircle(int16_t x, int16_t y, int16_t radius, uint8_t c);
void OLED_FillCircle(int16_t x, int16_t y, int16_t radius, uint8_t c);
void OLED_DrawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h,
                        int16_t radius, uint8_t c);
void OLED_FillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h,
                        int16_t radius, uint8_t c);

/* 可选功能：需配套 OLED.c 的显存反色实现。 */
void OLED_InvertArea(int16_t x, int16_t y, int16_t w, int16_t h);

#endif
