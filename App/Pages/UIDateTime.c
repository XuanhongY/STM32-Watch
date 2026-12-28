#include "UIDateTime.h"
#include "OLED_Text.h"

static void number(int16_t x, int16_t y, uint16_t value, uint8_t digits, bool selected)
{
    if (selected)
        OLED_FillRoundRect(x - 2, y - 2, (int16_t)(digits * OLED_CHAR_WIDTH + 4), 12, 3,
                          OLED_WHITE);
    OLED_DrawUInt(x, y, value, digits, selected ? OLED_BLACK : OLED_WHITE);
}

void UIDateTime_Draw(const WatchDateTime *t, DateTimeField field, DateTimeView view)
{
    OLED_Clear();
    OLED_DrawString(31, 3, "DATE & TIME", OLED_WHITE);
    if (view == DATE_VIEW_READ_ERROR || view == DATE_VIEW_OUT_OF_RANGE) {
        bool out_of_range = view == DATE_VIEW_OUT_OF_RANGE;
        OLED_DrawString(out_of_range ? 28 : 19, 27,
                        out_of_range ? "OUT OF RANGE" : "RTC READ FAILED", OLED_WHITE);
        OLED_DrawString(out_of_range ? 16 : 37, 52,
                        out_of_range ? "OK: SET NEW TIME" : "OK: RETRY", OLED_WHITE);
        return;
    }

    enum { DATE_Y = 19, TIME_Y = 34 };
    number(29, DATE_Y, t->year, 4, field == DATE_EDIT_YEAR);
    OLED_DrawChar(57, DATE_Y, '-', OLED_WHITE);
    number(65, DATE_Y, t->month, 2, field == DATE_EDIT_MONTH);
    OLED_DrawChar(81, DATE_Y, '-', OLED_WHITE);
    number(89, DATE_Y, t->day, 2, field == DATE_EDIT_DAY);
    number(38, TIME_Y, t->hour, 2, field == DATE_EDIT_HOUR);
    OLED_DrawChar(53, TIME_Y, ':', OLED_WHITE);
    number(59, TIME_Y, t->minute, 2, field == DATE_EDIT_MINUTE);
    OLED_DrawChar(74, TIME_Y, ':', OLED_WHITE);
    number(80, TIME_Y, t->second, 2, field == DATE_EDIT_SECOND);

    bool write_error = view == DATE_VIEW_WRITE_ERROR;
    if (field == DATE_EDIT_CONFIRM) {
        const char *label = write_error ? "WRITE UNVERIFIED" : "OK: SAVE";
        int16_t x = write_error ? 16 : 40;
        OLED_FillRoundRect(x - 3, 44, (int16_t)((64 - x) * 2 + 6), 12, 4, OLED_WHITE);
        OLED_DrawString(x, 46, label, OLED_BLACK);
    } else {
        OLED_DrawString(10, 46, "UP/DN +/-  OK:NEXT", OLED_WHITE);
    }
    OLED_DrawString(write_error ? 7 : 25, 56,
                    write_error ? "OK:RETRY  HOLD:BACK" : "HOLD OK: BACK", OLED_WHITE);
}
