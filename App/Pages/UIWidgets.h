#ifndef WATCH_UI_WIDGETS_H
#define WATCH_UI_WIDGETS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    UI_PAGE_MARGIN = 2,
    UI_MAIN_ICON = 24,
    UI_SIDE_ICON = 16,
    UI_CARD_SIZE = 36,
    UI_CARD_RADIUS = 7,
    UI_ROW_HEIGHT = 16,
    UI_ROW_RADIUS = 4,
    UI_DECORATION_ICON = 8,
    UI_DOT_WIDTH = 3,
    UI_SELECTED_DOT_WIDTH = 9,
    UI_DOT_PITCH = 12
};

/* 居中，count 为 1..6，selected 从 0 开始。 */
void UI_DrawPageIndicator(int16_t y, uint8_t count, uint8_t selected);
#ifdef WATCH_UI_LAYOUT_PREVIEW
void UI_DrawPageIndicatorSpaced(int16_t y, uint8_t count, uint8_t selected, uint8_t pitch);
#endif
/* 固定高 16 px。重绘整行，过长的标签裁至完整字符。 */
void UI_DrawListItem(int16_t y, const char *label, bool selected);
/* Invert a single rounded selection mask over newly drawn text. */
void UI_InvertListSelection(int16_t y);
/* Short ASCII labels: title up to 18 chars, actions up to 7 each. */
void UI_DrawConfirmDialog(const char *title, const char *cancel, const char *confirm, bool selected);
typedef enum { RESET_CANCEL, RESET_CONFIRM, RESET_BUSY, RESET_DONE, RESET_FAILED } ResetView;
void UI_DrawReset(ResetView view);
void UI_DrawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h,
                        int32_t minimum, int32_t maximum, int32_t value);
void UI_DrawLargeNumber(uint8_t value, bool percent_suffix, int16_t right, int16_t top);
void UI_DrawBrightnessDigits(uint8_t value, int16_t top);

#endif
