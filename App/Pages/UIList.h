#ifndef WATCH_UI_LIST_H
#define WATCH_UI_LIST_H

#include "MenuModel.h"
#include "Motion.h"

typedef struct { int16_t top, focus; } UIListPose;
typedef struct {
    Motion progress;
    UIListPose from, to;
} UIListMotion;

typedef void (*UIListDecorate)(const void *data, uint8_t index, int16_t y, uint8_t ink);

bool UIList_Move(UIListMotion *motion, const MenuDef *menu, MenuCursor *cursor,
                 int direction, uint32_t now);
UIListPose UIList_Sample(UIListMotion *motion, uint32_t now);
void UIList_Draw(const MenuDef *menu, const MenuCursor *cursor, UIListMotion *motion,
                 uint32_t now, UIListDecorate decorate, const void *data);

typedef struct {
    uint8_t brightness;
    uint16_t timeout;
    const char *badge;
} UISettingsValues;

enum { SETTINGS_WATCH_FACE, SETTINGS_DATE_TIME, SETTINGS_BRIGHTNESS, SETTINGS_SCREEN_OFF,
       SETTINGS_SYSTEM_INFO, SETTINGS_RESET };
extern const MenuDef settings_menu;

void UISettingsList_Draw(const MenuDef *menu, const MenuCursor *cursor, UIListMotion *motion,
                         uint32_t now, const UISettingsValues *values);

#endif
