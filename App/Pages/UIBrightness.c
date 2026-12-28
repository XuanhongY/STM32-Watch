#include "UIBrightness.h"
#include "OLED_Text.h"
#include "UIWidgets.h"

/* Five columns per glyph, with bit zero at the top. Last entry is %. */
static const uint8_t glyphs[][5] = {
    {0x3e, 0x7f, 0x41, 0x7f, 0x3e},
    {0x00, 0x42, 0x7f, 0x40, 0x00},
    {0x62, 0x51, 0x49, 0x49, 0x46},
    {0x41, 0x49, 0x49, 0x49, 0x36},
    {0x18, 0x14, 0x12, 0x7f, 0x10},
    {0x4f, 0x49, 0x49, 0x49, 0x31},
    {0x3e, 0x49, 0x49, 0x49, 0x30},
    {0x01, 0x71, 0x09, 0x05, 0x03},
    {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x06, 0x49, 0x49, 0x49, 0x3e},
    {0x63, 0x13, 0x08, 0x64, 0x63},
};

static void draw_percent(uint8_t percent)
{
    enum { SCALE = 3, PITCH = 18, RIGHT = 120, TOP = 16 };
    uint8_t digits[4];
    unsigned count = 0;
    if (percent == 100) digits[count++] = 1;
    if (percent >= 10) digits[count++] = (uint8_t)(percent / 10U % 10U);
    digits[count++] = percent % 10U;
    digits[count++] = 10;
    int x = RIGHT - (int)count * PITCH + SCALE;
    for (unsigned i = 0; i < count; ++i, x += PITCH) {
        for (int col = 0; col < 5; ++col) {
            uint8_t bits = glyphs[digits[i]][col];
            for (int row = 0; row < 7; ++row)
                if (bits & (1U << row))
                    OLED_FillRectangle((int16_t)(x + col * SCALE), (int16_t)(TOP + row * SCALE),
                                       SCALE, SCALE, OLED_WHITE);
        }
    }
}

static void draw_sun(uint8_t percent)
{
    enum { X = 26, Y = 26 };
    int16_t radius = percent <= 25 ? 5 : (percent <= 60 ? 6 : 8);
    int16_t ray = (int16_t)(radius + 3);
    int16_t length = percent <= 25 ? 2 : (percent <= 60 ? 3 : 5);
    if (percent <= 25) OLED_DrawCircle(X, Y, radius, OLED_WHITE);
    else OLED_FillCircle(X, Y, radius, OLED_WHITE);
    OLED_DrawHLine((int16_t)(X - ray - length + 1), Y, length, OLED_WHITE);
    OLED_DrawHLine((int16_t)(X + ray), Y, length, OLED_WHITE);
    OLED_DrawVLine(X, (int16_t)(Y - ray - length + 1), length, OLED_WHITE);
    OLED_DrawVLine(X, (int16_t)(Y + ray), length, OLED_WHITE);
    if (percent > 25) {
        int diagonal = radius - 1;
        int outer = diagonal + length - 1;
        for (int dy = -1; dy <= 1; dy += 2)
            for (int dx = -1; dx <= 1; dx += 2)
                OLED_DrawLine((int16_t)(X + dx * diagonal), (int16_t)(Y + dy * diagonal),
                              (int16_t)(X + dx * outer), (int16_t)(Y + dy * outer), OLED_WHITE);
    }
}

void UIBrightness_Draw(uint8_t percent, bool applied)
{
    if (percent < 5) percent = 5;
    if (percent > 100) percent = 100;
    OLED_Clear();
    OLED_DrawString(34, 2, "BRIGHTNESS", OLED_WHITE);
    draw_sun(percent);
    draw_percent(percent);
    UI_DrawProgressBar(7, 44, 114, 9, 0, 100, percent);
    OLED_DrawString(applied ? 7 : 31, 56,
                    applied ? "OK Save  Hold Back" : "Applying...", OLED_WHITE);
}
