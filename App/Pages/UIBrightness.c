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

void UIBrightness_MoveBar(Motion *motion, uint8_t from, uint8_t to, uint32_t now)
{
    int32_t start = Motion_IsActive(motion) ? Motion_Update(motion, now) : 16 * from;
    Motion_Start(motion, start, 16 * to, now, 120, MOTION_EASE_OUT_CUBIC, 0);
}

void UIBrightness_DrawBar(uint16_t bar)
{
    UI_DrawProgressBar(7, 44, 114, 9, 0, 1600, bar);
}

void UIBrightness_Roll(uint8_t from, uint8_t to, uint32_t age)
{
    OLED_FillRectangle(48, 16, 54, 21, OLED_BLACK);
    if (age >= 120 || from == to) {
        UI_DrawBrightnessDigits(to, 16);
    } else {
        int travel = (int)(age * 21 / 120);
        int direction = to > from ? -1 : 1;
        UI_DrawBrightnessDigits(from, (int16_t)(16 + direction * travel));
        UI_DrawBrightnessDigits(to, (int16_t)(16 + direction * (travel - 21)));
    }
}

void UIBrightness_DrawFrame(uint8_t percent, bool applied, uint16_t bar)
{
    if (percent < 5) percent = 5;
    if (percent > 100) percent = 100;
    OLED_Clear();
    OLED_DrawString(34, 2, "BRIGHTNESS", OLED_WHITE);
    draw_sun(percent);
    UI_DrawLargeNumber(percent, true, 120, 16);
    UIBrightness_DrawBar(bar);
    OLED_DrawString(applied ? 7 : 31, 56,
                    applied ? "OK Save  Hold Back" : "Applying...", OLED_WHITE);
}

void UIBrightness_Draw(uint8_t percent, bool applied)
{
    UIBrightness_DrawFrame(percent, applied, (uint16_t)(16 * (percent < 5 ? 5 : percent)));
}
