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
enum { LABEL_Y = 43, ICON_STEP = 44, PIXEL = 256, STEP = ICON_STEP * PIXEL };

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

static void draw_stars(void)
{
    UIDecoration_Draw(UI_DECOR_STAR_SMALL, 34, 6, false);
    UIDecoration_Draw(UI_DECOR_STAR_MEDIUM, 88, 6, false);
    UIDecoration_Draw(UI_DECOR_DOT, 31, 33, false);
}

uint8_t UIMainMenu_StarPhase(uint32_t age)
{
    return age < 3000 || age >= UI_STAR_CYCLE_MS ? 0 : age < 3120 ? 1 : 2;
}

void UIMainMenu_DrawStar(uint8_t phase)
{
    OLED_FillRectangle(88, 6, 5, 5, OLED_BLACK);
    if (phase == 0) UIDecoration_Draw(UI_DECOR_STAR_MEDIUM, 88, 6, false);
    if (phase == 1) UIDecoration_Draw(UI_DECOR_STAR_SMALL, 89, 7, false);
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

    if (layout->decorations) draw_stars();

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

static uint8_t blend(int a, int b, unsigned age, unsigned span)
{
    return (uint8_t)((a * (int)(span - age) + b * (int)age + (int)span / 2) / (int)span);
}

static UIMenuPose pose(const MenuCursor *cursor, const UIMenuMotion *motion, uint32_t now)
{
    enum { SHRINK = 66, PEAK = 133, PILL_PEAK = 100, HALF = UI_MENU_DURATION_MS / 2 };
    uint32_t age = now - motion->slide.start_ms;
    if (!Motion_IsActive(&motion->slide) || age >= UI_MENU_DURATION_MS)
        return (UIMenuPose){36, 9, cursor->selected, 0};
    uint8_t card = age <= SHRINK ? blend(motion->card_from, 32, age, SHRINK) :
                   age <= PEAK ? blend(32, 38, age - SHRINK, PEAK - SHRINK) :
                   blend(38, 36, age - PEAK, UI_MENU_DURATION_MS - PEAK);
    uint8_t pill = age < PILL_PEAK ? blend(motion->pill_from, 15, age, PILL_PEAK) :
                  blend(15, 9, age - PILL_PEAK, UI_MENU_DURATION_MS - PILL_PEAK);
    return (UIMenuPose){card, pill, age < HALF ? motion->label_from : cursor->selected, 0};
}

static uint16_t carousel_phase(uint8_t selected, int offset)
{
    enum { CYCLE = UI_ICON_COUNT * ICON_STEP };
    return (uint16_t)((2 * CYCLE - selected * ICON_STEP + offset) % CYCLE);
}

UIMenuPose UIMainMenu_StaticPose(const MenuCursor *cursor)
{
    return (UIMenuPose){36, 9, cursor->selected, carousel_phase(cursor->selected, 0)};
}

bool UIMainMenu_Move(MenuCursor *cursor, UIMenuMotion *motion, int direction, uint32_t now)
{
    UIMenuPose current = pose(cursor, motion, now);
    if (!MenuModel_Move(&menu, cursor, direction)) return false;
    int32_t from = Motion_Update(&motion->slide, now) + direction * STEP;
    /* Rebase by a whole revolution. The set of visible icons stays identical. */
    if (from > UI_ICON_COUNT * STEP / 2) from -= UI_ICON_COUNT * STEP;
    if (from < -UI_ICON_COUNT * STEP / 2) from += UI_ICON_COUNT * STEP;
    Motion_Start(&motion->slide, from, 0, now, UI_MENU_DURATION_MS,
                 MOTION_EASE_OUT_BACK_SOFT, 2 * PIXEL);
    motion->card_from = current.card;
    motion->pill_from = current.pill;
    motion->label_from = current.label;
    return true;
}

UIMenuPose UIMainMenu_DrawMotion(const MenuCursor *cursor, UIMenuMotion *motion, uint32_t now)
{
    UIMenuPose frame = pose(cursor, motion, now);
    int32_t position = Motion_Update(&motion->slide, now);
    if (!Motion_IsActive(&motion->slide)) {
        UIMainMenu_Draw(cursor);
        return UIMainMenu_StaticPose(cursor);
    }

    int32_t rounded = position + PIXEL / 2;
    int offset = (rounded < 0 ? rounded - (PIXEL - 1) : rounded) / PIXEL;
    frame.phase = carousel_phase(cursor->selected, offset);
    OLED_Clear();
    OLED_FillRoundRect((int16_t)(64 - frame.card / 2), (int16_t)(21 - frame.card / 2),
                       frame.card, frame.card, UI_CARD_RADIUS, OLED_WHITE);
    int first = -(offset / ICON_STEP) - 2;
    for (int slot = first; slot <= first + 4; ++slot) {
        int center = 64 + slot * ICON_STEP + offset;
        UIIconSize size = center >= 42 && center < 86 ? UI_ICON_MAIN : UI_ICON_SIDE;
        int16_t x = (int16_t)(center - (int)size / 2);
        if (x >= (int)OLED_WIDTH || x + (int)size <= 0) continue;
        unsigned icon = (unsigned)(cursor->selected + slot + 2 * UI_ICON_COUNT) % UI_ICON_COUNT;
        int16_t y = (int16_t)(21 - (int)size / 2);
        if (x < 83 && x + (int)size > 45)
            UIIcon_DrawContrast((UIIconId)items[icon].id, size, x, y);
        else
            UIIcon_Draw((UIIconId)items[icon].id, size, x, y, false);
    }
    draw_stars();
    centered_label(LABEL_Y, items[frame.label].label);
    for (unsigned i = 0; i < UI_ICON_COUNT; ++i) {
        uint8_t width = i == frame.label ? frame.pill : UI_DOT_WIDTH;
        OLED_FillRoundRect((int16_t)(34 + (int)i * UI_DOT_PITCH - width / 2), 57,
                           width, UI_DOT_WIDTH, 1, OLED_WHITE);
    }
    return frame;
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
