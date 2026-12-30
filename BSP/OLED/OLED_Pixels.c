#include "OLED_PixelStore.h"
#include <string.h>

/* One byte per column in each 8-row SH1106 page. */
OLED_PixelStore oled_pixel_store;
static int16_t viewport_x;

void OLED_SetViewportX(int16_t offset)
{
    viewport_x = offset;
}

static int16_t visible_columns(int16_t *left, int16_t *source)
{
    if (viewport_x <= -(int)OLED_WIDTH || viewport_x >= (int)OLED_WIDTH) return 0;
    *left = viewport_x > 0 ? viewport_x : 0;
    *source = viewport_x < 0 ? (int16_t)-viewport_x : 0;
    return (int16_t)((int)OLED_WIDTH - *left - *source);
}

static void fill_viewport(int value)
{
    if (!viewport_x) {
        memset(oled_pixel_store.pages, value, sizeof oled_pixel_store.pages);
        return;
    }
    int16_t left, source;
    int16_t width = visible_columns(&left, &source);
    if (width > 0)
        for (unsigned page = 0; page < OLED_PAGE_NUM; ++page)
            memset(&oled_pixel_store.pages[page][left], value, (size_t)width);
}

void OLED_Clear(void) { fill_viewport(0); }
void OLED_Fill(void) { fill_viewport(0xFF); }

void OLED_ShiftHorizontal(int16_t distance)
{
    if (!distance) return;
    int n = distance > 0 ? distance : -(int)distance;
    if (n >= (int)OLED_WIDTH) {
        memset(oled_pixel_store.pages, 0, sizeof oled_pixel_store.pages);
        return;
    }
    for (unsigned page = 0; page < OLED_PAGE_NUM; ++page) {
        uint8_t *row = oled_pixel_store.pages[page];
        if (distance > 0) {
            memmove(row + n, row, OLED_WIDTH - (unsigned)n);
            memset(row, 0, (size_t)n);
        } else {
            memmove(row, row + n, OLED_WIDTH - (unsigned)n);
            memset(row + OLED_WIDTH - (unsigned)n, 0, (size_t)n);
        }
    }
}

bool OLED_SetPage(uint8_t page, const uint8_t data[OLED_WIDTH])
{
    if (page >= OLED_PAGE_NUM || !data) return false;
    int16_t left, source;
    int16_t width = visible_columns(&left, &source);
    if (width > 0)
        memcpy(&oled_pixel_store.pages[page][left], data + source, (size_t)width);
    return true;
}

void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t color)
{
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
        return;

    unsigned column = (unsigned)((int)x + viewport_x);
    if (column >= OLED_WIDTH) return;
    uint8_t *pixel = &oled_pixel_store.pages[y / 8U][column];
    uint8_t mask = (uint8_t)(1U << (y % 8U));
    if (color)
        *pixel |= mask;
    else
        *pixel &= (uint8_t)~mask;
}

void OLED_InvertArea(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (w <= 0 || h <= 0) return;
    int32_t left = x < 0 ? 0 : x;
    int32_t right = (int32_t)x + w;
    if (right > (int32_t)OLED_WIDTH) right = OLED_WIDTH;
    left += viewport_x;
    right += viewport_x;
    if (left < 0) left = 0;
    if (right > (int32_t)OLED_WIDTH) right = OLED_WIDTH;
    for (int32_t row = y < 0 ? 0 : y; row < y + h && row < (int32_t)OLED_HEIGHT; ++row)
    {
        uint8_t mask = (uint8_t)(1U << (row % 8));
        for (int32_t col = left; col < right; ++col)
            oled_pixel_store.pages[row / 8][col] ^= mask;
    }
}

bool OLED_GetPixel(int16_t x, int16_t y)
{
    if (x < 0 || y < 0 || x >= (int)OLED_WIDTH || y >= (int)OLED_HEIGHT)
        return false;
    unsigned column = (unsigned)((int)x + viewport_x);
    return column < OLED_WIDTH && (oled_pixel_store.pages[y / 8][column] & (1U << (y % 8))) != 0;
}
