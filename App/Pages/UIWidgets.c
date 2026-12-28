#include "UIWidgets.h"
#include "OLED_Text.h"
#include "MenuModel.h"

#ifdef WATCH_UI_LAYOUT_PREVIEW
void UI_DrawPageIndicatorSpaced(int16_t y, uint8_t count, uint8_t selected, uint8_t pitch)
#else
void UI_DrawPageIndicator(int16_t y, uint8_t count, uint8_t selected)
#endif
{
#ifdef WATCH_UI_LAYOUT_PREVIEW
    if (pitch < UI_SELECTED_DOT_WIDTH || pitch > UI_DOT_PITCH) return;
#else
    enum { pitch = UI_DOT_PITCH };
#endif
    if (count == 0 || count > MENU_ICON_LIMIT || selected >= count ||
        y <= -UI_DOT_WIDTH || y >= (int)OLED_HEIGHT) return;

    const int16_t strip_width = (int16_t)((MENU_ICON_LIMIT - 1) * pitch + UI_SELECTED_DOT_WIDTH);
    OLED_FillRectangle((int16_t)(((int)OLED_WIDTH - (strip_width - 1)) / 2), y,
                       strip_width, UI_DOT_WIDTH, OLED_BLACK);

    int center = ((int)OLED_WIDTH - (count - 1) * pitch) / 2;
    for (unsigned i = 0; i < count; ++i) {
        int16_t width = i == selected ? UI_SELECTED_DOT_WIDTH : UI_DOT_WIDTH;
        OLED_FillRoundRect((int16_t)(center - width / 2), y, width, UI_DOT_WIDTH, 1, OLED_WHITE);
        center += pitch;
    }
}

#ifdef WATCH_UI_LAYOUT_PREVIEW
void UI_DrawPageIndicator(int16_t y, uint8_t count, uint8_t selected)
{
    UI_DrawPageIndicatorSpaced(y, count, selected, UI_DOT_PITCH);
}
#endif

void UI_DrawListItem(int16_t y, const char *label, bool selected)
{
    if (y <= -UI_ROW_HEIGHT || y >= (int)OLED_HEIGHT) return;
    enum {
        LABEL_X = 8,
        LABEL_Y = (UI_ROW_HEIGHT - OLED_CHAR_HEIGHT) / 2,
        LABEL_CELLS = (OLED_WIDTH - 2 * LABEL_X) / OLED_CHAR_WIDTH
    };
    const int16_t row_width = OLED_WIDTH - 2 * UI_PAGE_MARGIN;
    OLED_FillRectangle(UI_PAGE_MARGIN, y, row_width, UI_ROW_HEIGHT, OLED_BLACK);
    if (selected)
        OLED_FillRoundRect(UI_PAGE_MARGIN, y, row_width, UI_ROW_HEIGHT, UI_ROW_RADIUS, OLED_WHITE);
    if (!label) return;

    for (int i = 0; i < LABEL_CELLS && label[i]; ++i)
        OLED_DrawChar((int16_t)(LABEL_X + i * OLED_CHAR_WIDTH), (int16_t)(y + LABEL_Y),
                      label[i], selected ? OLED_BLACK : OLED_WHITE);
}

void UI_DrawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h,
                        int32_t minimum, int32_t maximum, int32_t value)
{
    if (w < 6 || h < 6 || minimum >= maximum ||
        x >= (int)OLED_WIDTH || y >= (int)OLED_HEIGHT ||
        (int32_t)x + w <= 0 || (int32_t)y + h <= 0) return;
    OLED_FillRoundRect(x, y, w, h, 3, OLED_BLACK);
    OLED_DrawRoundRect(x, y, w, h, 3, OLED_WHITE);
    if (value < minimum) value = minimum;
    if (value > maximum) value = maximum;
    int32_t inner_width = w - 4;
    int32_t fill = (int32_t)(((uint64_t)((int64_t)value - minimum) *
                    (uint32_t)inner_width) / (uint64_t)((int64_t)maximum - minimum));
    if (fill == 0 && value > minimum) fill = 1;
    if (fill > 0)
        OLED_FillRoundRect((int16_t)(x + 2), (int16_t)(y + 2),
                           (int16_t)fill, (int16_t)(h - 4), 1, OLED_WHITE);
}
