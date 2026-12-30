#include "UIWidgets.h"
#include "OLED_Text.h"
#include "MenuModel.h"
#include <string.h>

static void centered(int16_t x, int16_t y, const char *label, uint8_t color)
{
    OLED_DrawString((int16_t)(x - (int)strlen(label) * 3), y, label, color);
}

static void dialog_frame(void)
{
    OLED_Clear();
    OLED_DrawRoundRect(2, 2, 124, 60, 7, OLED_WHITE);
}

void UI_DrawConfirmDialog(const char *title, const char *cancel, const char *confirm, bool selected)
{
    dialog_frame();
    OLED_DrawTriangle(64, 6, 55, 20, 73, 20, OLED_WHITE);
    OLED_DrawVLine(64, 11, 5, OLED_WHITE);
    OLED_DrawPixel(64, 18, OLED_WHITE);
    centered(64, 25, title, OLED_WHITE);
    OLED_FillRoundRect(selected ? 67 : 11, 39, 50, 16, 5, OLED_WHITE);
    centered(36, 43, cancel, selected ? OLED_WHITE : OLED_BLACK);
    centered(92, 43, confirm, selected ? OLED_BLACK : OLED_WHITE);
}

void UI_DrawReset(ResetView view)
{
    if (view == RESET_CANCEL || view == RESET_CONFIRM) {
        UI_DrawConfirmDialog("Reset Settings?", "Cancel", "Reset", view == RESET_CONFIRM);
        return;
    }
    dialog_frame();
    if (view == RESET_BUSY) {
        for (int16_t x = 54; x <= 74; x += 10) OLED_FillCircle(x, 21, 2, OLED_WHITE);
        centered(64, 34, "Resetting...", OLED_WHITE);
    } else if (view == RESET_DONE) {
        OLED_DrawLine(56, 21, 62, 27, OLED_WHITE);
        OLED_DrawLine(62, 27, 73, 16, OLED_WHITE);
        centered(64, 36, "Reset Done", OLED_WHITE);
    } else {
        OLED_DrawLine(59, 10, 69, 20, OLED_WHITE);
        OLED_DrawLine(59, 20, 69, 10, OLED_WHITE);
        centered(64, 26, "Reset Failed", OLED_WHITE);
        centered(64, 43, "OK:Retry Hold:Back", OLED_WHITE);
    }
}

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

void UI_InvertListSelection(int16_t y)
{
    /* Disjoint spans match the radius-4 filled rectangle used by list items. */
    static const uint8_t inset[] = {3, 1, 1, 0};
    _Static_assert(UI_ROW_RADIUS == 4 && UI_ROW_HEIGHT == 16, "List selection mask geometry");
    enum { ROW_WIDTH = OLED_WIDTH - 2 * UI_PAGE_MARGIN };
    for (int16_t row = 0; row < UI_ROW_RADIUS; ++row) {
        int16_t x = (int16_t)(UI_PAGE_MARGIN + inset[row]);
        int16_t width = (int16_t)(ROW_WIDTH - 2 * inset[row]);
        OLED_InvertArea(x, (int16_t)(y + row), width, 1);
        OLED_InvertArea(x, (int16_t)(y + UI_ROW_HEIGHT - 1 - row), width, 1);
    }
    OLED_InvertArea(UI_PAGE_MARGIN, (int16_t)(y + UI_ROW_RADIUS),
                    ROW_WIDTH, UI_ROW_HEIGHT - 2 * UI_ROW_RADIUS);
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

static void large_number(uint8_t value, bool percent_suffix, int16_t right, int16_t top, bool clip)
{
    enum { SCALE = 3, PITCH = 18 };
    uint8_t digits[4];
    unsigned count = 0;
    if (value >= 100) digits[count++] = (uint8_t)(value / 100U);
    if (value >= 10) digits[count++] = (uint8_t)(value / 10U % 10U);
    digits[count++] = value % 10U;
    if (percent_suffix) digits[count++] = 10;
    int x = right - (int)count * PITCH + SCALE;
    for (unsigned i = 0; i < count; ++i, x += PITCH) {
        for (int col = 0; col < 5; ++col) {
            uint8_t bits = glyphs[digits[i]][col];
            for (int row = 0; row < 7; ++row)
                if (bits & (1U << row)) {
                    int16_t y = (int16_t)(top + row * SCALE);
                    int16_t end = (int16_t)(y + SCALE);
                    if (clip) {
                        if (y < 16) y = 16;
                        if (end > 37) end = 37;
                    }
                    if (end > y) OLED_FillRectangle((int16_t)(x + col * SCALE), y,
                                                      SCALE, (int16_t)(end - y), OLED_WHITE);
                }
        }
    }
}

void UI_DrawLargeNumber(uint8_t value, bool percent_suffix, int16_t right, int16_t top)
{
    large_number(value, percent_suffix, right, top, false);
}

void UI_DrawBrightnessDigits(uint8_t value, int16_t top)
{
    large_number(value, false, 102, top, true);
}
