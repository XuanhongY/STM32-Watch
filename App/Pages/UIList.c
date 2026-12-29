#include "UIList.h"
#include "OLED_Text.h"
#include "UIWidgets.h"

enum { WHOLE = 256, FOCUS_MS = 150, SCROLL_MS = 180 };

static const MenuItem settings_items[] = {
    {"Watch Face", SETTINGS_WATCH_FACE, false},
    {"Date & Time", SETTINGS_DATE_TIME, false},
    {"Brightness", SETTINGS_BRIGHTNESS, false},
    {"Screen Off", SETTINGS_SCREEN_OFF, false},
    {"System Info", SETTINGS_SYSTEM_INFO, false},
    {"Reset Settings", SETTINGS_RESET, false}
};
const MenuDef settings_menu = {settings_items, sizeof settings_items / sizeof settings_items[0], MENU_LIST};

static UIListPose settled(const MenuCursor *cursor)
{
    return (UIListPose){(int16_t)(cursor->first * UI_ROW_HEIGHT),
                        (int16_t)((cursor->selected - cursor->first) * UI_ROW_HEIGHT)};
}

static int16_t blend(int32_t from, int32_t to, int32_t progress)
{
    return (int16_t)((from * (WHOLE - progress) + to * progress + WHOLE / 2) / WHOLE);
}

UIListPose UIList_Sample(UIListMotion *motion, uint32_t now)
{
    int32_t progress = Motion_Update(&motion->progress, now);
    return (UIListPose){blend(motion->from.top, motion->to.top, progress),
                        blend(motion->from.focus, motion->to.focus, progress)};
}

bool UIList_Move(UIListMotion *motion, const MenuDef *menu, MenuCursor *cursor,
                 int direction, uint32_t now)
{
    UIListPose current = Motion_IsActive(&motion->progress) ? UIList_Sample(motion, now)
                                                            : settled(cursor);
    if (!MenuModel_Move(menu, cursor, direction)) return false;
    motion->from = current;
    motion->to = settled(cursor);
    bool scroll = current.top != motion->to.top;
    Motion_Start(&motion->progress, 0, WHOLE, now, scroll ? SCROLL_MS : FOCUS_MS,
                 scroll ? MOTION_EASE_IN_OUT_CUBIC : MOTION_EASE_OUT_CUBIC, 0);
    return true;
}

void UIList_Draw(const MenuDef *menu, const MenuCursor *cursor, UIListMotion *motion,
                 uint32_t now, UIListDecorate decorate, const void *data)
{
    UIListPose frame = motion ? UIList_Sample(motion, now) : settled(cursor);
    bool moving = motion && Motion_IsActive(&motion->progress);
    OLED_Clear();
    for (unsigned i = (unsigned)frame.top / UI_ROW_HEIGHT; i < menu->count; ++i) {
        int16_t y = (int16_t)((int)i * UI_ROW_HEIGHT - frame.top);
        if (y >= (int)OLED_HEIGHT) break;
        bool selected = !moving && i == cursor->selected;
        UI_DrawListItem(y, menu->items[i].label, selected);
        if (decorate) decorate(data, (uint8_t)i, y, selected ? OLED_BLACK : OLED_WHITE);
    }
    if (moving) UI_InvertListSelection(frame.focus);
}

typedef struct {
    const UISettingsValues *values;
    uint8_t badge_index;
} SettingsDecor;

static void settings_values(const void *data, uint8_t index, int16_t y, uint8_t ink)
{
    const SettingsDecor *decor = data;
    int16_t line = (int16_t)(y + 4);
    if (index == decor->badge_index && decor->values->badge)
        OLED_DrawString(74, line, decor->values->badge, ink);
    if (index == SETTINGS_BRIGHTNESS) {
        uint8_t value = decor->values->brightness;
        int digits = value >= 100 ? 3 : (value >= 10 ? 2 : 1);
        OLED_DrawUInt((int16_t)(110 - digits * OLED_CHAR_WIDTH), line, value, 1, ink);
        OLED_DrawChar(110, line, '%', ink);
    } else if (index == SETTINGS_SCREEN_OFF) {
        uint16_t value = decor->values->timeout;
        if (!value) {
            OLED_DrawString(86, line, "Never", ink);
        } else {
            int digits = value >= 100 ? 3 : (value >= 10 ? 2 : 1);
            OLED_DrawUInt((int16_t)(110 - digits * OLED_CHAR_WIDTH), line, value, 1, ink);
            OLED_DrawChar(110, line, 's', ink);
        }
    }
}

void UISettingsList_Draw(const MenuDef *menu, const MenuCursor *cursor, UIListMotion *motion,
                         uint32_t now, const UISettingsValues *values)
{
    SettingsDecor decor = {values, cursor->first == SETTINGS_BRIGHTNESS ? SETTINGS_SYSTEM_INFO : cursor->first};
    UIList_Draw(menu, cursor, motion, now, settings_values, &decor);
}
