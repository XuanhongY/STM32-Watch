#include "OLED_PixelStore.h"
#include <string.h>

/* One byte per column in each 8-row SH1106 page. */
OLED_PixelStore oled_pixel_store;

void OLED_Clear(void)
{
    memset(oled_pixel_store.pages, 0, sizeof oled_pixel_store.pages);
}

void OLED_Fill(void)
{
    memset(oled_pixel_store.pages, 0xFF, sizeof oled_pixel_store.pages);
}

bool OLED_SetPage(uint8_t page, const uint8_t data[OLED_WIDTH])
{
    if (page >= OLED_PAGE_NUM || !data) return false;
    memcpy(oled_pixel_store.pages[page], data, OLED_WIDTH);
    return true;
}

void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t color)
{
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
        return;

    uint8_t *pixel = &oled_pixel_store.pages[y / 8U][x];
    uint8_t mask = (uint8_t)(1U << (y % 8U));
    if (color)
        *pixel |= mask;
    else
        *pixel &= (uint8_t)~mask;
}

void OLED_InvertArea(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (w <= 0 || h <= 0) return;
    for (int32_t row = y < 0 ? 0 : y; row < y + h && row < (int32_t)OLED_HEIGHT; ++row)
    {
        uint8_t mask = (uint8_t)(1U << (row % 8));
        for (int32_t col = x < 0 ? 0 : x; col < x + w && col < (int32_t)OLED_WIDTH; ++col)
            oled_pixel_store.pages[row / 8][col] ^= mask;
    }
}

bool OLED_GetPixel(int16_t x, int16_t y)
{
    if (x < 0 || y < 0 || x >= (int)OLED_WIDTH || y >= (int)OLED_HEIGHT)
        return false;
    return (oled_pixel_store.pages[y / 8][x] & (1U << (y % 8))) != 0;
}
