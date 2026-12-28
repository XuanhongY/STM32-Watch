#ifndef WATCH_MENU_MODEL_H
#define WATCH_MENU_MODEL_H

#include <stdint.h>
#include <stdbool.h>

enum { MENU_ICON_LIMIT = 6, MENU_VISIBLE_ROWS = 4 };
typedef enum { MENU_ICONS, MENU_LIST } MenuKind;
typedef struct {
    const char *label;
    uint8_t id;
    bool disabled;
} MenuItem;
typedef struct {
    const MenuItem *items;
    uint8_t count;
    MenuKind kind;
} MenuDef;
typedef struct { uint8_t selected, first; } MenuCursor;

/* Keep one cursor per immutable definition. Empty/all-disabled menus return false. */
bool MenuModel_Init(const MenuDef *menu, MenuCursor *cursor);
bool MenuModel_Restore(const MenuDef *menu, MenuCursor *cursor, MenuCursor saved);
const MenuItem *MenuModel_Current(const MenuDef *menu, const MenuCursor *cursor);
/* -1 previous, +1 next. True only when selection changed. */
bool MenuModel_Move(const MenuDef *menu, MenuCursor *cursor, int direction);

#endif
