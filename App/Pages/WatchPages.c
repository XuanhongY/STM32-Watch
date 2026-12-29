#include "WatchPages.h"
#include "WatchApp.h"
#include "UIEvent.h"
#include "UIMainMenu.h"
#include "UIIcons.h"
#include "UIWidgets.h"
#include "UIBrightness.h"
#include "UIScreenOff.h"
#include "UIDateTime.h"
#include "UISystem.h"
#include "ValueEditor.h"
#include "PageManager.h"
#include "ImageStore.h"
#include "W25QXX.h"
#include "OLED_Text.h"
#include "OLED_Timing.h"
#include "BSP_Key.h"
#include "main.h"

static PageManager pages;
static void home_event(const void *event);
static void menu_enter(void);
static void menu_exit(void);
static void menu_event(const void *event);
static bool menu_render(void);
static void gallery_enter(void);
static void gallery_event(const void *event);
static void gallery_update(void);
static bool gallery_render(void);
static void placeholder_event(const void *event);
static bool placeholder_render(void);
static void settings_event(const void *event);
static bool settings_render(void);
static bool settings_detail_render(void);
static void brightness_enter(void);
static void brightness_event(const void *event);
static bool brightness_render(void);
static void screen_off_enter(void);
static void screen_off_event(const void *event);
static bool screen_off_render(void);
static void date_time_enter(void);
static void date_time_event(const void *event);
static bool date_time_render(void);
static void system_enter(void);
static void system_event(const void *event);
static bool system_render(void);
static void reset_enter(void);
static void reset_event(const void *event);
static void reset_update(void);
static bool reset_render(void);
static ResetView reset_view;
static uint32_t reset_done_at;
static const Page reset_page = {.enter = reset_enter, .event = reset_event,
                                .update = reset_update, .render = reset_render};

static const Page home = {.event = home_event};
static const Page menu = {.enter = menu_enter, .exit = menu_exit, .event = menu_event,
                          .render = menu_render};
static const Page gallery = {.enter = gallery_enter, .event = gallery_event,
                             .update = gallery_update, .render = gallery_render};
static const Page placeholder = {.enter = menu_enter, .event = placeholder_event,
                                 .render = placeholder_render};
static const Page settings = {.enter = menu_enter, .event = settings_event,
                              .render = settings_render};
static const Page settings_detail = {.enter = menu_enter, .event = placeholder_event,
                                     .render = settings_detail_render};
static const Page brightness = {.enter = brightness_enter, .event = brightness_event,
                                .render = brightness_render};
static const Page screen_off = {.enter = screen_off_enter, .event = screen_off_event,
                                 .render = screen_off_render};
static const Page date_time = {.enter = date_time_enter, .event = date_time_event,
                                .render = date_time_render};
static const Page system_page = {.enter = system_enter, .event = system_event, .render = system_render};
enum { SETTINGS_DATE_TIME = 1, SETTINGS_BRIGHTNESS = 2, SETTINGS_SCREEN_OFF = 3 };
static const MenuItem settings_items[] = {
    {"Watch Face", 0, false},
    {"Date & Time", SETTINGS_DATE_TIME, false},
    {"Brightness", SETTINGS_BRIGHTNESS, false},
    {"Screen Off", SETTINGS_SCREEN_OFF, false},
    {"System Info", 4, false},
    {"Reset Settings", 5, false}
};
static const MenuDef settings_menu = {
    settings_items, sizeof settings_items / sizeof settings_items[0], MENU_LIST
};
static UIEventGate gate;
static MenuCursor menu_cursor;
static UIMenuMotion menu_motion;
static UIMenuPose menu_previous;
static uint32_t menu_epoch, menu_next_slot;
static bool menu_moving;
static uint8_t frame_regions;
static MenuCursor settings_cursor;
static MenuCursor system_cursor;
static uint8_t system_view;
static uint16_t scanned_images;
static ValueEditor brightness_editor;
static ValueEditor screen_off_editor;
static WatchDateTime date_draft;
static uint8_t date_field;
static uint8_t date_view;
static uint8_t screen_off_index = SETTINGS_TIMEOUT_DEFAULT_INDEX;
static uint8_t brightness_confirmed = SETTINGS_BRIGHTNESS_DEFAULT;
static uint8_t settings_status;
static bool contrast_applied = true;
static bool dirty;
static ImageIndex index;
static ImageReader reader;
static uint16_t picture;
enum { PROBE, SCAN, OPEN, LOAD, READY, EMPTY, OFFLINE, BAD_CRC, BAD_HEADER };
static uint8_t gallery_state;

static bool short_press(const KeyEvent_t *e)
{
    return (e->events & BUTTON_EVENT_SHORT) && !(e->events & BUTTON_EVENT_LONG);
}

static void home_event(const void *event)
{
    if (UIEvent_Map(event) == UI_EVENT_CONFIRM) PageManager_Push(&pages, &menu);
}

static void menu_enter(void) { dirty = true; }

void WatchPages_StopMenuMotion(void)
{
    menu_moving = false;
    Motion_Finish(&menu_motion.slide);
    if (PageManager_Current(&pages) == &menu) dirty = true;
}

static void menu_exit(void) { WatchPages_StopMenuMotion(); }

static void move_cursor(const MenuDef *definition, MenuCursor *cursor,
                        const KeyEvent_t *event, UIEvent action)
{
    if (event->key_id != KEY_ID_UP && event->key_id != KEY_ID_DOWN) return;
    if (short_press(event) || action == UI_EVENT_PREV_REPEAT || action == UI_EVENT_NEXT_REPEAT) {
        if (MenuModel_Move(definition, cursor, event->key_id == KEY_ID_UP ? -1 : 1))
            dirty = true;
    }
}

static void menu_event(const void *event)
{
    const KeyEvent_t *e = event;
    const MenuDef *definition = UIMainMenu_Definition();
    UIEvent action = UIEvent_Map(e);
    if (action == UI_EVENT_BACK) {
        PageManager_BackToHome(&pages);
    } else if (action == UI_EVENT_CONFIRM) {
        const MenuItem *item = MenuModel_Current(definition, &menu_cursor);
        if (!item) return;
        const Page *target = &placeholder;
        if (item->id == UI_ICON_GALLERY) target = &gallery;
        if (item->id == UI_ICON_SETTINGS) target = &settings;
        if (item->id == UI_ICON_SYSTEM) target = &system_page;
        PageManager_Push(&pages, target);
    } else {
        if (e->key_id != KEY_ID_UP && e->key_id != KEY_ID_DOWN) return;
        if (!short_press(e) && action != UI_EVENT_PREV_REPEAT && action != UI_EVENT_NEXT_REPEAT)
            return;
        uint32_t now = HAL_GetTick();
        if (UIMainMenu_Move(&menu_cursor, &menu_motion, e->key_id == KEY_ID_UP ? -1 : 1, now)) {
            if (!menu_moving) {
                menu_epoch = now;
                menu_next_slot = 0;
            }
            menu_moving = true;
        }
    }
}

uint32_t WatchPages_MenuWait(uint32_t now, uint32_t limit_ms)
{
    if (!menu_moving) return limit_ms;
    uint32_t age = now - menu_motion.slide.start_ms;
    if (age >= UI_MENU_DURATION_MS) return 0;
    uint32_t until_end = UI_MENU_DURATION_MS - age;
    uint32_t due = menu_next_slot / UI_MENU_FPS * 1000U +
                   (menu_next_slot % UI_MENU_FPS * 1000U + UI_MENU_FPS - 1U) / UI_MENU_FPS;
    uint32_t elapsed = now - menu_epoch;
    uint32_t wait = due > elapsed ? due - elapsed : 0;
    if (wait > until_end) wait = until_end;
    return wait < limit_ms ? wait : limit_ms;
}

static bool menu_render(void)
{
    uint32_t now = HAL_GetTick();
    if (!dirty && (!menu_moving || WatchPages_MenuWait(now, 100U))) return false;
    bool flush = true;
#ifdef WATCH_UI_TIMING
    uint32_t start = OLED_TimingNow();
#endif
    if (menu_moving) {
        UIMenuPose pose = UIMainMenu_DrawMotion(&menu_cursor, &menu_motion, now);
        if (!dirty) {
            if (pose.phase != menu_previous.phase || pose.card != menu_previous.card)
                frame_regions |= WATCH_FRAME_MENU_ICONS;
            if (pose.label != menu_previous.label) frame_regions |= WATCH_FRAME_MENU_LABEL;
            if (pose.label != menu_previous.label || pose.pill != menu_previous.pill)
                frame_regions |= WATCH_FRAME_MENU_PILL;
            flush = frame_regions != 0;
        }
        menu_previous = pose;
        uint32_t elapsed = now - menu_epoch;
        uint32_t slot = elapsed / 1000U * UI_MENU_FPS + elapsed % 1000U * UI_MENU_FPS / 1000U;
#ifdef WATCH_UI_TIMING
        if (slot > menu_next_slot) watch_ui_timing.menu_missed_frames += slot - menu_next_slot;
#endif
        menu_next_slot = slot + 1U;
        menu_moving = Motion_IsActive(&menu_motion.slide);
    } else {
        if (!UIMainMenu_Draw(&menu_cursor)) return false;
        menu_previous = UIMainMenu_StaticPose(&menu_cursor);
    }
#ifdef WATCH_UI_TIMING
    OLED_TimingRecord(&watch_ui_timing.menu_draw, start, true);
#endif
    dirty = false;
    return flush;
}

static void placeholder_event(const void *event)
{
    if (UIEvent_Map(event) == UI_EVENT_BACK) PageManager_Pop(&pages);
}

static bool placeholder_render(void)
{
    if (!dirty || !UIMainMenu_DrawPlaceholder(&menu_cursor)) return false;
    dirty = false;
    return true;
}

static void settings_event(const void *event)
{
    UIEvent action = UIEvent_Map(event);
    if (action == UI_EVENT_BACK) PageManager_Pop(&pages);
    else if (action == UI_EVENT_CONFIRM) {
        const Page *target = &settings_detail;
        if (settings_cursor.selected == SETTINGS_DATE_TIME) target = &date_time;
        if (settings_cursor.selected == SETTINGS_BRIGHTNESS) target = &brightness;
        if (settings_cursor.selected == SETTINGS_SCREEN_OFF) target = &screen_off;
        if (settings_cursor.selected == 4) target = &system_page;
        if (settings_cursor.selected == 5) target = &reset_page;
        PageManager_Push(&pages, target);
    }
    else move_cursor(&settings_menu, &settings_cursor, event, action);
}

static void reset_enter(void)
{
    reset_view = RESET_CANCEL;
    dirty = true;
}

static void reset_event(const void *event)
{
    if (reset_view == RESET_BUSY || reset_view == RESET_DONE) return;
    const KeyEvent_t *key = event;
    UIEvent action = UIEvent_Map(key);
    if (action == UI_EVENT_BACK || (action == UI_EVENT_CONFIRM && reset_view == RESET_CANCEL)) {
        PageManager_Pop(&pages);
    } else if (action == UI_EVENT_CONFIRM) {
        reset_view = RESET_BUSY;
        dirty = true;
        UIEvent_OnTransition(&gate, key);
        WatchApp_RequestReset();
    } else if (reset_view != RESET_FAILED && short_press(key) &&
               (key->key_id == KEY_ID_UP || key->key_id == KEY_ID_DOWN)) {
        reset_view = reset_view == RESET_CANCEL ? RESET_CONFIRM : RESET_CANCEL;
        dirty = true;
    }
}

void WatchPages_ResetResult(bool success)
{
    reset_view = success ? RESET_DONE : RESET_FAILED;
    reset_done_at = HAL_GetTick();
    dirty = true;
}

static void reset_update(void)
{
    if (reset_view == RESET_DONE && !dirty && HAL_GetTick() - reset_done_at >= 1000U)
        PageManager_Pop(&pages);
}

static bool reset_render(void)
{
    if (!dirty) return false;
    UI_DrawReset(reset_view);
    dirty = false;
    return true;
}

static void system_enter(void)
{
    system_view = SYS_LIST;
    dirty = true;
}

static void system_event(const void *event)
{
    UIEvent action = UIEvent_Map(event);
    if (action == UI_EVENT_BACK && system_view == SYS_LIST) {
        PageManager_Pop(&pages);
    } else if (action == UI_EVENT_BACK || action == UI_EVENT_CONFIRM) {
        if (action == UI_EVENT_BACK) system_view = SYS_LIST;
        else if (system_view == SYS_LIST) system_view = system_cursor.selected;
        else if (system_view == SYS_MEMORY) system_view = SYS_HEAP;
        else if (system_view == SYS_HEAP) system_view = SYS_STACK;
        else if (system_view == SYS_STACK) system_view = SYS_MEMORY;
        UIEvent_OnTransition(&gate, event);
        dirty = true;
    } else if (system_view == SYS_LIST) {
        move_cursor(&system_menu, &system_cursor, event, action);
    }
}

static bool system_render(void)
{
    if (!dirty) return false;
    SystemMetrics metrics = {0};
    if (system_view != SYS_LIST) {
        SystemMetrics_Read(&metrics);
        metrics.images = scanned_images;
        metrics.flash_ready = W25QXX_GetInfo()->recognized != 0;
        metrics.settings = settings_status == SETTINGS_RAM_ONLY ? "RAM ONLY" :
                           settings_status == SETTINGS_SAVING ? "Saving" :
                           SettingsStore_HasRecord() ? "Valid" : "Defaults";
    }
    UISystem_Draw(system_view, system_cursor.selected, &metrics);
    dirty = false;
    return true;
}

static void date_time_enter(void)
{
    date_field = DATE_EDIT_YEAR;
    WatchTimeResult status = WatchApp_ReadTime(&date_draft);
    if (status == WATCH_TIME_VALID) date_view = DATE_VIEW_EDIT;
    else date_view = status == WATCH_TIME_OUT_OF_RANGE ? DATE_VIEW_OUT_OF_RANGE : DATE_VIEW_READ_ERROR;
    dirty = true;
}

static void date_time_confirm(void)
{
    if (date_view == DATE_VIEW_READ_ERROR) {
        date_time_enter();
    } else if (date_view == DATE_VIEW_OUT_OF_RANGE) {
        /* An explicit user action starts a fresh draft for an invalid counter. */
        date_draft = (WatchDateTime){WATCH_YEAR_MIN, 1, 1, 0, 0, 0};
        date_view = DATE_VIEW_EDIT;
        dirty = true;
    } else if (date_field < DATE_EDIT_CONFIRM) {
        ++date_field;
        dirty = true;
    } else if (WatchApp_CommitTime(&date_draft)) {
        PageManager_Pop(&pages);
    } else {
        date_view = DATE_VIEW_WRITE_ERROR;
        dirty = true;
    }
}

static void date_time_event(const void *event)
{
    const KeyEvent_t *key = event;
    UIEvent action = UIEvent_Map(key);
    if (action == UI_EVENT_BACK) {
        PageManager_Pop(&pages);
    } else if (action == UI_EVENT_CONFIRM) {
        date_time_confirm();
    } else if (date_view == DATE_VIEW_EDIT && key->key_id <= KEY_ID_DOWN &&
               (short_press(key) || action == UI_EVENT_PREV_REPEAT ||
                action == UI_EVENT_NEXT_REPEAT)) {
        if (DateTimeEditor_Adjust(&date_draft, (DateTimeField)date_field, key->key_id == KEY_ID_UP))
            dirty = true;
    }
}

static bool date_time_render(void)
{
    if (!dirty) return false;
    UIDateTime_Draw(&date_draft, (DateTimeField)date_field, (DateTimeView)date_view);
    dirty = false;
    return true;
}

uint16_t WatchPages_ScreenOffSeconds(void)
{
    return settings_timeout_options[screen_off_index];
}

WatchSettings WatchPages_ConfirmedSettings(void)
{
    return (WatchSettings){brightness_confirmed, settings_timeout_options[screen_off_index]};
}

void WatchPages_RestoreSettings(WatchSettings saved)
{
    for (unsigned i = 0; i < SETTINGS_TIMEOUT_COUNT; ++i) {
        if (settings_timeout_options[i] == saved.screen_off_seconds) {
            screen_off_index = (uint8_t)i;
            break;
        }
    }
    brightness_confirmed = saved.brightness;
}

void WatchPages_SettingsStatus(SettingsStatus status)
{
    if (settings_status == (uint8_t)status) return;
    settings_status = (uint8_t)status;
    if (PageManager_Current(&pages) == &settings) dirty = true;
}

static void screen_off_enter(void)
{
    ValueEditor_Begin(&screen_off_editor, 0, SETTINGS_TIMEOUT_COUNT - 1U, 1,
                      screen_off_index, VALUE_CLAMP);
    dirty = true;
}

static void screen_off_event(const void *event)
{
    const KeyEvent_t *key = event;
    UIEvent action = UIEvent_Map(key);
    int32_t value;
    if (action == UI_EVENT_BACK) {
        if (ValueEditor_Cancel(&screen_off_editor, &value)) PageManager_Pop(&pages);
    } else if (action == UI_EVENT_CONFIRM) {
        if (ValueEditor_Confirm(&screen_off_editor, &value)) {
            if (screen_off_index != value) {
                screen_off_index = (uint8_t)value;
                WatchApp_SettingsChanged();
            }
            PageManager_Pop(&pages);
        }
    } else if (short_press(key) || action == UI_EVENT_PREV_REPEAT || action == UI_EVENT_NEXT_REPEAT) {
        if (key->key_id == KEY_ID_UP && ValueEditor_Increase(&screen_off_editor)) dirty = true;
        if (key->key_id == KEY_ID_DOWN && ValueEditor_Decrease(&screen_off_editor)) dirty = true;
    }
}

static bool screen_off_render(void)
{
    int32_t value;
    if (!dirty || !ValueEditor_GetValue(&screen_off_editor, &value)) return false;
    UIScreenOff_Draw(settings_timeout_options[value]);
    dirty = false;
    return true;
}

static void brightness_enter(void)
{
    ValueEditor_Begin(&brightness_editor, 5, 100, 5, brightness_confirmed, VALUE_CLAMP);
    dirty = true;
}

static void brightness_event(const void *event)
{
    const KeyEvent_t *key = event;
    UIEvent action = UIEvent_Map(key);
    int32_t value;
    if (action == UI_EVENT_BACK) {
        if (ValueEditor_Cancel(&brightness_editor, &value)) PageManager_Pop(&pages);
    } else if (action == UI_EVENT_CONFIRM) {
        if (contrast_applied && ValueEditor_Confirm(&brightness_editor, &value)) {
            if (brightness_confirmed != value) {
                brightness_confirmed = (uint8_t)value;
                WatchApp_SettingsChanged();
            }
            PageManager_Pop(&pages);
        }
    } else if (short_press(key) || action == UI_EVENT_PREV_REPEAT || action == UI_EVENT_NEXT_REPEAT) {
        bool changed = key->key_id == KEY_ID_UP ? ValueEditor_Increase(&brightness_editor) :
                       key->key_id == KEY_ID_DOWN ? ValueEditor_Decrease(&brightness_editor) : false;
        if (changed) { contrast_applied = false; dirty = true; }
    }
}

uint8_t WatchPages_BrightnessTarget(void)
{
    int32_t value;
    return ValueEditor_GetValue(&brightness_editor, &value) ? (uint8_t)value : brightness_confirmed;
}

void WatchPages_ContrastResult(bool applied)
{
    if (contrast_applied != applied) {
        contrast_applied = applied;
        if (PageManager_Current(&pages) == &brightness) dirty = true;
    }
}

static bool brightness_render(void)
{
    if (!dirty) return false;
    UIBrightness_Draw(WatchPages_BrightnessTarget(), contrast_applied);
    dirty = false;
    return true;
}

static bool settings_render(void)
{
    if (!dirty) return false;
    OLED_Clear();
    for (unsigned row = 0; row < MENU_VISIBLE_ROWS; ++row) {
        unsigned index_in_menu = (unsigned)settings_cursor.first + row;
        if (index_in_menu >= settings_menu.count) break;
        UI_DrawListItem((int16_t)(UI_ROW_HEIGHT * row), settings_items[index_in_menu].label,
                        index_in_menu == settings_cursor.selected);
        unsigned badge_row = settings_cursor.first == SETTINGS_BRIGHTNESS ? 2U : 0U;
        if (row == badge_row && settings_status != SETTINGS_STORED) {
            uint8_t ink = index_in_menu == settings_cursor.selected ? OLED_BLACK : OLED_WHITE;
            OLED_DrawString(74, (int16_t)(4 + UI_ROW_HEIGHT * row),
                            settings_status == SETTINGS_SAVING ? "SAVING" : "RAM ONLY", ink);
        }
        if (index_in_menu == SETTINGS_BRIGHTNESS) {
            uint8_t color = index_in_menu == settings_cursor.selected ? OLED_BLACK : OLED_WHITE;
            int digits = brightness_confirmed >= 100 ? 3 : (brightness_confirmed >= 10 ? 2 : 1);
            int16_t value_x = (int16_t)(110 - digits * OLED_CHAR_WIDTH);
            OLED_DrawUInt(value_x, (int16_t)(UI_ROW_HEIGHT * row + 4), brightness_confirmed, 1, color);
            OLED_DrawChar(110, (int16_t)(UI_ROW_HEIGHT * row + 4), '%', color);
        } else if (index_in_menu == SETTINGS_SCREEN_OFF) {
            uint8_t color = index_in_menu == settings_cursor.selected ? OLED_BLACK : OLED_WHITE;
            int16_t y = (int16_t)(UI_ROW_HEIGHT * row + 4);
            uint16_t seconds = WatchPages_ScreenOffSeconds();
            if (!seconds) OLED_DrawString(86, y, "Never", color);
            else {
                int digits = seconds >= 100 ? 3 : (seconds >= 10 ? 2 : 1);
                OLED_DrawUInt((int16_t)(110 - digits * OLED_CHAR_WIDTH), y, seconds, 1, color);
                OLED_DrawChar(110, y, 's', color);
            }
        }
    }
    dirty = false;
    return true;
}

static bool settings_detail_render(void)
{
    if (!dirty) return false;
    const MenuItem *item = MenuModel_Current(&settings_menu, &settings_cursor);
    if (!item) return false;
    UI_DrawFeaturePlaceholder(UI_ICON_SETTINGS, item->label);
    dirty = false;
    return true;
}

static void gallery_enter(void)
{
    index = (ImageIndex){0};
    picture = IMAGE_NO_SLOT;
    gallery_state = PROBE;
    dirty = true;
}

static void gallery_event(const void *event)
{
    const KeyEvent_t *e = event;
    if (e->key_id == KEY_ID_OK && (e->events & BUTTON_EVENT_LONG)) {
        PageManager_Pop(&pages);
        return;
    }
    if (e->key_id == KEY_ID_OK || !short_press(e) || picture == IMAGE_NO_SLOT ||
        gallery_state == OFFLINE) return;
    uint16_t next = e->key_id == KEY_ID_UP ? ImageStore_FindPrevious(&index, picture)
                                           : ImageStore_FindNext(&index, picture);
    if (next == picture || next == IMAGE_NO_SLOT) return;
    picture = next;
    gallery_state = OPEN;
    dirty = false;
}

static void gallery_error(ImageResult result)
{
    if (result == IMAGE_BAD_HEADER) gallery_state = BAD_HEADER;
    else if (result == IMAGE_BAD_CRC) gallery_state = BAD_CRC;
    else gallery_state = OFFLINE;
    dirty = true;
}

static void gallery_update(void)
{
    if (gallery_state == PROBE) {
        if (W25QXX_Init() != W25QXX_OK) gallery_error(IMAGE_OFFLINE);
        else gallery_state = SCAN;
    } else if (gallery_state == SCAN) {
        uint32_t started = HAL_GetTick();
        for (unsigned i = 0; i < 8; ++i) {
            ImageResult result = ImageStore_Scan(&index);
            if (result == IMAGE_PENDING) {
                if (HAL_GetTick() - started >= 2U) break;
                continue;
            }
            if (result == IMAGE_OK) {
                scanned_images = 0;
                for (unsigned j = 0; j < sizeof index.candidates; ++j)
                    for (uint8_t bits = index.candidates[j]; bits; bits &= (uint8_t)(bits - 1U))
                        ++scanned_images;
                picture = ImageStore_FindNext(&index, IMAGE_NO_SLOT);
                if (picture != IMAGE_NO_SLOT) {
                    gallery_state = OPEN;
                    dirty = false;
                } else {
                    gallery_state = index.damaged ? BAD_HEADER : EMPTY;
                    dirty = true;
                }
            } else gallery_error(result);
            break;
        }
    } else if (gallery_state == OPEN) {
        ImageResult result = ImageStore_Open(picture, &reader);
        if (result == IMAGE_OK) gallery_state = LOAD;
        else gallery_error(result);
    } else if (gallery_state == LOAD) {
        uint8_t page[IMAGE_WIDTH];
        uint8_t position = reader.page;
        ImageResult result = ImageStore_LoadPage(&reader, page);
        if (result == IMAGE_OK || result == IMAGE_PENDING) {
            OLED_SetPage(position, page);
            if (result == IMAGE_OK) {
                gallery_state = READY;
                dirty = true;
            }
        } else gallery_error(result);
    }
}

static bool gallery_render(void)
{
    if (!dirty || gallery_state == OPEN || gallery_state == LOAD) return false;
    dirty = false;
    if (gallery_state == READY) return true;
    const char *message = "Scanning...";
    if (gallery_state == EMPTY) message = "No pictures";
    if (gallery_state == OFFLINE) message = "Flash offline";
    if (gallery_state == BAD_CRC) message = "Image CRC error";
    if (gallery_state == BAD_HEADER) message = "Bad image header";
    OLED_Clear();
    OLED_DrawString(8, 5, "GALLERY", OLED_WHITE);
    OLED_DrawString(8, 27, message, OLED_WHITE);
    OLED_DrawString(8, 56, "Hold OK: back", OLED_WHITE);
    return true;
}

void WatchPages_Init(void)
{
    MenuModel_Init(UIMainMenu_Definition(), &menu_cursor);
    menu_motion = (UIMenuMotion){0};
    menu_moving = false;
    MenuModel_Init(&settings_menu, &settings_cursor);
    MenuModel_Init(&system_menu, &system_cursor);
    scanned_images = UINT16_MAX;
    brightness_confirmed = SETTINGS_BRIGHTNESS_DEFAULT;
    brightness_editor = (ValueEditor){0};
    screen_off_index = SETTINGS_TIMEOUT_DEFAULT_INDEX;
    screen_off_editor = (ValueEditor){0};
    settings_status = SETTINGS_STORED;
    contrast_applied = true;
    gate = (UIEventGate){0};
    PageManager_Init(&pages, &home);
}

bool WatchPages_IsHome(void)
{
    return PageManager_Current(&pages) == &home;
}

bool WatchPages_Event(const KeyEvent_t *event)
{
    if (!UIEvent_Accept(&gate, event)) return false;
    const Page *previous = PageManager_Current(&pages);
    PageManager_Event(&pages, event);
    if (PageManager_Current(&pages) == previous) return false;
    UIEvent_OnTransition(&gate, event);
    return true;
}

void WatchPages_Update(void) { PageManager_Update(&pages); }
bool WatchPages_Render(void)
{
    frame_regions = 0;
    return PageManager_Render(&pages);
}
uint8_t WatchPages_FrameRegions(void) { return frame_regions; }
void WatchPages_RetryRender(void)
{
    WatchPages_StopMenuMotion();
    dirty = true;
}

void WatchPages_DisplayReset(void)
{
    WatchPages_StopMenuMotion();
    if (PageManager_Current(&pages) == &gallery &&
        (gallery_state == LOAD || gallery_state == READY)) gallery_state = OPEN;
    dirty = true;
}

bool WatchPages_HasWork(void)
{
    return PageManager_Current(&pages) == &gallery && gallery_state <= LOAD;
}
