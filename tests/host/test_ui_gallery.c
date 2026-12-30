#include "OLED_PixelStore.h"
#include "OLED_Text.h"
#include "UIIcons.h"
#include "UIMainMenu.h"
#include "UIList.h"
#include "UIWidgets.h"
#include "UISystem.h"
#include "UIPageSlide.h"
#include "UIBrightness.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)
#define PIXEL(x, y) OLED_GetPixel((int16_t)(x), (int16_t)(y))

static const char *const labels[] = {"Watch", "Gallery", "Games", "Tools", "Pet", "Settings"};
static const UIIconId ids[] = {UI_ICON_WATCH, UI_ICON_GALLERY, UI_ICON_GAMES, UI_ICON_TOOLS,
                               UI_ICON_PET, UI_ICON_SETTINGS};

static unsigned count(int x, int y, int w, int h)
{
    unsigned lit = 0;
    for (int dy = 0; dy < h; ++dy)
        for (int dx = 0; dx < w; ++dx) lit += PIXEL(x + dx, y + dy);
    return lit;
}

static void capture(uint8_t image[24][24], int x, int y, unsigned size)
{
    for (unsigned row = 0; row < size; ++row)
        for (unsigned col = 0; col < size; ++col)
            image[row][col] = PIXEL(x + (int)col, y + (int)row);
}

static void compare(uint8_t image[24][24], int x, int y, unsigned size, bool inverted)
{
    for (unsigned row = 0; row < size; ++row)
        for (unsigned col = 0; col < size; ++col)
            CHECK(PIXEL(x + (int)col, y + (int)row) == (image[row][col] != inverted));
}

static void icon_matches(UIIconId id, unsigned size, int x, int y, bool inverted)
{
    static uint8_t reference[24][24], frame[OLED_PAGE_NUM][OLED_WIDTH];
    memcpy(frame, oled_pixel_store.pages, sizeof frame);
    OLED_Clear();
    CHECK(UIIcon_Draw(id, (UIIconSize)size, 0, 0, false));
    capture(reference, 0, 0, size);
    memcpy(oled_pixel_store.pages, frame, sizeof frame);
    compare(reference, x, y, size, inverted);
}

static void paint_slide_fixture(const void *data)
{
    const uint8_t *which = data;
    MenuCursor cursor = {4, 1};
    if (*which) {
        const UISettingsValues values = {65, 30, NULL};
        UISettingsList_Draw(&settings_menu, &cursor, NULL, 0, &values);
    } else {
        UIMainMenu_Draw(&cursor);
    }
}

int main(int argc, char **argv)
{
    static uint8_t blank[OLED_PAGE_NUM][OLED_WIDTH], image[24][24];
    CHECK(argc == 2);
    memset(oled_pixel_store.before, 0xa5, sizeof oled_pixel_store.before);
    memset(oled_pixel_store.after, 0x5a, sizeof oled_pixel_store.after);

    const MenuDef *menu = UIMainMenu_Definition();
    MenuCursor cursor = {0, 0};
    switch (atoi(argv[1])) {
    case 1:
        for (unsigned id = 0; id < UI_ICON_COUNT; ++id)
            for (unsigned size = 16; size <= 24; size += 8) {
                OLED_Clear();
                CHECK(UIIcon_Draw((UIIconId)id, (UIIconSize)size, 14, 5, false));
                unsigned ink = count(14, 5, (int)size, (int)size);
                CHECK(ink > size && ink < (size * size * 3U) / 4U);
                CHECK(count(0, 0, 128, 64) == ink);
                capture(image, 14, 5, size);
                OLED_Fill();
                CHECK(UIIcon_Draw((UIIconId)id, (UIIconSize)size, 14, 5, true));
                compare(image, 14, 5, size, true);
                CHECK(PIXEL(13, 5) && PIXEL(14, 4));
            }
        break;
    case 2:
        OLED_Clear();
        CHECK(!UIIcon_Draw((UIIconId)-1, UI_ICON_MAIN, 0, 0, false));
        CHECK(!UIIcon_Draw(UI_ICON_COUNT, UI_ICON_MAIN, 0, 0, false));
        CHECK(!UIIcon_Draw(UI_ICON_WATCH, (UIIconSize)0, 0, 0, false));
        CHECK(!UIIcon_Draw(UI_ICON_WATCH, (UIIconSize)32, 0, 0, false));
        CHECK(!UIDecoration_Draw(UI_DECOR_COUNT, 0, 0, false));
        CHECK(!UIMainMenu_Draw(NULL));
        CHECK(!UIMainMenu_Draw(&(MenuCursor){6, 0}));
        CHECK(!UIMainMenu_DrawPreview(&cursor, (UILayout)3));
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        break;
    case 3:
        CHECK(UIIcon_Draw(UI_ICON_GALLERY, UI_ICON_MAIN, 0, 0, false));
        capture(image, 0, 0, 24);
        OLED_Clear();
        CHECK(UIIcon_Draw(UI_ICON_GALLERY, UI_ICON_MAIN, -9, 53, false));
        CHECK(count(0, 53, 15, 11) > 0 && count(0, 58, 15, 6) > 0);
        for (unsigned y = 0; y < 11; ++y)
            for (unsigned x = 0; x < 15; ++x)
                CHECK(PIXEL((int)x, 53 + (int)y) == image[y][x + 9]);
        CHECK(UIIcon_Draw(UI_ICON_GALLERY, UI_ICON_MAIN, INT16_MAX, INT16_MIN, false));
        break;
    case 4:
        for (unsigned id = 0; id < UI_DECOR_COUNT; ++id) {
            OLED_Clear();
            CHECK(UIDecoration_Draw((UIDecoration)id, 9, 7, false));
            CHECK(count(9, 7, 8, 8) > 0 && count(8, 6, 10, 10) == count(9, 7, 8, 8));
        }
        break;
    case 5:
        CHECK(menu && menu->count == 6 && menu->kind == MENU_ICONS);
        CHECK(MenuModel_Init(menu, &cursor));
        for (unsigned i = 0; i < 6; ++i) {
            const MenuItem *item = MenuModel_Current(menu, &cursor);
            CHECK(item && item->id == ids[i] && strcmp(item->label, labels[i]) == 0);
            CHECK(UIMainMenu_DrawPreview(&cursor, UI_LAYOUT_CLASSIC));
            CHECK(cursor.selected == i && cursor.first == 0);
            CHECK(PIXEL(64, 3) && !PIXEL(46, 3) && PIXEL(64, 38));
            icon_matches(ids[i], 24, 52, 9, true);
            icon_matches(ids[(i + 5) % 6], 16, 12, 13, false);
            icon_matches(ids[(i + 1) % 6], 16, 100, 13, false);
            for (unsigned dot = 0; dot < 6; ++dot) {
                int center = 34 + (int)dot * 12;
                CHECK(PIXEL(center, 58) && PIXEL(center + 4, 58) == (dot == i));
            }
            int width = (int)strlen(labels[i]) * 6;
            int left = (128 - width) / 2;
            CHECK(count(0, 43, left, 8) == 0 && count(left + width, 43, left, 8) == 0);
            CHECK(count(left, 43, 1, 8) > 0 && count(left + width - 6, 43, 5, 8) > 0);
            CHECK(MenuModel_Move(menu, &cursor, 1));
        }
        CHECK(cursor.selected == 0);
        break;
    case 6: {
        cursor.selected = 2;
        CHECK(UIMainMenu_Draw(&cursor));
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        cursor.selected = 4;
        CHECK(UIMainMenu_Draw(&cursor));
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) != 0);
        cursor.selected = 2;
        CHECK(UIMainMenu_Draw(&cursor));
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        CHECK(UIMainMenu_Draw(&cursor));
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        break;
    }
    case 7:
        CHECK(UIMainMenu_DrawPreview(&cursor, UI_LAYOUT_CLASSIC));
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        CHECK(UIMainMenu_DrawPreview(&cursor, UI_LAYOUT_PLAYFUL));
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) != 0);
        CHECK(UIMainMenu_DrawPreview(&cursor, UI_LAYOUT_FOCUS));
        CHECK(PIXEL(64, 1) && PIXEL(64, 40) && !PIXEL(64, 41));
        CHECK(PIXEL(39, 59) && !PIXEL(34, 59));
        CHECK(cursor.selected == 0 && cursor.first == 0);
        break;
    case 8: {
        UIMenuMotion motion = {0};
        CHECK(UIMainMenu_Draw(&cursor));
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        CHECK(UIMainMenu_Move(&cursor, &motion, -1, 10));
        CHECK(cursor.selected == 5 && Motion_GetValue(&motion.slide) == -44 * 256);
        UIMainMenu_DrawMotion(&cursor, &motion, 10);
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        UIMenuPose pose = UIMainMenu_DrawMotion(&cursor, &motion, 76);
        CHECK(pose.card == 32 && pose.label == 0);
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        CHECK(UIMainMenu_Move(&cursor, &motion, 1, 76));
        CHECK(cursor.selected == 0);
        pose = UIMainMenu_DrawMotion(&cursor, &motion, 76);
        CHECK(pose.card == 32 && memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        for (uint32_t now = 80; now <= 300; now += 4) {
            memcpy(blank, oled_pixel_store.pages, sizeof blank);
            UIMenuPose next = UIMainMenu_DrawMotion(&cursor, &motion, now);
            for (unsigned page = 0; page < OLED_PAGE_NUM; ++page) {
                for (unsigned x = 0; x < OLED_WIDTH; ++x) {
                    if (blank[page][x] == oled_pixel_store.pages[page][x]) continue;
                    if (page == 0) CHECK(x >= 44 && x < 84);
                    if (page == 5 || page == 6)
                        CHECK(next.label != pose.label && x >= 40 && x < 88);
                    if (page == 7)
                        CHECK((next.pill != pose.pill || next.label != pose.label) && x >= 26 && x < 102);
                }
            }
            pose = next;
        }
        CHECK(!Motion_IsActive(&motion.slide));
        break;
    }
    case 9: {
        /* The rounded complement must match the original selection at row anchors. */
        OLED_Clear();
        UI_DrawListItem(16, "Memory", true);
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        OLED_Clear();
        UI_DrawListItem(16, "Memory", false);
        UI_InvertListSelection(16);
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);

        UIListMotion motion = {0};
        cursor = (MenuCursor){3, 0};
        UISettingsValues config = {55, 0, "SAVING"};
        CHECK(UIList_Move(&motion, &settings_menu, &cursor, 1, 100));
        UISettingsList_Draw(&settings_menu, &cursor, &motion, 190, &config);
        CHECK(Motion_IsActive(&motion.progress));
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        UISettingsList_Draw(&settings_menu, &cursor, &motion, 190, &config);
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        UISettingsList_Draw(&settings_menu, &cursor, &motion, 280, &config);
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        /* Independently compose the static Settings window at cursor {4,1}. */
        OLED_Clear();
        UI_DrawListItem(0, "Screen Off", false);
        OLED_DrawString(86, 4, "Never", OLED_WHITE);
        UI_DrawListItem(16, "Date & Time", false);
        OLED_DrawString(74, 20, "SAVING", OLED_WHITE);
        UI_DrawListItem(32, "Watch Face", false);
        UI_DrawListItem(48, "About", true);
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);

        static const MenuItem clipped[] = {
            {"Top", 0, false}, {"Second", 1, false}, {"Third", 2, false},
            {"Fourth", 3, false}, {"Bottom", 4, false}
        };
        const MenuDef list = {clipped, 5, MENU_LIST};
        cursor = (MenuCursor){4, 1};
        motion.from = motion.to = (UIListPose){10, 48};
        Motion_Start(&motion.progress, 0, 256, 0, 180, MOTION_LINEAR, 0);
        UIList_Draw(&list, &cursor, &motion, 0, NULL, NULL);
        CHECK(count(8, 0, 36, 2) > 0 && count(8, 58, 36, 6) > 0);
        break;
    }
    case 10: {
        UIListMotion motion = {0};
        cursor = (MenuCursor){3, 0};
        CHECK(UIList_Move(&motion, &settings_menu, &cursor, 1, 100));
        CHECK(cursor.selected == 4 && cursor.first == 1);
        UIListPose mid = UIList_Sample(&motion, 190);
        CHECK(mid.top == 8 && mid.focus == 48);
        CHECK(UIList_Move(&motion, &settings_menu, &cursor, 1, 190));
        CHECK(cursor.selected == 5 && cursor.first == 2);
        CHECK(UIList_Sample(&motion, 190).top == mid.top);
        CHECK(!UIList_Move(&motion, &settings_menu, &cursor, 1, 190));
        CHECK(UIList_Sample(&motion, 600).top == 32 && !Motion_IsActive(&motion.progress));
        for (unsigned i = 0; i < 4; ++i) CHECK(UIList_Move(&motion, &settings_menu, &cursor, -1, 600));
        CHECK(cursor.selected == 1 && cursor.first == 1);
        CHECK(UIList_Sample(&motion, 690).top == 24);
        CHECK(UIList_Sample(&motion, 1000).top == 16 && !Motion_IsActive(&motion.progress));
        CHECK(UIList_Move(&motion, &settings_menu, &cursor, -1, 1000));
        CHECK(UIList_Sample(&motion, 1090).top == 8);
        for (unsigned i = 0; i < 4; ++i) CHECK(UIList_Move(&motion, &settings_menu, &cursor, 1, 1090));
        CHECK(cursor.selected == 4 && cursor.first == 1);
        CHECK(UIList_Sample(&motion, 1090).top == 8);
        CHECK(UIList_Sample(&motion, 1180).top == 12);
        break;
    }
    case 11: {
        CHECK(about_menu.count == 3);
        for (uint8_t selected = 0; selected < about_menu.count; ++selected) {
            int direction = selected ? 1 : -1;
            cursor = (MenuCursor){(uint8_t)(selected - direction), 0};
            UIListMotion motion = {0};
            CHECK(UIList_Move(&motion, &about_menu, &cursor, direction, 0));
            UIList_Draw(&about_menu, &cursor, &motion, 70, NULL, NULL);
            CHECK(Motion_IsActive(&motion.progress));
            UIList_Draw(&about_menu, &cursor, &motion, 150, NULL, NULL);
            CHECK(!Motion_IsActive(&motion.progress));
            memcpy(blank, oled_pixel_store.pages, sizeof blank);
            OLED_Clear();
            UI_DrawListItem(0, "Device & Version", selected == SYS_DEVICE_VERSION);
            UI_DrawListItem(16, "Memory", selected == SYS_MEMORY);
            UI_DrawListItem(32, "Storage", selected == SYS_STORAGE);
            CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        }
        break;
    }
    case 12: {
        static uint8_t before[OLED_PAGE_NUM][OLED_WIDTH];
        static uint8_t after[OLED_PAGE_NUM][OLED_WIDTH];
        for (uint8_t direction = 0; direction < 2; ++direction) {
            uint8_t incoming = direction;
            uint8_t outgoing = 1U - incoming;
            paint_slide_fixture(&incoming);
            memcpy(after, oled_pixel_store.pages, sizeof after);
            paint_slide_fixture(&outgoing);
            memcpy(before, oled_pixel_store.pages, sizeof before);
            UIPageSlide slide;
            uint32_t start = UINT32_MAX - 20U;
            UIPageSlide_Start(&slide, start, incoming != 0);
            CHECK(!UIPageSlide_Draw(&slide, start, paint_slide_fixture, &incoming));
            for (uint32_t elapsed = 34; elapsed < slide.position.duration_ms; elapsed += 33) {
                UIPageSlide_Draw(&slide, start + elapsed, paint_slide_fixture, &incoming);
                int split = incoming ? (int)OLED_WIDTH + slide.shown : slide.shown;
                for (unsigned page = 0; page < OLED_PAGE_NUM; ++page) {
                    for (int x = 0; x < (int)OLED_WIDTH; ++x) {
                        bool old = incoming ? x < split : x >= split;
                        int column = old ? x - slide.shown :
                                     incoming ? x - split : x + (int)OLED_WIDTH - split;
                        CHECK(oled_pixel_store.pages[page][x] ==
                              (old ? before[page][column] : after[page][column]));
                    }
                }
            }
            CHECK(!UIPageSlide_Draw(&slide, start + 240U, paint_slide_fixture, &incoming));
            paint_slide_fixture(&incoming);
            CHECK(memcmp(after, oled_pixel_store.pages, sizeof after) == 0);
        }
        break;
    }
    case 13: {
        Motion bar = {0};
        UIBrightness_MoveBar(&bar, 95, 100, 0);
        int32_t mid = Motion_Update(&bar, 40);
        CHECK(mid > 1520 && mid < 1600);
        UIBrightness_MoveBar(&bar, 100, 95, 40);
        CHECK(Motion_GetValue(&bar) == mid);
        UIBrightness_Draw(95, true);
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        UIBrightness_DrawFrame(95, true, (uint16_t)mid);
        UIBrightness_Roll(100, 95, 60);
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) != 0);
        UIBrightness_DrawBar((uint16_t)Motion_Update(&bar, 160));
        UIBrightness_Roll(100, 95, 120);
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        break;
    }
    case 14:
        CHECK(UIMainMenu_Draw(&cursor));
        memcpy(blank, oled_pixel_store.pages, sizeof blank);
        CHECK(UIMainMenu_StarPhase(2999) == 0 && UIMainMenu_StarPhase(3240) == 0);
        for (uint32_t age = 3000; age <= 3120; age += 120) {
            UIMainMenu_DrawStar(UIMainMenu_StarPhase(age));
            CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) != 0);
            for (unsigned page = 0; page < OLED_PAGE_NUM; ++page)
                for (unsigned x = 0; x < OLED_WIDTH; ++x)
                    if (page > 1 || x < 88 || x > 92)
                        CHECK(blank[page][x] == oled_pixel_store.pages[page][x]);
        }
        UIMainMenu_DrawStar(0);
        CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
        break;
    case 15:
        /* The pending fixtures still need visual review. Check that each
         * animated endpoint agrees with the production static renderer. */
        for (uint8_t selected = 0; selected < menu->count; ++selected) {
            cursor.selected = selected;
            CHECK(UIMainMenu_Draw(&cursor));
            memcpy(blank, oled_pixel_store.pages, sizeof blank);
            for (int direction = -1; direction <= 1; direction += 2) {
                MenuCursor previous = cursor;
                UIMenuMotion motion = {0};
                CHECK(MenuModel_Move(menu, &previous, -direction));
                CHECK(UIMainMenu_Move(&previous, &motion, direction, 0));
                UIMainMenu_DrawMotion(&previous, &motion, UI_MENU_DURATION_MS / 2);
                UIMainMenu_DrawMotion(&previous, &motion, UI_MENU_DURATION_MS);
                CHECK(previous.selected == selected && !Motion_IsActive(&motion.slide));
                CHECK(memcmp(blank, oled_pixel_store.pages, sizeof blank) == 0);
            }
        }
        break;
    default: return 1;
    }

    for (unsigned i = 0; i < sizeof oled_pixel_store.before; ++i) {
        CHECK(oled_pixel_store.before[i] == 0xa5);
        CHECK(oled_pixel_store.after[i] == 0x5a);
    }
    return 0;
}
