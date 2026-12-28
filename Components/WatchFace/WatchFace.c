#include "WatchFace.h"
#include "OLED.h"
#include "OLED_Text.h"

#define SECOND_X 108
#define SECOND_Y 44

/* 一圈 60 格，用四分之一正弦表计算指针终点。 */
static int offset(unsigned tick, int radius)
{
    static const uint8_t sine[] = {
        0, 10, 21, 31, 41, 50, 59, 67, 74, 81, 87, 91, 95, 98, 99, 100
    };
    tick %= 60;
    unsigned i = tick % 30;
    int distance = (radius * sine[i <= 15 ? i : 30 - i] + 50) / 100;
    return tick < 30 ? distance : -distance;
}

static void hand(unsigned tick, int radius)
{
    OLED_DrawLine(32, 32, (int16_t)(32 + offset(tick, radius)),
                  (int16_t)(32 - offset(tick + 15, radius)), OLED_WHITE);
}

void WatchFace_Draw(const WatchDateTime *t)
{
    if (!t) return;
    OLED_Clear();
    OLED_DrawRoundRect(0, 0, 128, 64, 6, OLED_WHITE);
    OLED_DrawCircle(32, 32, 24, OLED_WHITE);
    for (unsigned i = 0; i < 60; i += 5)
        OLED_DrawPixel((uint8_t)(32 + offset(i, 21)),
                       (uint8_t)(32 - offset(i + 15, 21)), OLED_WHITE);
    hand((t->hour % 12) * 5 + t->minute / 12, 13);
    hand(t->minute, 19);
    OLED_FillCircle(32, 32, 2, OLED_WHITE);
    OLED_DrawVLine(64, 8, 48, OLED_WHITE);

    OLED_DrawUInt(84, 10, t->year, 4, OLED_WHITE);
    OLED_DrawUInt(81, 22, t->month, 2, OLED_WHITE);
    OLED_DrawChar(93, 22, '-', OLED_WHITE);
    OLED_DrawUInt(99, 22, t->day, 2, OLED_WHITE);
    OLED_DrawHLine(73, 35, 46, OLED_WHITE);
    OLED_DrawUInt(72, 44, t->hour, 2, OLED_WHITE);
    OLED_DrawChar(84, 44, ':', OLED_WHITE);
    OLED_DrawUInt(90, 44, t->minute, 2, OLED_WHITE);
    OLED_DrawChar(102, 44, ':', OLED_WHITE);
    OLED_DrawUInt(SECOND_X, SECOND_Y, t->second, 2, OLED_WHITE);
}

HAL_StatusTypeDef WatchFace_Update(const WatchDateTime *now, const WatchDateTime *previous)
{
    if (!now) return HAL_ERROR;
    if (!previous || now->minute != previous->minute || now->hour != previous->hour ||
        now->day != previous->day || now->month != previous->month ||
        now->year != previous->year) {
        WatchFace_Draw(now);
        return OLED_Update();
    }
    if (now->second == previous->second) return HAL_OK;
    OLED_DrawUInt(SECOND_X, SECOND_Y, now->second, 2, OLED_WHITE);
    return OLED_UpdateArea(SECOND_X, SECOND_Y, 2 * OLED_CHAR_WIDTH, OLED_CHAR_HEIGHT);
}
