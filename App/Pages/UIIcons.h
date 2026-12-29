#ifndef WATCH_UI_ICONS_H
#define WATCH_UI_ICONS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    UI_ICON_WATCH, UI_ICON_GALLERY, UI_ICON_GAMES, UI_ICON_TOOLS,
    UI_ICON_SETTINGS, UI_ICON_SYSTEM, UI_ICON_COUNT
} UIIconId;

typedef enum { UI_ICON_SIDE = 16, UI_ICON_MAIN = 24 } UIIconSize;
typedef enum {
    UI_DECOR_STAR_SMALL, UI_DECOR_STAR_MEDIUM, UI_DECOR_STAR_LARGE, UI_DECOR_DOT,
    UI_DECOR_LEFT, UI_DECOR_RIGHT, UI_DECOR_BACK, UI_DECOR_COUNT
} UIDecoration;

/* Light ink on black when inverted is false, dark ink on white otherwise.
 * Background pixels are preserved. Invalid requests leave the frame untouched. */
bool UIIcon_Draw(UIIconId id, UIIconSize size, int16_t x, int16_t y, bool inverted);
/* Contrasting ink when a moving icon straddles the white card. */
void UIIcon_DrawContrast(UIIconId id, UIIconSize size, int16_t x, int16_t y);
bool UIDecoration_Draw(UIDecoration id, int16_t x, int16_t y, bool inverted);

#endif
