#include "UIMainMenu.h"
#include "OLED_Text.h"
#include "UIIcons.h"
#include "UIWidgets.h"
#include <string.h>

static const MenuItem items[] = {
    {"Watch", UI_ICON_WATCH, false},
    {"Gallery", UI_ICON_GALLERY, false},
    {"Games", UI_ICON_GAMES, false},
    {"Tools", UI_ICON_TOOLS, false},
    {"Settings", UI_ICON_SETTINGS, false},
    {"System", UI_ICON_SYSTEM, false}
};

_Static_assert(sizeof items / sizeof items[0] == UI_ICON_COUNT, "One menu entry per icon");
static const MenuDef menu = {items, sizeof items / sizeof items[0], MENU_ICONS};

typedef struct {
    uint8_t card_size, card_y, side_x, side_y, indicator_y, indicator_pitch;
    bool decorations;
} MenuLayout;

static const MenuLayout playful = {UI_CARD_SIZE, 3, 12, 13, 57, UI_DOT_PITCH, true};
enum { LABEL_Y = 43 };

static void centered_label(int16_t y, const char *text)
{
    size_t width = strlen(text) * OLED_CHAR_WIDTH;
    OLED_DrawString((int16_t)((OLED_WIDTH - width) / 2), y, text, OLED_WHITE);
}

const MenuDef *UIMainMenu_Definition(void)
{
    return &menu;
}

static void draw_neighbor(MenuCursor cursor, int direction, int16_t x, int16_t y)
{
    if (MenuModel_Move(&menu, &cursor, direction)) {
        const MenuItem *item = MenuModel_Current(&menu, &cursor);
        if (item) UIIcon_Draw((UIIconId)item->id, UI_ICON_SIDE, x, y, false);
    }
}

static bool draw(const MenuCursor *cursor, const MenuLayout *layout)
{
    const MenuItem *item = MenuModel_Current(&menu, cursor);
    if (!item) return false;

    OLED_Clear();
    int16_t card_x = (int16_t)((OLED_WIDTH - layout->card_size) / 2);
    OLED_FillRoundRect(card_x, layout->card_y, layout->card_size, layout->card_size,
                       UI_CARD_RADIUS, OLED_WHITE);
    int16_t icon_y = (int16_t)(layout->card_y + (layout->card_size - UI_MAIN_ICON) / 2);
    UIIcon_Draw((UIIconId)item->id, UI_ICON_MAIN, (OLED_WIDTH - UI_MAIN_ICON) / 2,
                icon_y, true);
    draw_neighbor(*cursor, -1, layout->side_x, layout->side_y);
    draw_neighbor(*cursor, 1, (int16_t)(OLED_WIDTH - UI_SIDE_ICON - layout->side_x),
                  layout->side_y);

    if (layout->decorations) {
        UIDecoration_Draw(UI_DECOR_STAR_SMALL, 34, 6, false);
        UIDecoration_Draw(UI_DECOR_STAR_MEDIUM, 88, 6, false);
        UIDecoration_Draw(UI_DECOR_DOT, 31, 33, false);
    }

    centered_label(LABEL_Y, item->label);
#ifdef WATCH_UI_LAYOUT_PREVIEW
    UI_DrawPageIndicatorSpaced(layout->indicator_y, menu.count, cursor->selected,
                               layout->indicator_pitch);
#else
    UI_DrawPageIndicator(layout->indicator_y, menu.count, cursor->selected);
#endif
    return true;
}

bool UIMainMenu_Draw(const MenuCursor *cursor)
{
    return draw(cursor, &playful);
}

bool UIMainMenu_DrawPlaceholder(const MenuCursor *cursor)
{
    const MenuItem *item = MenuModel_Current(&menu, cursor);
    if (!item || item->id == UI_ICON_GALLERY) return false;
    UI_DrawFeaturePlaceholder((UIIconId)item->id, item->label);
    return true;
}

void UI_DrawFeaturePlaceholder(UIIconId icon, const char *label)
{
    OLED_Clear();
    OLED_FillRoundRect(51, 1, 26, 24, UI_ROW_RADIUS, OLED_WHITE);
    UIIcon_Draw(icon, UI_ICON_SIDE, 56, 5, true);
    centered_label(28, label);
    centered_label(39, "Coming soon");
    centered_label(54, "Hold OK: Back");
}

#ifdef WATCH_UI_LAYOUT_PREVIEW
bool UIMainMenu_DrawPreview(const MenuCursor *cursor, UILayout layout)
{
    static const MenuLayout classic = {UI_CARD_SIZE, 3, 12, 13, 57, UI_DOT_PITCH, false};
    static const MenuLayout focus = {40, 1, 8, 15, 58, 10, false};
    switch (layout) {
    case UI_LAYOUT_CLASSIC: return draw(cursor, &classic);
    case UI_LAYOUT_PLAYFUL: return UIMainMenu_Draw(cursor);
    case UI_LAYOUT_FOCUS: return draw(cursor, &focus);
    default: return false;
    }
}
#endif
