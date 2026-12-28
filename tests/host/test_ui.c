#include "UIEvent.h"
#include "MenuModel.h"
#include "PageManager.h"
#include "BSP_Key.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static const MenuItem items[] = {
    {"A", 0, false}, {"B", 1, false}, {"C", 2, false}, {"D", 3, false},
    {"E", 4, false}, {"F", 5, false}, {"G", 6, false}
};
static const MenuDef icons = {items, 6, MENU_ICONS};
static const MenuDef list = {items, 7, MENU_LIST};
static PageManager pm;
static MenuCursor cursor;
static const Page child = {0};

static void navigate(const void *data)
{
    CHECK(data && PageManager_Push(&pm, &child));
    CHECK(!PageManager_Pop(&pm));
    CHECK(!PageManager_BackToHome(&pm));
}
static const Page root = {.event = navigate};

static UIEvent map(uint8_t id, uint16_t bits)
{
    KeyEvent_t e = {10, bits, id, 0};
    return UIEvent_Map(&e);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    UIEventGate gate = {0};
    KeyEvent_t e = {100, BUTTON_EVENT_LONG, KEY_ID_OK, 5};
    MenuCursor c = {0};
    CHECK(PageManager_Init(&pm, &root));
    switch (atoi(argv[1])) {
    case 1:
        CHECK(map(KEY_ID_UP, BUTTON_EVENT_PRESS) == UI_EVENT_PREV);
        CHECK(map(KEY_ID_UP, BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE) == UI_EVENT_NONE);
        break;
    case 2:
        CHECK(map(KEY_ID_DOWN, BUTTON_EVENT_PRESS) == UI_EVENT_NEXT);
        CHECK(map(KEY_ID_DOWN, BUTTON_EVENT_LONG) == UI_EVENT_NONE);
        CHECK(map(KEY_ID_DOWN, BUTTON_EVENT_SHORT) == UI_EVENT_NONE);
        break;
    case 3:
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE) == UI_EVENT_CONFIRM);
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_SHORT) == UI_EVENT_CONFIRM);
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_PRESS) == UI_EVENT_NONE);
        break;
    case 4:
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_LONG) == UI_EVENT_BACK);
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_RELEASE | BUTTON_EVENT_LONG) == UI_EVENT_BACK);
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_RELEASE) == UI_EVENT_NONE);
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_REPEAT) == UI_EVENT_NONE);
        break;
    case 5:
        CHECK(map(KEY_ID_UP, BUTTON_EVENT_REPEAT) == UI_EVENT_PREV_REPEAT);
        CHECK(map(KEY_ID_DOWN, BUTTON_EVENT_REPEAT) == UI_EVENT_NEXT_REPEAT);
        break;
    case 6:
        CHECK(map(KEY_ID_OK, BUTTON_EVENT_SHORT | BUTTON_EVENT_LONG) == UI_EVENT_BACK);
        CHECK(map(KEY_ID_DOWN, BUTTON_EVENT_PRESS | BUTTON_EVENT_REPEAT) == UI_EVENT_NEXT);
        CHECK(map(KEY_ID_UP, BUTTON_EVENT_RELEASE | BUTTON_EVENT_REPEAT) == UI_EVENT_NONE);
        break;
    case 7:
        CHECK(UIEvent_Accept(&gate, &e));
        CHECK(map(KEY_ID_COUNT, 0) == UI_EVENT_NONE && map(KEY_ID_UP, 0) == UI_EVENT_NONE);
        CHECK(map(255, BUTTON_EVENT_PRESS) == UI_EVENT_NONE && UIEvent_Map(NULL) == UI_EVENT_NONE);
        CHECK(!UIEvent_Accept(NULL, &e) && !UIEvent_Accept(&gate, NULL));
        break;
    case 8:
        UIEvent_OnTransition(&gate, &e);
        e = (KeyEvent_t){101, BUTTON_EVENT_REPEAT, KEY_ID_UP, 1};
        CHECK(!UIEvent_Accept(&gate, &e));
        e = (KeyEvent_t){102, BUTTON_EVENT_RELEASE | BUTTON_EVENT_SHORT, KEY_ID_UP, 0};
        CHECK(!UIEvent_Accept(&gate, &e));
        e = (KeyEvent_t){103, BUTTON_EVENT_PRESS, KEY_ID_UP, 1};
        CHECK(UIEvent_Accept(&gate, &e));
        break;
    case 9:
        UIEvent_OnTransition(&gate, &e);
        e = (KeyEvent_t){100, BUTTON_EVENT_PRESS, KEY_ID_DOWN, 7};
        CHECK(!UIEvent_Accept(&gate, &e));
        e = (KeyEvent_t){101, BUTTON_EVENT_REPEAT, KEY_ID_DOWN, 7};
        CHECK(!UIEvent_Accept(&gate, &e));
        e = (KeyEvent_t){102, BUTTON_EVENT_RELEASE, KEY_ID_DOWN, 5};
        CHECK(!UIEvent_Accept(&gate, &e));
        e = (KeyEvent_t){103, BUTTON_EVENT_PRESS, KEY_ID_DOWN, 7};
        CHECK(UIEvent_Accept(&gate, &e));
        break;
    case 10:
        e.timestamp_ms = UINT32_MAX;
        UIEvent_OnTransition(&gate, &e);
        e = (KeyEvent_t){0, 0, KEY_ID_COUNT, 0};
        CHECK(!UIEvent_Accept(&gate, &e));
        e = (KeyEvent_t){1, BUTTON_EVENT_PRESS, KEY_ID_OK, 4};
        CHECK(UIEvent_Accept(&gate, &e));
        break;
    case 11: {
        Button_t button;
        static const ButtonConfig_t cfg = BUTTON_CONFIG_DEFAULT(true);
        CHECK(Button_Init(&button, &cfg));
        const uint32_t ticks[] = {0, 20, 820, 970, 1120, 1130, 1150};
        const UIEvent want[] = {UI_EVENT_NONE, UI_EVENT_NEXT, UI_EVENT_NONE,
            UI_EVENT_NEXT_REPEAT, UI_EVENT_NEXT_REPEAT, UI_EVENT_NONE, UI_EVENT_NONE};
        for (unsigned i = 0; i < 7; ++i)
            CHECK(map(KEY_ID_DOWN, (uint16_t)Button_Update(&button, i < 5, ticks[i])) == want[i]);
        break;
    }
    case 12:
        CHECK(MenuModel_Init(&icons, &c) && MenuModel_Current(&icons, &c) == items);
        CHECK(MenuModel_Move(&icons, &c, -1) && c.selected == 5);
        CHECK(MenuModel_Move(&icons, &c, 1) && c.selected == 0);
        break;
    case 13:
        CHECK(MenuModel_Init(&list, &c) && !MenuModel_Move(&list, &c, -1));
        for (unsigned i = 1; i < 7; ++i) CHECK(MenuModel_Move(&list, &c, 1));
        CHECK(!MenuModel_Move(&list, &c, 1) && c.selected == 6 && c.first == 3);
        break;
    case 14: {
        const MenuDef empty = {NULL, 0, MENU_LIST}, one = {items, 1, MENU_ICONS};
        CHECK(MenuModel_Init(&one, &c) && !MenuModel_Move(&one, &c, 1));
        CHECK(!MenuModel_Move(&one, &c, -1));
        CHECK(!MenuModel_Init(&empty, &c) && !MenuModel_Current(&empty, &c));
        CHECK(!MenuModel_Move(&empty, &c, 1));
        break;
    }
    case 15:
        CHECK(MenuModel_Init(&list, &c));
        for (unsigned i = 1; i <= 6; ++i) {
            CHECK(MenuModel_Move(&list, &c, 1));
            CHECK(c.first == (i > 3 ? i - 3 : 0));
        }
        for (int i = 5; i >= 0; --i) {
            CHECK(MenuModel_Move(&list, &c, -1));
            CHECK(c.first == (i < 3 ? i : 3));
        }
        break;
    case 16:
        CHECK(MenuModel_Init(&list, &cursor));
        for (unsigned i = 0; i < 6; ++i) CHECK(MenuModel_Move(&list, &cursor, 1));
        CHECK(MenuModel_Move(&list, &cursor, -1));
        for (unsigned i = 0; i < 3; ++i) {
            CHECK(PageManager_Push(&pm, &child));
            CHECK(MenuModel_Init(&icons, &c));
            CHECK(PageManager_Pop(&pm));
            CHECK(MenuModel_Restore(&list, &c, cursor) && c.selected == 5 && c.first == 3);
        }
        break;
    case 17:
        CHECK(MenuModel_Restore(&list, &c, (MenuCursor){6, 0}) && c.first == 3);
        CHECK(MenuModel_Restore(&list, &c, (MenuCursor){1, 255}) && c.first == 1);
        CHECK(MenuModel_Restore(&list, &c, (MenuCursor){255, 255}) && !c.selected && !c.first);
        break;
    case 18: {
        static const MenuItem skip[] = {{"A",0,true},{"B",1,false},{"C",2,true},{"D",3,false}};
        const MenuDef d = {skip, 4, MENU_ICONS}, none = {skip, 1, MENU_LIST};
        CHECK(MenuModel_Init(&d, &c) && c.selected == 1);
        CHECK(MenuModel_Move(&d, &c, 1) && c.selected == 3);
        CHECK(MenuModel_Move(&d, &c, 1) && c.selected == 1);
        CHECK(!MenuModel_Init(&none, &c) && !MenuModel_Current(&none, &c));
        break;
    }
    case 19: {
        const MenuDef too_many = {items, 7, MENU_ICONS}, bad = {NULL, 2, MENU_LIST};
        CHECK(MenuModel_Init(&list, &c));
        CHECK(!MenuModel_Init(NULL, &c) && !MenuModel_Init(&list, NULL));
        CHECK(!MenuModel_Init(&too_many, &c) && !MenuModel_Init(&bad, &c));
        CHECK(!MenuModel_Current(&list, NULL) && !MenuModel_Move(&list, NULL, 1));
        CHECK(!MenuModel_Move(&list, &c, 0) && !MenuModel_Move(&list, &c, 2));
        c.selected = 7;
        CHECK(!MenuModel_Current(&list, &c) && !MenuModel_Move(&list, &c, 1));
        break;
    }
    case 20:
        CHECK(MenuModel_Init(&list, &c));
        for (unsigned i = 0; i < 10000; ++i) {
            int dir = i % 12 < 6 ? 1 : -1;
            CHECK(MenuModel_Move(&list, &c, dir));
            CHECK(c.first <= c.selected && c.selected < c.first + 4 && c.first <= 3);
        }
        break;
    case 21:
        PageManager_Event(&pm, &e);
        CHECK(PageManager_Current(&pm) == &child);
        break;
    case 22: {
        static const Page *const pages[] = {&root, &child, NULL};
        CHECK(!PageManager_PushById(&pm, pages, 3, 3));
        CHECK(!PageManager_PushById(&pm, pages, 3, SIZE_MAX));
        CHECK(!PageManager_PushById(&pm, pages, 3, 2));
        CHECK(!PageManager_PushById(&pm, NULL, 3, 1));
        CHECK(PageManager_PushById(&pm, pages, 3, 1));
        CHECK(!PageManager_PushById(&pm, pages, 3, 1));
        break;
    }
    default: return 1;
    }
    return 0;
}
