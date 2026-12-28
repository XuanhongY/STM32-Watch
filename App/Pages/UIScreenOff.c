#include "UIScreenOff.h"
#include "OLED_Text.h"
#include "UIWidgets.h"

static void draw_moon(void)
{
    /* Dark disk cuts the lit crescent. Coordinates are local to the left icon. */
    OLED_FillCircle(22, 28, 10, OLED_WHITE);
    OLED_FillCircle(26, 24, 9, OLED_BLACK);
    OLED_DrawString(34, 15, "Zz", OLED_WHITE);
    OLED_DrawChar(27, 21, 'z', OLED_WHITE);
}

void UIScreenOff_Draw(uint16_t seconds)
{
    OLED_Clear();
    OLED_DrawString(34, 2, "SCREEN OFF", OLED_WHITE);
    draw_moon();
    if (!seconds) {
        OLED_FillRoundRect(62, 19, 55, 20, UI_ROW_RADIUS, OLED_WHITE);
        OLED_DrawString(75, 25, "NEVER", OLED_BLACK);
    } else {
        UI_DrawLargeNumber((uint8_t)seconds, false, 107, 17);
        OLED_DrawChar(109, 29, 's', OLED_WHITE);
    }
    OLED_DrawHLine(7, 46, 114, OLED_WHITE);
    OLED_DrawString(7, 55, "OK Save  Hold Back", OLED_WHITE);
}
