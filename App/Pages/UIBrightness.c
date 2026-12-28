#include "UIBrightness.h"
#include "OLED_Text.h"
#include "UIWidgets.h"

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
    UI_DrawLargeNumber(percent, true, 120, 16);
    UI_DrawProgressBar(7, 44, 114, 9, 0, 100, percent);
    OLED_DrawString(applied ? 7 : 31, 56,
                    applied ? "OK Save  Hold Back" : "Applying...", OLED_WHITE);
}
