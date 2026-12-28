#include "OLED_GFX.h"

#define WIDTH  ((int32_t)OLED_WIDTH)
#define HEIGHT ((int32_t)OLED_HEIGHT)

/* 先裁剪再转为 uint8_t，防止负坐标回绕。 */
static void point(int32_t x, int32_t y, uint8_t c)
{
    if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT)
        OLED_DrawPixel((uint8_t)x, (uint8_t)y, c);
}

static void span(int32_t left, int32_t right, int32_t y, uint8_t c)
{
    if (y < 0 || y >= HEIGHT) return;
    if (left < 0) left = 0;
    if (right >= WIDTH) right = WIDTH - 1;
    for (; left <= right; ++left)
        OLED_DrawPixel((uint8_t)left, (uint8_t)y, c);
}

static void vertical(int32_t x, int32_t top, int32_t bottom, uint8_t c)
{
    if (x < 0 || x >= WIDTH) return;
    if (top < 0) top = 0;
    if (bottom >= HEIGHT) bottom = HEIGHT - 1;
    for (; top <= bottom; ++top)
        OLED_DrawPixel((uint8_t)x, (uint8_t)top, c);
}

void OLED_DrawHLine(int16_t x, int16_t y, int16_t w, uint8_t c)
{
    if (w > 0) span(x, x + w - 1, y, c);
}

void OLED_DrawVLine(int16_t x, int16_t y, int16_t h, uint8_t c)
{
    if (h > 0) vertical(x, y, y + h - 1, c);
}

/* Bresenham 整数直线，包含两个端点。 */
void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c)
{
    int32_t x = x0, y = y0;
    int32_t sx = x < x1 ? 1 : -1, sy = y < y1 ? 1 : -1;
    int32_t dx = (x1 - x) * sx, dy = (y - y1) * sy;
    int32_t err = dx + dy;
    for (;;)
    {
        point(x, y, c);
        if (x == x1 && y == y1) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

void OLED_DrawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                       int16_t x2, int16_t y2, uint8_t c)
{
    OLED_DrawLine(x0, y0, x1, y1, c);
    OLED_DrawLine(x1, y1, x2, y2, c);
    OLED_DrawLine(x2, y2, x0, y0, c);
}

void OLED_FillRectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c)
{
    if (w <= 0 || h <= 0) return;
    for (int32_t row = y < 0 ? 0 : y; row < y + h && row < HEIGHT; ++row)
        span(x, x + w - 1, row, c);
}

void OLED_DrawRectangle(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c)
{
    if (w <= 0 || h <= 0) return;
    span(x, x + w - 1, y, c);
    span(x, x + w - 1, y + h - 1, c);
    vertical(x, y, y + h - 1, c);
    vertical(x + w - 1, y, y + h - 1, c);
}

/* 圆和圆角矩形共用中点算法。圆的四个圆心重合。 */
static void row_pair(int32_t l, int32_t r, int32_t top, int32_t bottom,
                     uint8_t c, int fill)
{
    if (fill)
    {
        span(l, r, top, c);
        span(l, r, bottom, c);
    }
    else
    {
        point(l, top, c);
        point(r, top, c);
        point(l, bottom, c);
        point(r, bottom, c);
    }
}

static void arcs(int32_t l, int32_t r, int32_t t, int32_t b,
                 int32_t radius, uint8_t c, int fill)
{
    int32_t x = radius, y = 0, d = 1 - radius;
    while (x >= y)
    {
        row_pair(l - x, r + x, t - y, b + y, c, fill);
        row_pair(l - y, r + y, t - x, b + x, c, fill);
        ++y;
        if (d < 0) d += 2 * y + 1;
        else
        {
            --x;
            d += 2 * (y - x) + 1;
        }
    }
}

void OLED_DrawCircle(int16_t x, int16_t y, int16_t radius, uint8_t c)
{
    if (radius >= 0) arcs(x, x, y, y, radius, c, 0);
}

void OLED_FillCircle(int16_t x, int16_t y, int16_t radius, uint8_t c)
{
    if (radius >= 0) arcs(x, x, y, y, radius, c, 1);
}

static void rounded(int16_t x, int16_t y, int16_t w, int16_t h,
                    int16_t radius, uint8_t c, int fill)
{
    if (w <= 0 || h <= 0 || radius < 0) return;
    int32_t limit = ((w < h ? w : h) - 1) / 2;
    int32_t k = radius > limit ? limit : radius;
    int32_t l = x + k, r = x + w - 1 - k;
    int32_t t = y + k, b = y + h - 1 - k;
    if (fill)
    {
        for (int32_t row = t < 0 ? 0 : t; row <= b && row < HEIGHT; ++row)
            span(x, x + w - 1, row, c);
    }
    else
    {
        span(l, r, y, c);
        span(l, r, y + h - 1, c);
        vertical(x, t, b, c);
        vertical(x + w - 1, t, b, c);
    }
    arcs(l, r, t, b, k, c, fill);
}

void OLED_DrawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h,
                        int16_t radius, uint8_t c)
{
    rounded(x, y, w, h, radius, c, 0);
}

void OLED_FillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h,
                        int16_t radius, uint8_t c)
{
    rounded(x, y, w, h, radius, c, 1);
}

bool OLED_DrawBitmap(int16_t x, int16_t y, int16_t w, int16_t h,
                     const uint8_t *data, size_t length, uint8_t color)
{
    if (!data || w <= 0 || h <= 0) return false;
    if (length < (size_t)w * (size_t)((h + 7) / 8)) return false;

    int32_t right = (int32_t)x + w;
    int32_t bottom = (int32_t)y + h;
    if (right > WIDTH) right = WIDTH;
    if (bottom > HEIGHT) bottom = HEIGHT;
    int32_t left = x < 0 ? 0 : x;
    for (int32_t row = y < 0 ? 0 : y; row < bottom; ++row) {
        int32_t src_y = row - y;
        uint8_t mask = (uint8_t)(1U << (src_y % 8));
        size_t offset = (size_t)(src_y / 8) * (size_t)w;
        for (int32_t col = left; col < right; ++col)
            if (data[offset + (size_t)(col - x)] & mask)
                OLED_DrawPixel((uint8_t)col, (uint8_t)row, color);
    }
    return true;
}
