#include "OLED_PixelStore.h"
#include "OLED_Text.h"
#include "UIIcons.h"
#include "UIMainMenu.h"
#include "UIList.h"
#include "UIPageSlide.h"
#include "WatchFace.h"
#include "OLED.h"
#include "UIWidgets.h"
#include "UIBrightness.h"
#include "UIScreenOff.h"
#include "UIDateTime.h"
#include "UISystem.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* WatchFace_Update is linked with the renderer. Preview paths only draw to RAM. */
HAL_StatusTypeDef OLED_Update(void) { return HAL_ERROR; }
HAL_StatusTypeDef OLED_UpdateArea(int16_t x, int16_t y, int16_t w, int16_t h)
{
    (void)x; (void)y; (void)w; (void)h;
    return HAL_ERROR;
}

static void basic(void)
{
    static const uint8_t cat[] = {62, 126, 236, 184, 184, 236, 126, 62};
    OLED_DrawString(4, 2, "PIXEL PRIMITIVES", OLED_WHITE);
    OLED_DrawHLine(4, 13, 120, OLED_WHITE);
    OLED_DrawRectangle(9, 23, 27, 19, OLED_WHITE);
    OLED_DrawLine(9, 41, 35, 23, OLED_WHITE);
    OLED_FillCircle(62, 32, 11, OLED_WHITE);
    OLED_FillCircle(62, 32, 4, OLED_BLACK);
    OLED_DrawRoundRect(90, 20, 24, 24, UI_ROW_RADIUS, OLED_WHITE);
    OLED_DrawBitmap(98, 28, 8, 8, cat, sizeof cat, OLED_WHITE);
    OLED_DrawString(5, 53, "LINES", OLED_WHITE);
    OLED_DrawString(49, 53, "DOTS", OLED_WHITE);
    OLED_DrawString(84, 53, "BITMAP", OLED_WHITE);
}

static void corners(void)
{
    static const int16_t radius[] = {0, 2, 4, UI_CARD_RADIUS};
    OLED_DrawString(4, 2, "ROUND CORNERS", OLED_WHITE);
    for (int i = 0; i < 4; ++i) {
        int16_t x = (int16_t)(3 + 31 * i);
        OLED_DrawRoundRect(x, 16, 27, 16, radius[i], OLED_WHITE);
        OLED_FillRoundRect(x, 36, 27, 16, radius[i], OLED_WHITE);
        OLED_DrawUInt((int16_t)(x + 11), 55, (uint32_t)radius[i], 1, OLED_WHITE);
    }
}

static void text_sample(void)
{
    OLED_DrawString(4, 2, "INVERTED TEXT", OLED_WHITE);
    OLED_DrawString(10, 17, "White on black", OLED_WHITE);
    OLED_FillRoundRect(4, 31, 120, 28, UI_CARD_RADIUS, OLED_WHITE);
    OLED_DrawString(10, 41, "Black on white", OLED_BLACK);
    OLED_DrawHLine(106, 44, 7, OLED_BLACK);
    OLED_DrawVLine(109, 41, 7, OLED_BLACK);
    OLED_DrawPixel(116, 48, OLED_BLACK);
}

static void list(void)
{
    UI_DrawListItem(0, "Watch face", false);
    UI_DrawListItem(UI_ROW_HEIGHT, "Brightness", true);
    UI_DrawListItem(2 * UI_ROW_HEIGHT, "Screen off", false);
    UI_DrawListItem(3 * UI_ROW_HEIGHT, "Date & time", false);
}

static void indicator(void)
{
    OLED_DrawString(4, 2, "PAGE INDICATOR", OLED_WHITE);
    UI_DrawPageIndicator(20, 6, 0);
    UI_DrawPageIndicator(36, 6, 2);
    UI_DrawPageIndicator(52, 6, 5);
}

static bool export_frame(const char *directory, const char *name)
{
    char path[512];
    int n = snprintf(path, sizeof path, "%s/%s.bin", directory, name);
    if (n < 0 || (size_t)n >= sizeof path) return false;
    FILE *file = fopen(path, "wb");
    if (!file) {
        perror(path);
        return false;
    }
    size_t written = fwrite(oled_pixel_store.pages, 1, sizeof oled_pixel_store.pages, file);
    return fclose(file) == 0 && written == sizeof oled_pixel_store.pages;
}

static bool export_main_menu(const char *directory)
{
    static const char *const sheet_names[] = {
        "icons-main", "icons-main-inverted", "icons-side", "icons-side-inverted"
    };
    const MenuDef *menu = UIMainMenu_Definition();
    for (unsigned sheet = 0; sheet < 4; ++sheet) {
        bool inverted = (sheet % 2) != 0;
        UIIconSize size = sheet < 2 ? UI_ICON_MAIN : UI_ICON_SIDE;
        if (inverted) OLED_Fill();
        else OLED_Clear();
        for (unsigned i = 0; i < menu->count; ++i) {
            int16_t x = (int16_t)(4 + (int)(i % 3) * 40 + (40 - (int)size) / 2);
            int16_t y = (int16_t)(2 + (int)(i / 3) * 30 + (30 - (int)size) / 2);
            if (!UIIcon_Draw((UIIconId)menu->items[i].id, size, x, y, inverted)) return false;
        }
        if (!export_frame(directory, sheet_names[sheet])) return false;
    }

    OLED_Clear();
    OLED_DrawString(4, 5, "PIXELSOFT DETAILS", OLED_WHITE);
    OLED_FillRectangle(3, 36, 122, 24, OLED_WHITE);
    for (unsigned id = 0; id < UI_DECOR_COUNT; ++id) {
        int16_t x = (int16_t)(8 + 17 * id);
        if (!UIDecoration_Draw((UIDecoration)id, x, 23, false) ||
            !UIDecoration_Draw((UIDecoration)id, x, 44, true)) return false;
    }
    if (!export_frame(directory, "decorations")) return false;

    for (int layout = UI_LAYOUT_CLASSIC; layout <= UI_LAYOUT_FOCUS; ++layout) {
        MenuCursor cursor;
        if (!MenuModel_Init(menu, &cursor)) return false;
        for (unsigned i = 0; i < menu->count; ++i) {
            char name[40];
            const MenuItem *item = MenuModel_Current(menu, &cursor);
            if (!item ||
                !UIMainMenu_DrawPreview(&cursor, (UILayout)layout)) return false;
            int n = snprintf(name, sizeof name, "menu-%c-%02u-%s", 'a' + layout, i + 1, item->label);
            if (n < 0 || (size_t)n >= sizeof name || !export_frame(directory, name)) return false;
            if (!MenuModel_Move(menu, &cursor, 1)) return false;
        }
    }
    return true;
}

static bool export_golden_frame(const char *directory, const char *name, bool animated)
{
    const MenuDef *menu = UIMainMenu_Definition();
    MenuCursor cursor;
    if (!MenuModel_Init(menu, &cursor)) return false;
    for (unsigned i = 0; i < menu->count; ++i) {
        char candidate[40];
        const MenuItem *item = MenuModel_Current(menu, &cursor);
        if (!item) return false;
        int n = snprintf(candidate, sizeof candidate, "menu-b-%02u-%s", i + 1, item->label);
        if (n < 0 || (size_t)n >= sizeof candidate) return false;
        if (strcmp(candidate, name) == 0 && animated) {
            UIMenuMotion motion = {0};
            MenuCursor previous = cursor;
            if (!MenuModel_Move(menu, &previous, -1) ||
                !UIMainMenu_Move(&previous, &motion, 1, 0)) return false;
            UIMainMenu_DrawMotion(&previous, &motion, UI_MENU_DURATION_MS / 2);
            UIMainMenu_DrawMotion(&previous, &motion, UI_MENU_DURATION_MS);
            return export_frame(directory, candidate);
        }
        if (strcmp(candidate, name) == 0)
            return UIMainMenu_Draw(&cursor) && export_frame(directory, candidate);
        if (!MenuModel_Move(menu, &cursor, 1)) return false;
    }
    return false;
}

static bool export_menu_motion(const char *directory, unsigned fps)
{
    if (fps != 30 && fps != 40) return false;
    const struct { unsigned ms; int direction; } inputs[] = {
        {100, 1}, {400, 1}, {700, 1}, {1000, 1}, {1300, 1}, {1600, 1},
        {1900, -1}, {2200, -1}, {2250, -1}, {2300, 1}, {2350, -1}
    };
    unsigned input = 0;
    UIMenuMotion motion = {0};
    MenuCursor cursor = {0};
    for (unsigned i = 0; i <= fps * 5 / 2; ++i) {
        unsigned now = i * 1000 / fps;
        while (input < sizeof inputs / sizeof inputs[0] && inputs[input].ms <= now) {
            if (!UIMainMenu_Move(&cursor, &motion, inputs[input].direction, inputs[input].ms))
                return false;
            ++input;
        }
        UIMainMenu_DrawMotion(&cursor, &motion, now);
        char name[16];
        int n = snprintf(name, sizeof name, "%04u", now);
        if (n < 0 || (size_t)n >= sizeof name || !export_frame(directory, name)) return false;
    }
    return true;
}

static bool export_list_motion(const char *directory, unsigned fps)
{
    if (fps != 30 && fps != 40) return false;
    const struct { unsigned ms; int direction; } inputs[] = {
        {150, 1}, {375, -1}, {600, 1}, {825, 1}, {1050, 1}, {1275, 1}, {1530, 1},
        {1785, -1}, {1995, -1}, {2205, -1}, {2415, -1},
        {2640, 1}, {2690, 1}, {2740, 1}, {2790, -1}, {2840, -1}
    };
    const UISettingsValues values = {65, 30, NULL};
    unsigned input = 0;
    UIListMotion motion = {0};
    MenuCursor cursor = {0};
    for (unsigned i = 0; i <= fps * 33 / 10; ++i) {
        unsigned now = i * 1000 / fps;
        while (input < sizeof inputs / sizeof inputs[0] && inputs[input].ms <= now) {
            if (!UIList_Move(&motion, &settings_menu, &cursor, inputs[input].direction, inputs[input].ms))
                return false;
            ++input;
        }
        UISettingsList_Draw(&settings_menu, &cursor, &motion, now, &values);
        char name[16];
        int n = snprintf(name, sizeof name, "%04u", now);
        if (n < 0 || (size_t)n >= sizeof name || !export_frame(directory, name)) return false;
    }
    return true;
}

typedef enum { PREVIEW_FACE, PREVIEW_MENU, PREVIEW_SETTINGS, PREVIEW_BRIGHTNESS } PreviewPage;

static void paint_transition(const void *data)
{
    switch (*(const PreviewPage *)data) {
    case PREVIEW_FACE: {
        const WatchDateTime time = {2026, 12, 29, 10, 9, 42};
        WatchFace_Draw(&time);
        break;
    }
    case PREVIEW_MENU: {
        const MenuCursor cursor = {UI_ICON_SETTINGS, 0};
        UIMainMenu_Draw(&cursor);
        break;
    }
    case PREVIEW_SETTINGS: {
        const MenuCursor cursor = {SETTINGS_BRIGHTNESS, 0};
        const UISettingsValues values = {65, 30, NULL};
        UISettingsList_Draw(&settings_menu, &cursor, NULL, 0, &values);
        break;
    }
    case PREVIEW_BRIGHTNESS:
        UIBrightness_Draw(65, true);
        break;
    }
}

static bool export_page_slide(const char *directory, const char *scene)
{
    PreviewPage from, to;
    if (!strcmp(scene, "face-menu")) {
        from = PREVIEW_FACE; to = PREVIEW_MENU;
    } else if (!strcmp(scene, "menu-settings")) {
        from = PREVIEW_MENU; to = PREVIEW_SETTINGS;
    } else if (!strcmp(scene, "settings-brightness")) {
        from = PREVIEW_SETTINGS; to = PREVIEW_BRIGHTNESS;
    } else return false;

    UIPageSlide slide = {0};
    PreviewPage current = from;
    paint_transition(&current);
    for (unsigned frame = 0; frame <= 39; ++frame) {
        unsigned now = frame * 1000U / 30U;
        if (frame == 6 || (frame == 23 && from != PREVIEW_FACE)) {
            current = frame == 6 ? to : from;
            UIPageSlide_Start(&slide, now, frame == 6);
        }
        if (Motion_IsActive(&slide.position))
            UIPageSlide_Draw(&slide, now, paint_transition, &current);
        if (!Motion_IsActive(&slide.position)) paint_transition(&current);
        char name[16];
        int n = snprintf(name, sizeof name, "%04u", now);
        if (n < 0 || (size_t)n >= sizeof name || !export_frame(directory, name)) return false;
    }
    return true;
}

static bool export_micro(const char *directory, bool star)
{
    Motion bar = {0};
    MenuCursor cursor = {0};
    uint8_t from = 45, target = 45;
    for (unsigned frame = 0; frame <= 18; ++frame) {
        uint32_t now = frame * 1000U / 30U;
        if (star) {
            UIMainMenu_Draw(&cursor);
            UIMainMenu_DrawStar(UIMainMenu_StarPhase(2900U + now));
        } else {
            uint8_t next = frame == 3 ? 55 : frame == 5 ? 65 : frame == 7 ? 50 : target;
            if (next != target) {
                if (!Motion_IsActive(&bar) || now - bar.start_ms >= 60) from = target;
                UIBrightness_MoveBar(&bar, target, next, now);
                target = next;
            }
            if (Motion_IsActive(&bar)) {
                uint16_t value = (uint16_t)Motion_Update(&bar, now);
                UIBrightness_DrawFrame(target, true, value);
                UIBrightness_Roll(from, target, now - bar.start_ms);
            } else {
                UIBrightness_Draw(target, true);
            }
        }
        char name[16];
        int n = snprintf(name, sizeof name, "%04lu", (unsigned long)now);
        if (n < 0 || (size_t)n >= sizeof name || !export_frame(directory, name)) return false;
    }
    return true;
}

static bool export_about(const char *directory)
{
    static const char *const names[] = {"device-version", "memory", "storage", "heap", "stack"};
    const SystemMetrics sample = {72, 35072, 65536, 13568, 20480, 2800, 2700, 480, 384,
                                  "v0.5.0", "a1b2c3d4", "Modified", "Release", 1, true, "Valid"};
    const MenuCursor cursor = {SYS_DEVICE_VERSION, 0};
    UIList_Draw(&about_menu, &cursor, NULL, 0, NULL, NULL);
    if (!export_frame(directory, "about-list")) return false;
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; ++i) {
        UISystem_Draw(i, &sample);
        if (!export_frame(directory, names[i])) return false;
    }
    return true;
}

static bool export_product_menu(const char *directory)
{
    const MenuDef *menu = UIMainMenu_Definition();
    MenuCursor cursor;
    if (!MenuModel_Init(menu, &cursor)) return false;
    for (unsigned i = 0; i < menu->count; ++i) {
        char name[40];
        const MenuItem *item = MenuModel_Current(menu, &cursor);
        if (!item) return false;
        int n = snprintf(name, sizeof name, "menu-b-%02u-%s", i + 1, item->label);
        if (n < 0 || (size_t)n >= sizeof name || !UIMainMenu_Draw(&cursor) ||
            !export_frame(directory, name) || !MenuModel_Move(menu, &cursor, 1)) return false;
    }
    OLED_Clear();
    OLED_DrawString(10, 5, "24px", OLED_WHITE);
    OLED_DrawString(43, 5, "16px", OLED_WHITE);
    OLED_FillRoundRect(67, 0, 61, 48, 7, OLED_WHITE);
    OLED_DrawString(73, 5, "24px", OLED_BLACK);
    OLED_DrawString(102, 5, "16px", OLED_BLACK);
    if (!UIIcon_Draw(UI_ICON_PET, UI_ICON_MAIN, 10, 19, false) ||
        !UIIcon_Draw(UI_ICON_PET, UI_ICON_SIDE, 46, 23, false) ||
        !UIIcon_Draw(UI_ICON_PET, UI_ICON_MAIN, 72, 19, true) ||
        !UIIcon_Draw(UI_ICON_PET, UI_ICON_SIDE, 104, 23, true) ||
        !export_frame(directory, "pet-icons")) return false;

    const UISettingsValues values = {50, 30, NULL};
    UISettingsList_Draw(&settings_menu, &(MenuCursor){SETTINGS_BRIGHTNESS, 0}, NULL, 0, &values);
    if (!export_frame(directory, "settings-top")) return false;
    UISettingsList_Draw(&settings_menu, &(MenuCursor){SETTINGS_ABOUT, 2}, NULL, 0, &values);
    return export_frame(directory, "settings-about") && export_about(directory);
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*draw)(void);
    } samples[] = {
        {"primitives", basic}, {"round-corners", corners}, {"inverted-text", text_sample},
        {"selected-list", list}, {"page-indicator", indicator}
    };
    if (argc == 3 && strcmp(argv[2], "--reset") == 0) {
        static const char *const names[] = {"cancel", "reset", "resetting", "done", "failed"};
        for (unsigned i = 0; i < sizeof names / sizeof names[0]; ++i) {
            UI_DrawReset((ResetView)i);
            if (!export_frame(argv[1], names[i])) return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }
    if (argc == 3 && strcmp(argv[2], "--about") == 0)
        return export_about(argv[1]) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 3 && strcmp(argv[2], "--product-menu") == 0)
        return export_product_menu(argv[1]) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 3 && strcmp(argv[2], "--date-time") == 0) {
        static const char *const names[] = {"year", "month", "day", "hour", "minute", "second", "confirm"};
        const WatchDateTime example = {2028, 2, 29, 23, 58, 45};
        for (unsigned i = 0; i < sizeof names / sizeof names[0]; ++i) {
            UIDateTime_Draw(&example, (DateTimeField)i, DATE_VIEW_EDIT);
            if (!export_frame(argv[1], names[i])) return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }
    if (argc == 3 && strcmp(argv[2], "--screen-off") == 0) {
        static const uint16_t values[] = {5, 30, 120, 0};
        static const char *const names[] = {"screen-off-005", "screen-off-030",
                                           "screen-off-120", "screen-off-never"};
        for (unsigned i = 0; i < sizeof values / sizeof values[0]; ++i) {
            UIScreenOff_Draw(values[i]);
            if (!export_frame(argv[1], names[i])) return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }
    if (argc == 3 && strcmp(argv[2], "--brightness") == 0) {
        static const uint8_t levels[] = {5, 25, 50, 75, 100};
        for (unsigned i = 0; i < sizeof levels / sizeof levels[0]; ++i) {
            char name[20];
            int n = snprintf(name, sizeof name, "brightness-%03u", (unsigned)levels[i]);
            if (n < 0 || (size_t)n >= sizeof name) return EXIT_FAILURE;
            UIBrightness_Draw(levels[i], true);
            if (!export_frame(argv[1], name)) return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }
    if (argc == 4 && strcmp(argv[2], "--golden-frame") == 0)
        return export_golden_frame(argv[1], argv[3], false) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 4 && strcmp(argv[2], "--motion-golden") == 0)
        return export_golden_frame(argv[1], argv[3], true) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 4 && strcmp(argv[2], "--menu-motion") == 0)
        return export_menu_motion(argv[1], (unsigned)atoi(argv[3])) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 4 && strcmp(argv[2], "--list-motion") == 0)
        return export_list_motion(argv[1], (unsigned)atoi(argv[3])) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 4 && strcmp(argv[2], "--page-slide") == 0)
        return export_page_slide(argv[1], argv[3]) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 4 && strcmp(argv[2], "--micro") == 0)
        return export_micro(argv[1], strcmp(argv[3], "starlight") == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 3 && strcmp(argv[2], "--placeholder") == 0) {
        const MenuCursor cursor = {2, 0};
        return UIMainMenu_DrawPlaceholder(&cursor) && export_frame(argv[1], "placeholder-games")
            ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (argc == 3 && strcmp(argv[2], "--ui2b") == 0)
        return export_main_menu(argv[1]) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc != 2) return EXIT_FAILURE;
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; ++i) {
        OLED_Clear();
        samples[i].draw();
        if (!export_frame(argv[1], samples[i].name)) return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
