#include "WatchPages.h"
#include "WatchApp.h"
#include "UIEvent.h"
#include "UIMainMenu.h"
#include "UIIcons.h"
#include "UIWidgets.h"
#include "UIList.h"
#include "UIPageSlide.h"
#include "WatchFace.h"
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
static void list_exit(void);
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
static void brightness_exit(void);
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
static const Page settings = {.enter = menu_enter, .exit = list_exit, .event = settings_event,
                              .render = settings_render};
static const Page settings_detail = {.enter = menu_enter, .event = placeholder_event,
                                     .render = settings_detail_render};
static const Page brightness = {.enter = brightness_enter, .exit = brightness_exit, .event = brightness_event,
                                .render = brightness_render};
static const Page screen_off = {.enter = screen_off_enter, .event = screen_off_event,
                                 .render = screen_off_render};
static const Page date_time = {.enter = date_time_enter, .event = date_time_event,
                                .render = date_time_render};
static const Page system_page = {.enter = system_enter, .exit = list_exit, .event = system_event,
                                .render = system_render};
static UIEventGate gate;
static MenuCursor menu_cursor;
static UIMenuMotion menu_motion;
static UIMenuPose menu_previous;
static uint32_t menu_epoch, menu_next_slot;
static bool menu_moving;
static UIListMotion list_motion;
static bool list_moving;
static UIPageSlide page_slide;
static Motion brightness_bar;
static uint8_t roll_from;
static uint32_t star_epoch;
static uint8_t star_phase;
static bool frame_ready;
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
    list_exit();
    Motion_Finish(&page_slide.position);
    brightness_exit();
    frame_ready = false;
    const Page *current = PageManager_Current(&pages);
    if (current == &menu || current == &settings || current == &system_page) dirty = true;
}

static void menu_exit(void)
{
    Motion_Finish(&menu_motion.slide);
    menu_moving = false;
}

static void list_exit(void)
{
    list_moving = false;
    Motion_Finish(&list_motion.progress);
}

static void move_cursor(const MenuDef *definition, MenuCursor *cursor,
                        const KeyEvent_t *event, UIEvent action)
{
    if (event->key_id != KEY_ID_UP && event->key_id != KEY_ID_DOWN) return;
    if (short_press(event) || action == UI_EVENT_PREV_REPEAT || action == UI_EVENT_NEXT_REPEAT) {
        int direction = event->key_id == KEY_ID_UP ? -1 : 1;
        if (WatchPages_Sliding()) {
            if (MenuModel_Move(definition, cursor, direction)) dirty = true;
            return;
        }
        uint32_t now = HAL_GetTick();
        if (UIList_Move(&list_motion, definition, cursor, direction, now)) {
            if (!list_moving) {
                menu_epoch = now;
                menu_next_slot = 0;
            }
            list_moving = true;
        }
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
        int direction = e->key_id == KEY_ID_UP ? -1 : 1;
        if (WatchPages_Sliding()) {
            if (MenuModel_Move(definition, &menu_cursor, direction)) dirty = true;
            return;
        }
        uint32_t now = HAL_GetTick();
        if (UIMainMenu_Move(&menu_cursor, &menu_motion, direction, now)) {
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
    if (!menu_moving && !list_moving && !WatchPages_Sliding() && !Motion_IsActive(&brightness_bar))
        return limit_ms;
    const Motion *segment = WatchPages_Sliding() ? &page_slide.position :
                            list_moving ? &list_motion.progress :
                            menu_moving ? &menu_motion.slide : &brightness_bar;
    uint32_t age = now - segment->start_ms;
    if (age >= segment->duration_ms) return 0;
    uint32_t until_end = segment->duration_ms - age;
    uint32_t due = menu_next_slot / UI_MENU_FPS * 1000U +
                   (menu_next_slot % UI_MENU_FPS * 1000U + UI_MENU_FPS - 1U) / UI_MENU_FPS;
    uint32_t elapsed = now - menu_epoch;
    uint32_t wait = due > elapsed ? due - elapsed : 0;
    if (wait > until_end) wait = until_end;
    return wait < limit_ms ? wait : limit_ms;
}

typedef enum { FRAME_MENU, FRAME_LIST, FRAME_SLIDE, FRAME_BAR } FrameKind;

static void advance_menu_slot(uint32_t now, FrameKind kind)
{
    uint32_t elapsed = now - menu_epoch;
    uint32_t slot = elapsed / 1000U * UI_MENU_FPS + elapsed % 1000U * UI_MENU_FPS / 1000U;
#ifdef WATCH_UI_TIMING
    if (kind != FRAME_BAR && slot > menu_next_slot) {
        volatile uint32_t *missed = kind == FRAME_SLIDE ? &watch_ui_timing.slide_missed_frames :
                                    kind == FRAME_LIST ? &watch_ui_timing.list_missed_frames :
                                                         &watch_ui_timing.menu_missed_frames;
        *missed += slot - menu_next_slot;
    }
#else
    (void)kind;
#endif
    menu_next_slot = slot + 1U;
}

static bool menu_render(void)
{
    uint32_t now = HAL_GetTick();
    if (!dirty) {
        if (!menu_moving) {
            uint32_t age = now - star_epoch;
            uint8_t phase = UIMainMenu_StarPhase(age);
            if (age >= UI_STAR_CYCLE_MS) star_epoch = now;
            if (phase == star_phase) return false;
            star_phase = phase;
            UIMainMenu_DrawStar(phase);
            frame_regions = WATCH_FRAME_MENU_STAR;
            return true;
        }
        if (WatchPages_MenuWait(now, 100U)) return false;
    }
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
            if (star_phase) frame_regions |= WATCH_FRAME_MENU_STAR;
            flush = frame_regions != 0;
        }
        menu_previous = pose;
        advance_menu_slot(now, FRAME_MENU);
        menu_moving = Motion_IsActive(&menu_motion.slide);
    } else {
        if (!UIMainMenu_Draw(&menu_cursor)) return false;
        menu_previous = UIMainMenu_StaticPose(&menu_cursor);
    }
    star_phase = 0;
    star_epoch = now;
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
        if (settings_cursor.selected == SETTINGS_SYSTEM_INFO) target = &system_page;
        if (settings_cursor.selected == SETTINGS_RESET) target = &reset_page;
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
        list_exit();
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

static bool draw_list(const MenuDef *definition, const MenuCursor *cursor,
                      const UISettingsValues *values)
{
    uint32_t now = HAL_GetTick();
    if (!dirty && (!list_moving || WatchPages_MenuWait(now, 100U))) return false;
#ifdef WATCH_UI_TIMING
    uint32_t start = OLED_TimingNow();
#endif
    UIListMotion *motion = list_moving ? &list_motion : NULL;
    if (values) UISettingsList_Draw(definition, cursor, motion, now, values);
    else UIList_Draw(definition, cursor, motion, now, NULL, NULL);
    if (list_moving) {
        advance_menu_slot(now, FRAME_LIST);
        list_moving = Motion_IsActive(&list_motion.progress);
    }
#ifdef WATCH_UI_TIMING
    OLED_TimingRecord(&watch_ui_timing.list_draw, start, true);
#endif
    dirty = false;
    return true;
}

static void draw_system_detail(void)
{
    SystemMetrics metrics = {0};
    SystemMetrics_Read(&metrics);
    metrics.images = scanned_images;
    metrics.flash_ready = W25QXX_GetInfo()->recognized != 0;
    metrics.settings = settings_status == SETTINGS_RAM_ONLY ? "RAM ONLY" :
                       settings_status == SETTINGS_SAVING ? "Saving" :
                       SettingsStore_HasRecord() ? "Valid" : "Defaults";
    UISystem_Draw(system_view, system_cursor.selected, &metrics);
}

static bool system_render(void)
{
    if (system_view == SYS_LIST) return draw_list(&system_menu, &system_cursor, NULL);
    if (!dirty) return false;
    draw_system_detail();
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
    } else {
        /* Explicit confirmation leaves the visual transition before touching RTC. */
        Motion_Finish(&page_slide.position);
        if (WatchApp_CommitTime(&date_draft)) {
            PageManager_Pop(&pages);
        } else {
            date_view = DATE_VIEW_WRITE_ERROR;
            dirty = true;
        }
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

static void brightness_exit(void) { Motion_Finish(&brightness_bar); }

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
        uint8_t from = WatchPages_BrightnessTarget();
        bool changed = key->key_id == KEY_ID_UP ? ValueEditor_Increase(&brightness_editor) :
                       key->key_id == KEY_ID_DOWN ? ValueEditor_Decrease(&brightness_editor) : false;
        if (changed) {
            if (!WatchPages_Sliding()) {
                uint32_t now = HAL_GetTick();
                if (!Motion_IsActive(&brightness_bar) || now - brightness_bar.start_ms >= 60)
                    roll_from = from;
                if (!Motion_IsActive(&brightness_bar)) {
                    menu_epoch = now;
                    menu_next_slot = 0;
                }
                UIBrightness_MoveBar(&brightness_bar, from, WatchPages_BrightnessTarget(), now);
            }
            contrast_applied = false;
            dirty = true;
        }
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
    uint32_t now = HAL_GetTick();
    bool moving = Motion_IsActive(&brightness_bar);
    if (!dirty && (!moving || WatchPages_MenuWait(now, 100U))) return false;
    uint8_t target = WatchPages_BrightnessTarget();
    uint16_t bar = (uint16_t)(moving ? Motion_Update(&brightness_bar, now) : 16 * target);
    if (moving) advance_menu_slot(now, FRAME_BAR);
    if (dirty) UIBrightness_DrawFrame(target, contrast_applied, bar);
    else {
        UIBrightness_DrawBar(bar);
        frame_regions = WATCH_FRAME_BRIGHTNESS_BAR;
    }
    if (moving) UIBrightness_Roll(roll_from, target, now - brightness_bar.start_ms);
    dirty = false;
    return true;
}

static UISettingsValues settings_values(void)
{
    return (UISettingsValues){brightness_confirmed, WatchPages_ScreenOffSeconds(),
                              settings_status == SETTINGS_STORED ? NULL :
                              settings_status == SETTINGS_SAVING ? "SAVING" : "RAM ONLY"};
}

static bool settings_render(void)
{
    UISettingsValues values = settings_values();
    return draw_list(&settings_menu, &settings_cursor, &values);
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
    list_moving = false;
    page_slide = (UIPageSlide){0};
    brightness_exit();
    frame_ready = false;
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
    uint8_t depth = pages.depth;
    uint8_t previous_system_view = system_view;
    bool old_date_ok = date_view == DATE_VIEW_EDIT;
    PageManager_Event(&pages, event);
    const Page *next = PageManager_Current(&pages);
    bool entering = pages.depth > depth;
    bool eligible;
    if (next == previous) {
        if (next != &system_page || previous_system_view == system_view) return false;
        entering = previous_system_view == SYS_LIST;
        eligible = entering || system_view == SYS_LIST;
    } else {
        const Page *parent = entering ? previous : next;
        const Page *child = entering ? next : previous;
        eligible = (parent == &home && child == &menu) ||
                   (parent == &menu && (child == &settings || child == &system_page)) ||
                   (parent == &settings && (child == &brightness || child == &screen_off ||
                    child == &system_page || (child == &date_time &&
                    (entering ? date_view == DATE_VIEW_EDIT : old_date_ok))));
        UIEvent_OnTransition(&gate, event);
    }
    bool can_slide = frame_ready && eligible && !WatchPages_Sliding();
    Motion_Finish(&page_slide.position);
    frame_ready = false;
    if (can_slide) {
        uint32_t now = HAL_GetTick();
        UIPageSlide_Start(&page_slide, now, entering);
        menu_epoch = now;
        menu_next_slot = 0;
    }
    return true;
}

bool WatchPages_Sliding(void) { return Motion_IsActive(&page_slide.position); }

void WatchPages_FrameDisplayed(bool usable)
{
    frame_ready = usable && !WatchPages_Sliding();
}

static void paint_slide(const void *face)
{
    const Page *current = PageManager_Current(&pages);
    if (current == &home) WatchFace_Draw(face);
    else if (current == &menu) UIMainMenu_Draw(&menu_cursor);
    else if (current == &settings) {
        UISettingsValues values = settings_values();
        UISettingsList_Draw(&settings_menu, &settings_cursor, NULL, 0, &values);
    } else if (current == &system_page) {
        if (system_view == SYS_LIST) UIList_Draw(&system_menu, &system_cursor, NULL, 0, NULL, NULL);
        else draw_system_detail();
    } else if (current == &brightness) {
        UIBrightness_Draw(WatchPages_BrightnessTarget(), true);
    } else if (current == &screen_off) {
        int32_t value;
        if (ValueEditor_GetValue(&screen_off_editor, &value)) UIScreenOff_Draw(settings_timeout_options[value]);
    } else if (current == &date_time) {
        UIDateTime_Draw(&date_draft, (DateTimeField)date_field, (DateTimeView)date_view);
    }
}

WatchSlideFrame WatchPages_RenderSlide(const WatchDateTime *face, bool clock_ok)
{
    if (!WatchPages_Sliding()) return WATCH_SLIDE_NONE;
    const Page *current = PageManager_Current(&pages);
    if ((current == &home && !clock_ok) ||
        (current == &date_time && date_view != DATE_VIEW_EDIT) ||
        (current == &brightness && !contrast_applied)) {
        Motion_Finish(&page_slide.position);
        return WATCH_SLIDE_NONE;
    }
    uint32_t now = HAL_GetTick();
    if (WatchPages_MenuWait(now, 100U)) return WATCH_SLIDE_WAIT;
    frame_regions = 0;
#ifdef WATCH_UI_TIMING
    uint32_t start = OLED_TimingNow();
#endif
    bool drawn = UIPageSlide_Draw(&page_slide, now, paint_slide, face);
    advance_menu_slot(now, FRAME_SLIDE);
#ifdef WATCH_UI_TIMING
    if (drawn) OLED_TimingRecord(&watch_ui_timing.slide_draw, start, true);
#endif
    return drawn ? WATCH_SLIDE_DRAWN : WatchPages_Sliding() ? WATCH_SLIDE_WAIT : WATCH_SLIDE_NONE;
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
