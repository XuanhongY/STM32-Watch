#ifndef WATCH_UI_MAIN_MENU_H
#define WATCH_UI_MAIN_MENU_H

#include "MenuModel.h"
#include "UIIcons.h"

/* One ordered catalogue shared by static firmware and host rendering. */
const MenuDef *UIMainMenu_Definition(void);
/* Redraw one frame without mutating the cursor or sending it to the OLED. */
bool UIMainMenu_Draw(const MenuCursor *cursor);
bool UIMainMenu_DrawPlaceholder(const MenuCursor *cursor);
void UI_DrawFeaturePlaceholder(UIIconId icon, const char *label);

#ifdef WATCH_UI_LAYOUT_PREVIEW
typedef enum { UI_LAYOUT_CLASSIC, UI_LAYOUT_PLAYFUL, UI_LAYOUT_FOCUS } UILayout;
bool UIMainMenu_DrawPreview(const MenuCursor *cursor, UILayout layout);
#endif

#endif
