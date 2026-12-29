#include "WatchApp.h"
#include "FlashProbe.h"
#include "KeyInput.h"
#include "ScreenIdle.h"
#include "FreeRTOS.h"
#include "task.h"
#include "OLED_Text.h"
#include "OLED.h"
#include "OLED_Timing.h"
#include "WatchFace.h"
#include "WatchRTC.h"
#include "WatchPages.h"
#ifdef WATCH_GALLERY_DEMO
#include "GalleryDemo.h"
#endif
#include "cmsis_os2.h"
#include "log.h"

typedef enum { STARTING, CLOCK_OK, CLOCK_FAULT, NEED_TIME } ClockState;
typedef enum { EMPTY, FACE, RTC_ERROR, TIME_ERROR } Screen;

typedef struct {
    WatchDateTime displayed;
    ClockState clock;
    Screen screen;
    uint32_t rtc_failed_at, oled_failed_at;
    uint8_t startup, rtc_ready, rtc_wait, oled_ready, oled_wait, write_failed;
} WatchAppState;

static WatchAppState app;
static uint8_t applied_contrast;
static bool contrast_known;
static ScreenIdle screen_idle;
static bool oled_dark;
static bool oled_off_pending;
static bool settings_requested, settings_writing;
static bool reset_requested, reset_writing;
bool watch_app_metrics_ready;
#ifdef WATCH_UI_TIMING
static uint32_t page_switch_start, page_switch_ms;
static bool page_switch_pending;

static void finish_page_switch(bool success)
{
    if (!page_switch_pending) return;
    /* Unsigned subtraction is unambiguous within one counter period. */
    bool in_range = !watch_ui_timing.uses_cycles ||
        HAL_GetTick() - page_switch_ms < UINT32_MAX / (watch_ui_timing.ticks_per_second / 1000U);
    OLED_TimingRecord(&watch_ui_timing.page_switch, page_switch_start, success && in_range);
    page_switch_pending = false;
}
#endif

void WatchApp_Wait(uint32_t ticks)
{
    uint32_t start = xTaskGetTickCount();
    KeyEvent_t event;
    /* Every wake uses the original budget, including during USB startup. */
    for (;;) {
        uint32_t elapsed = xTaskGetTickCount() - start;
        if (ticks && elapsed >= ticks) return;
        uint32_t wait = ticks ? ticks - elapsed : 0;
        if (app.oled_ready) wait = WatchPages_MenuWait(HAL_GetTick(), wait);
        if (!KeyInput_Receive(&event, wait)) return;
        if (!event.events) {
            LOG("KEY", "SYNC held=%u", (unsigned)event.pressed_mask);
        } else {
            LOG("KEY", "%lu id=%u events=%u held=%u", (unsigned long)event.timestamp_ms,
                (unsigned)event.key_id, (unsigned)event.events, (unsigned)event.pressed_mask);
        }
        if (!app.startup) {
            bool was_asleep = screen_idle.sleeping;
            if (ScreenIdle_Input(&screen_idle, HAL_GetTick(), event.pressed_mask, event.events != 0)) {
                /* Preserve release/synchronization bookkeeping in the page gate. */
                event.events = 0;
                WatchPages_Event(&event);
                if (was_asleep && !screen_idle.sleeping) {
                    app.screen = EMPTY;
                    WatchPages_RetryRender();
                    return;
                }
                if (!wait) return;
                continue;
            }
        }
        if (!app.startup) {
#ifdef WATCH_UI_TIMING
            uint32_t started = OLED_TimingNow();
            uint32_t started_ms = HAL_GetTick();
#endif
            if (WatchPages_Event(&event)) {
#ifdef WATCH_UI_TIMING
                finish_page_switch(false);
                page_switch_start = started;
                page_switch_ms = started_ms;
                page_switch_pending = true;
#endif
                app.screen = EMPTY;
                return;
            }
        }
        /* Give queued input one dispatch even when a frame is already due. */
        if (!wait) return;
    }
}

void WatchApp_Init(void)
{
#ifdef WATCH_UI_TIMING
    OLED_TimingInit();
#endif
    Log_Init();
    app = (WatchAppState){0};
    app.startup = 1;
    contrast_known = false;
    screen_idle = (ScreenIdle){0};
    oled_dark = false;
    oled_off_pending = false;
    settings_requested = settings_writing = false;
    reset_requested = reset_writing = false;
    watch_app_metrics_ready = false;
    WatchPages_Init();
    if (!KeyInput_Start()) {
        key_diag.start_failed = 1;
        LOG("KEY", "Scan unavailable");
    }
}

static void oled_offline(void)
{
    WatchPages_StopMenuMotion();
    if (!app.oled_wait) LOG("OLED", "Offline");
    app.oled_ready = 0;
    oled_dark = false;
    contrast_known = false;
    WatchPages_ContrastResult(false);
    app.oled_wait = 1;
    app.oled_failed_at = HAL_GetTick();
    app.screen = EMPTY;
}

static void check_oled(void)
{
    if (app.oled_ready) return;
    if (app.oled_wait && HAL_GetTick() - app.oled_failed_at < 1000U) return;
    if (OLED_Init() != HAL_OK) {
        oled_offline();
        return;
    }
    app.oled_ready = 1;
    oled_dark = false;
    applied_contrast = 128;
    contrast_known = true;
    app.oled_wait = 0;
    app.write_failed = 0;
    app.screen = EMPTY;
    WatchPages_DisplayReset();
}

static void service_screen_off(void)
{
    uint32_t now = HAL_GetTick();
    bool newly_due = ScreenIdle_Timeout(&screen_idle, now, WatchPages_ScreenOffSeconds());
    if (newly_due) WatchPages_StopMenuMotion();
#ifdef WATCH_UI_TIMING
    if (newly_due) finish_page_switch(false);
#endif
    if (!screen_idle.sleeping) {
        oled_off_pending = false;
        return;
    }
    if (!newly_due && (!oled_off_pending || now - app.oled_failed_at < 1000U)) return;

    if (OLED_DisplayOff() == HAL_OK) {
        oled_dark = true;
        oled_off_pending = false;
    } else {
        oled_offline();
        oled_off_pending = true;
    }
}

static void read_clock(WatchDateTime *now)
{
    HAL_StatusTypeDef status = HAL_OK;
    if (!app.rtc_ready) {
        if (app.rtc_wait && HAL_GetTick() - app.rtc_failed_at < 5000U) return;
        app.rtc_wait = 0;
        status = WatchRTC_Init();
        if (status == HAL_BUSY) return;
        app.rtc_ready = status == HAL_OK;
    }
    if (app.rtc_ready) status = WatchRTC_Get(now);
    if (status == HAL_OK) {
        app.clock = CLOCK_OK;
    } else if (app.rtc_ready && WatchRTC_TimeInvalid()) {
        /* 保持读写能力，等待显式校时，不能重置计数器。 */
        if (app.clock != NEED_TIME) LOG("RTC", "Time out of range");
        app.clock = NEED_TIME;
    } else {
        if (app.clock != CLOCK_FAULT) LOG("RTC", "RTC/LSE error %d", (int)status);
        app.clock = CLOCK_FAULT;
        app.rtc_ready = 0;
        app.rtc_wait = 1;
        app.rtc_failed_at = HAL_GetTick();
    }
}

WatchTimeResult WatchApp_ReadTime(WatchDateTime *time)
{
    HAL_StatusTypeDef status = WatchRTC_Get(time);
    if (status != HAL_OK && !WatchRTC_TimeInvalid()) return WATCH_TIME_UNAVAILABLE;
    /* An explicit read can observe recovery before the scheduled reprobe. */
    app.rtc_ready = 1;
    app.rtc_wait = 0;
    return status == HAL_OK ? WATCH_TIME_VALID : WATCH_TIME_OUT_OF_RANGE;
}

bool WatchApp_CommitTime(const WatchDateTime *time)
{
    if (WatchRTC_Set(time) != HAL_OK) return false;
    app.rtc_ready = 1;
    app.rtc_wait = 0;
    app.screen = EMPTY;
    return true;
}

static void display_failed(void)
{
    app.screen = EMPTY;
    if (app.write_failed) oled_offline();
    app.write_failed = 1;
}

static HAL_StatusTypeDef flush_menu_regions(uint8_t regions)
{
    if (regions == WATCH_FRAME_BRIGHTNESS_BAR) {
        HAL_StatusTypeDef result = OLED_UpdateArea(48, 16, 54, 21);
        return result == HAL_OK ? OLED_UpdateArea(7, 44, 114, 9) : result;
    }
    /* Disjoint SH1106 pages. The worst case sends 812 vs 1112 wire bytes. */
    HAL_StatusTypeDef status = HAL_OK;
    if (regions & WATCH_FRAME_MENU_ICONS) {
        status = OLED_UpdateArea(44, 0, 40, 8);
        if (status == HAL_OK) status = OLED_UpdateArea(0, 8, OLED_WIDTH, 32);
    }
    if (status == HAL_OK && (regions & WATCH_FRAME_MENU_LABEL))
        status = OLED_UpdateArea(40, 40, 48, 16);
    if (status == HAL_OK && (regions & WATCH_FRAME_MENU_PILL))
        status = OLED_UpdateArea(26, 56, 76, 8);
    if (status == HAL_OK && (regions & WATCH_FRAME_MENU_STAR))
        status = OLED_UpdateArea(88, 6, 5, regions & WATCH_FRAME_MENU_ICONS ? 2 : 5);
    return status;
}

static void flush_page(void)
{
    uint8_t regions = WatchPages_FrameRegions();
#ifdef WATCH_UI_TIMING
    uint32_t started = regions ? OLED_TimingNow() : 0;
#endif
    HAL_StatusTypeDef status = regions ? flush_menu_regions(regions) : OLED_Update();
#ifdef WATCH_UI_TIMING
    if (regions && regions != WATCH_FRAME_BRIGHTNESS_BAR)
        OLED_TimingRecord(&watch_ui_timing.menu_transfer, started, status == HAL_OK);
    finish_page_switch(status == HAL_OK);
#endif
    if (status == HAL_OK) {
        WatchPages_FrameDisplayed(true);
        app.write_failed = 0;
    } else {
        display_failed();
        WatchPages_RetryRender();
    }
}

static void update_screen(const WatchDateTime *now)
{
    HAL_StatusTypeDef status;
    Screen target;
    if (app.clock == CLOCK_OK) {
        target = FACE;
        status = WatchFace_Update(now, app.screen == FACE ? &app.displayed : NULL);
    } else {
        target = app.clock == NEED_TIME ? TIME_ERROR : RTC_ERROR;
        if (app.screen == target) return;
        OLED_Clear();
        OLED_DrawString(25, 28, target == TIME_ERROR ? "SET RTC TIME" : "RTC/LSE ERROR",
                        OLED_WHITE);
        status = OLED_Update();
    }

#ifdef WATCH_UI_TIMING
    finish_page_switch(status == HAL_OK);
#endif
    if (status == HAL_OK) {
        WatchPages_FrameDisplayed(target == FACE);
        if (target == FACE) app.displayed = *now;
        app.screen = target;
        app.write_failed = 0;
    } else {
        /* 首次写失败后下一帧全刷，再失败则重新探测设备。 */
        display_failed();
    }
}

void WatchApp_SettingsChanged(void)
{
    settings_requested = true;
    WatchPages_SettingsStatus(SETTINGS_SAVING);
}

void WatchApp_RequestReset(void)
{
    reset_requested = true;
}

static void service_settings(void)
{
    W25QXX_Result result;
    if (settings_writing) {
        result = SettingsStore_Poll();
    } else if (settings_requested) {
        settings_requested = false;
        result = SettingsStore_Save(WatchPages_ConfirmedSettings());
    } else if (reset_requested) {
        reset_requested = false;
        reset_writing = true;
        result = SettingsStore_Reset();
    } else {
        return;
    }
    settings_writing = result == W25QXX_PENDING;
    if (reset_writing && !settings_writing) {
        reset_writing = false;
        if (result == W25QXX_OK) {
            WatchPages_RestoreSettings(SettingsStore_Defaults());
            WatchPages_SettingsStatus(SETTINGS_STORED);
        }
        WatchPages_ResetResult(result == W25QXX_OK);
        return;
    }
    if (!settings_writing && result != W25QXX_OK) LOG("SET", "Save failed %d", (int)result);
    if (!settings_writing && !settings_requested)
        WatchPages_SettingsStatus(result == W25QXX_OK ? SETTINGS_STORED : SETTINGS_RAM_ONLY);
}

uint32_t WatchApp_Step(void)
{
    if (app.startup == 1) {
        app.startup = 2;
        return 2000U;
    }
    if (app.startup == 2) {
        app.startup = 3;
        FlashProbe_Run();
        screen_idle.last_activity_ms = HAL_GetTick();
    }
    if (app.startup == 3) {
        WatchSettings saved;
        W25QXX_Result result = SettingsStore_Load(&saved);
        if (result == W25QXX_ERROR_BUSY && HAL_GetTick() - screen_idle.last_activity_ms < 500U)
            return 10U;
        if (result == W25QXX_OK) WatchPages_RestoreSettings(saved);
        else WatchPages_SettingsStatus(SETTINGS_RAM_ONLY);
        app.startup = 0;
        screen_idle.last_activity_ms = HAL_GetTick();
    }
    static uint32_t last_monitor;
    uint32_t tick = xTaskGetTickCount();
    if (tick - last_monitor >= 1000U) {
        last_monitor = tick;
        key_diag.app_stack_min_words = uxTaskGetStackHighWaterMark(NULL);
        key_diag.heap_free_bytes = xPortGetFreeHeapSize();
        key_diag.heap_min_bytes = xPortGetMinimumEverFreeHeapSize();
        watch_app_metrics_ready = true;
    }
    WatchDateTime now = {0};
    service_screen_off();
    if (!screen_idle.sleeping) check_oled();
    if (!screen_idle.sleeping && app.oled_ready) {
        uint8_t desired = (uint8_t)(((uint16_t)WatchPages_BrightnessTarget() * 255U + 50U) / 100U);
        if (!contrast_known || applied_contrast != desired) {
            if (OLED_SetContrast(desired) == HAL_OK) {
                applied_contrast = desired;
                contrast_known = true;
            } else {
                oled_offline();
            }
        }
        if (app.oled_ready && oled_dark) {
            if (OLED_DisplayOn() == HAL_OK) oled_dark = false;
            else oled_offline();
        }
        if (app.oled_ready) WatchPages_ContrastResult(true);
    }
    read_clock(&now);
    bool demo_active = false;
#ifdef WATCH_GALLERY_DEMO
    if (!settings_writing) demo_active = GalleryDemo_Step(WatchPages_IsHome() && !settings_requested);
#endif
    if (!demo_active) service_settings();
    if (!screen_idle.sleeping && !demo_active && !settings_writing) WatchPages_Update();
    if (!screen_idle.sleeping && app.oled_ready) {
        WatchSlideFrame slide = WatchPages_RenderSlide(&now, app.clock == CLOCK_OK);
        if (slide == WATCH_SLIDE_DRAWN) {
            flush_page();
        } else if (slide != WATCH_SLIDE_WAIT && WatchPages_IsHome()) {
            if (app.clock != STARTING) update_screen(&now);
        } else if (slide != WATCH_SLIDE_WAIT && WatchPages_Render()) {
            flush_page();
        }
    }
    uint32_t busy = xTaskGetTickCount() - tick;
    if (busy > key_diag.max_device_step_ms) key_diag.max_device_step_ms = busy;
    uint32_t wait = osKernelGetTickFreq() /
        (demo_active || settings_writing || settings_requested || reset_requested ||
         (!screen_idle.sleeping && WatchPages_HasWork()) ? 100U : 10U);
    return app.oled_ready ? WatchPages_MenuWait(HAL_GetTick(), wait) : wait;
}
