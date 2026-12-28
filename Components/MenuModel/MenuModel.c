#include "MenuModel.h"
#include <stddef.h>

static bool valid(const MenuDef *menu)
{
    return menu && menu->items && menu->count &&
        (menu->kind == MENU_LIST || (menu->kind == MENU_ICONS && menu->count <= MENU_ICON_LIMIT));
}

const MenuItem *MenuModel_Current(const MenuDef *menu, const MenuCursor *cursor)
{
    if (!valid(menu) || !cursor || cursor->selected >= menu->count) return NULL;
    const MenuItem *item = &menu->items[cursor->selected];
    return item->disabled ? NULL : item;
}

static void reveal(const MenuDef *menu, MenuCursor *cursor)
{
    int limit = menu->count - MENU_VISIBLE_ROWS;
    if (menu->kind == MENU_ICONS || limit <= 0) {
        cursor->first = 0;
        return;
    }
    if (cursor->first > limit) cursor->first = (uint8_t)limit;
    if (cursor->first > cursor->selected) cursor->first = cursor->selected;
    if (cursor->first + MENU_VISIBLE_ROWS <= cursor->selected)
        cursor->first = (uint8_t)(cursor->selected + 1 - MENU_VISIBLE_ROWS);
}

bool MenuModel_Init(const MenuDef *menu, MenuCursor *cursor)
{
    if (!cursor) return false;
    *cursor = (MenuCursor){0};
    if (!valid(menu)) return false;
    for (unsigned i = 0; i < menu->count; ++i) {
        if (menu->items[i].disabled) continue;
        cursor->selected = (uint8_t)i;
        reveal(menu, cursor);
        return true;
    }
    return false;
}

bool MenuModel_Restore(const MenuDef *menu, MenuCursor *cursor, MenuCursor saved)
{
    if (!cursor) return false;
    if (!MenuModel_Current(menu, &saved)) return MenuModel_Init(menu, cursor);
    *cursor = saved;
    reveal(menu, cursor);
    return true;
}

bool MenuModel_Move(const MenuDef *menu, MenuCursor *cursor, int direction)
{
    if ((direction != 1 && direction != -1) || !MenuModel_Current(menu, cursor)) return false;
    int i = cursor->selected;
    for (unsigned n = 1; n < menu->count; ++n) {
        i += direction;
        if (i < 0 || i >= menu->count) {
            if (menu->kind == MENU_LIST) return false;
            i = i < 0 ? menu->count - 1 : 0;
        }
        if (!menu->items[i].disabled)
            return MenuModel_Restore(menu, cursor, (MenuCursor){(uint8_t)i, cursor->first});
    }
    return false;
}
