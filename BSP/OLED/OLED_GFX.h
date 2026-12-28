#ifndef OLED_GFX_H
#define OLED_GFX_H
#include "OLED_Pixels.h"
#include <stddef.h>

#define OLED_WHITE 1U
#define OLED_BLACK 0U

/* 左上角为原点，w/h 表示像素数。线段包含两端点。图元只写显存。 */
void OLED_DrawHLine(int16_t x, int16_t y, int16_t w, uint8_t c);
void OLED_DrawVLine(int16_t x, int16_t y, int16_t h, uint8_t c);
void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c);
void OLED_DrawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                       int16_t x2, int16_t y2, uint8_t c);
void OLED_FillRectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c);
void OLED_DrawRectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c);
void OLED_DrawCircle(int16_t x, int16_t y, int16_t radius, uint8_t c);
void OLED_FillCircle(int16_t x, int16_t y, int16_t radius, uint8_t c);
/* SH1106 页格式。数据位为 1 才绘制。length 不足或几何无效时返回 false。 */
bool OLED_DrawBitmap(int16_t x, int16_t y, int16_t w, int16_t h,
                     const uint8_t *data, size_t length, uint8_t color);
void OLED_DrawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h,
                        int16_t radius, uint8_t c);
void OLED_FillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h,
                        int16_t radius, uint8_t c);

#endif
