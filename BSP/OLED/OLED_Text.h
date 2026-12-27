#ifndef OLED_TEXT_H
#define OLED_TEXT_H

#include "OLED_GFX.h"

#define OLED_CHAR_WIDTH  6
#define OLED_CHAR_HEIGHT 8

/* 左上角像素坐标，前景色 c，背景取反。仅写显存，统一调用 OLED_Update()。
 * 单行显示可打印 ASCII，其他字节用 ? 替代，超出屏幕的部分裁剪。 */
void OLED_DrawChar(int16_t x, int16_t y, char ch, uint8_t c);
void OLED_DrawString(int16_t x, int16_t y, const char *str, uint8_t c);

/* 无符号十进制，左侧补零至 min_digits 位（最多 10 位），不截断有效数字。 */
void OLED_DrawUInt(int16_t x, int16_t y, uint32_t value, uint8_t min_digits, uint8_t c);

#endif
