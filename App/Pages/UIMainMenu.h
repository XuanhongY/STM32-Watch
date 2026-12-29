#ifndef WATCH_UI_MAIN_MENU_H
#define WATCH_UI_MAIN_MENU_H

#include "MenuModel.h"
#include "UIIcons.h"
#include "Motion.h"

enum { UI_MENU_DURATION_MS = 220, UI_MENU_FPS = 30 };
enum { UI_STAR_CYCLE_MS = 3240 };
uint8_t UIMainMenu_StarPhase(uint32_t age);
void UIMainMenu_DrawStar(uint8_t phase);

typedef struct {
    Motion slide;
    uint8_t card_from, pill_from, label_from;
} UIMenuMotion;

typedef struct {
    uint8_t card, pill, label;
    uint16_t phase; /* Rounded carousel position modulo one revolution. */
} UIMenuPose;

bool UIMainMenu_Move(MenuCursor *cursor, UIMenuMotion *motion, int direction, uint32_t now);
UIMenuPose UIMainMenu_DrawMotion(const MenuCursor *cursor, UIMenuMotion *motion, uint32_t now);
UIMenuPose UIMainMenu_StaticPose(const MenuCursor *cursor);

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
