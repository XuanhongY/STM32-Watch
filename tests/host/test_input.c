#include "KeyInput.h"
#include "WatchApp.h"
#include "OLED_Timing.h"
#include "WatchPages.h"
#include "UISystem.h"
#include "BSP_Key.h"
#include "WatchFace.h"
#include "OLED_Text.h"
#include "task.h"
#include "queue.h"
#include "nor.h"
#include "ImageStore.h"
#include "W25QXX.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

/* Script a finite trace. The task runs until the last requested delay. */
static jmp_buf done;
static void (*scan)(void *);
static unsigned test, round_no, rounds, count, head, levels, reads, receive_calls;
static uint32_t tick, pause_ms;
static KeyEvent_t fifo[32];
static unsigned rtc_calls, face_calls, oled_calls;
static unsigned oled_frames, oled_pages, full_faces;
static uint8_t first_page_byte;
static char message[24];
static char menu_label[24];
static char list_row[4][19], detail_label[24];
static bool list_selected[4];
static bool placeholder;
static unsigned fail_frames;
static unsigned display_off_calls, display_on_calls, fail_display_on, fail_display_off;
static uint8_t rtc_second;
static WatchDateTime rtc_time = {2024, 2, 29, 23, 59, 59};
static WatchDateTime last_face;
static unsigned rtc_writes;
static bool rtc_read_fail, rtc_out_of_range, rtc_write_fail;
static uint32_t date_focus;
static char date_status[24];
static char settings_badge[12];
static char system_title[20];
static unsigned device_fields;
static char reset_text[20];
static bool cancel_selected;
void SystemMetrics_Read(SystemMetrics *m)
{
    *m = (SystemMetrics){72, 53784, 65536, 18608, 20480, 2800, 2700, 480, 384,
                         "v0.4.0", "c268801", "Modified", "Debug", 0, false, ""};
}
static uint8_t contrast_value = 128;
static uint32_t displayed_brightness;
static uint32_t drawn_number;
static uint8_t drawn_min_digits;
static unsigned displayed_brightness_calls;
static uint8_t displayed_brightness_min_digits;
static unsigned contrast_calls, contrast_failures;
HAL_StatusTypeDef OLED_SetContrast(uint8_t value)
{
    ++contrast_calls;
    if (contrast_failures) { --contrast_failures; return HAL_ERROR; }
    contrast_value = value;
    return HAL_OK;
}
HAL_StatusTypeDef OLED_DisplayOff(void)
{
    ++display_off_calls;
    if (!fail_display_off) return HAL_OK;
    --fail_display_off;
    return HAL_ERROR;
}
HAL_StatusTypeDef OLED_DisplayOn(void)
{
    ++display_on_calls;
    return fail_display_on ? HAL_ERROR : HAL_OK;
}

uint32_t HAL_GetTick(void) { return tick; }
TickType_t xTaskGetTickCount(void) { return tick; }
void vTaskDelay(TickType_t t) { tick += t; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t h) { (void)h; return 80; }
size_t xPortGetFreeHeapSize(void) { return 1100; }
size_t xPortGetMinimumEverFreeHeapSize(void) { return 900; }

QueueHandle_t xQueueCreateStatic(unsigned n, unsigned size, uint8_t *data, StaticQueue_t *q)
{
    CHECK(n == 32 && size == 8 && data && q);
    return test == 13 ? NULL : q;
}

TaskHandle_t xTaskCreateStatic(void (*fn)(void *), const char *name, unsigned depth,
                              void *arg, unsigned priority, StackType_t *stack, StaticTask_t *t)
{
    CHECK(strcmp(name, "KeyScanTask") == 0 && depth == 192 && priority == 25);
    CHECK(!arg && stack && t);
    if (test == 14) return NULL;
    scan = fn;
    return t;
}

unsigned uxQueueMessagesWaiting(QueueHandle_t q) { CHECK(q); return count; }

int xQueueSend(QueueHandle_t q, const void *data, TickType_t wait)
{
    CHECK(q && wait == 0);
    if (count == 32) return 0;
    memcpy(&fifo[(head + count) % 32], data, sizeof(KeyEvent_t));
    ++count;
    return pdPASS;
}

int xQueueReceive(QueueHandle_t q, void *data, TickType_t wait)
{
    CHECK(q);
    if (test == 12 && wait) {
        KeyEvent_t e = {tick, BUTTON_EVENT_PRESS, 0, 1};
        memcpy(data, &e, sizeof e);
        ++tick;
        CHECK(++receive_calls <= 200);
        return pdPASS;
    }
    if (!count) {
        tick += wait;
        return 0;
    }
    memcpy(data, &fifo[head], sizeof(KeyEvent_t));
    head = (head + 1) % 32;
    --count;
    return pdPASS;
}

GPIO_TypeDef port_a, port_b;

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin)
{
    static const uint16_t pins[] = {GPIO_PIN_10, GPIO_PIN_0, GPIO_PIN_7};
    unsigned id = reads++ % 3;
    CHECK(port == (id == KEY_ID_OK ? GPIOA : GPIOB) && pin == pins[id]);
    return (levels & (1U << id)) ? GPIO_PIN_RESET : GPIO_PIN_SET;
}

void vTaskDelayUntil(TickType_t *anchor, TickType_t period)
{
    CHECK(period == 10 && *anchor + period - tick <= 10);
    *anchor += period;
    tick = *anchor;
    ++round_no;
    if (round_no == rounds) longjmp(done, 1);
    if (round_no == 1) tick += pause_ms;
    if (round_no == 98 && test == 20) tick += 1000;
    if (round_no == 3 && (test == 3 || test == 8 || test == 18)) levels = 0;
    if (round_no == 3 && test == 8) count = 32;
    if (round_no == 6 && test == 8) {
        /* Drain the PRESS followed by the existing backlog. */
        KeyEvent_t event;
        while (count) {
            CHECK(KeyInput_Receive(&event, 0));
            if (count == 31) CHECK(key_diag.app_pressed_mask == 1);
        }
    }
}

static void trace(unsigned n, unsigned mask)
{
    rounds = n;
    levels = mask;
    CHECK(KeyInput_Start() && scan);
    if (!setjmp(done)) scan(NULL);
    CHECK(round_no == n && reads == n * 3 && key_diag.scan_count == n);
}

static unsigned flash_probes;
void FlashProbe_Run(void) { ++flash_probes; }
HAL_StatusTypeDef OLED_Init(void)
{
    ++oled_calls;
    if (test == 16) return HAL_ERROR;
    contrast_value = 128;
    return HAL_OK;
}
HAL_StatusTypeDef OLED_Update(void)
{
    ++oled_frames;
    if (test == 27 || test == 29) tick += 5;
    if (!fail_frames) return HAL_OK;
    --fail_frames;
    return HAL_TIMEOUT;
}
static unsigned menu_partial_frames, bar_updates, star_updates;
HAL_StatusTypeDef OLED_UpdateArea(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (x == 7 && y == 44 && w == 114 && h == 9) { ++bar_updates; return HAL_OK; }
    if (x == 48 && y == 16 && w == 54 && h == 21) return HAL_OK;
    if (x == 88 && y == 6 && w == 5 && (h == 5 || h == 2)) { ++star_updates; return HAL_OK; }
    if (y == 0) {
        CHECK(x == 44 && w == 40 && h == 8);
        ++menu_partial_frames;
        return OLED_Update();
    }
    CHECK((x == 0 && y == 8 && w == 128 && h == 32) ||
          (x == 40 && y == 40 && w == 48 && h == 16) ||
          (x == 26 && y == 56 && w == 76 && h == 8));
    return HAL_OK;
}
void OLED_Clear(void)
{
    menu_label[0] = '\0';
    detail_label[0] = '\0';
    date_status[0] = '\0';
    settings_badge[0] = '\0';
    system_title[0] = '\0';
    reset_text[0] = '\0';
    date_focus = 0;
    placeholder = false;
    memset(list_row, 0, sizeof list_row);
    memset(list_selected, 0, sizeof list_selected);
}
void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t color)
{
    CHECK(x < OLED_WIDTH && y < OLED_HEIGHT && color <= 1);
}
bool OLED_GetPixel(int16_t x, int16_t y)
{
    CHECK(x >= 0 && x < (int)OLED_WIDTH && y >= 0 && y < (int)OLED_HEIGHT);
    return false;
}
static unsigned list_mask_spans;
static unsigned slide_draws;
static int16_t viewport;
void OLED_SetViewportX(int16_t x) { viewport = x; }
void OLED_ShiftHorizontal(int16_t distance)
{
    CHECK(distance > -128 && distance < 128 && distance != 0 && viewport == 0);
    ++slide_draws;
}

void OLED_InvertArea(int16_t x, int16_t y, int16_t w, int16_t h)
{
    CHECK(x >= 2 && x + w <= 126 && y >= 0 && y + h <= 64 && w > 0 && h > 0);
    ++list_mask_spans;
}
void OLED_DrawChar(int16_t x, int16_t y, char ch, uint8_t color)
{
    if (x == 110 && ch == '%') {
        displayed_brightness = drawn_number;
        displayed_brightness_min_digits = drawn_min_digits;
        ++displayed_brightness_calls;
    }
    if (x >= 8 && x < 116 && y >= 4 && y <= 52 && (y - 4) % 16 == 0) {
        unsigned row = (unsigned)(y - 4) / 16U;
        list_row[row][(x - 8) / 6] = ch;
        list_selected[row] = color == OLED_BLACK;
    }
}
void OLED_DrawUInt(int16_t x, int16_t y, uint32_t value, uint8_t min_digits, uint8_t color)
{
    (void)x;
    if ((y == 19 || y == 34) && color == OLED_BLACK) date_focus = value;
    if (y == 24 && value == 72) device_fields |= 1U << 0;
    drawn_number = value;
    drawn_min_digits = min_digits;
}
void OLED_DrawString(int16_t x, int16_t y, const char *s, uint8_t c)
{
    if (!strcmp(s, "Cancel")) cancel_selected = c == OLED_BLACK;
    if (!strncmp(s, "Reset", 5) && strlen(s) < sizeof reset_text)
        memcpy(reset_text, s, strlen(s) + 1U);
    if (x == 4 && y == 3 && strlen(s) < sizeof system_title)
        memcpy(system_title, s, strlen(s) + 1U);
    if (y == 14 && !strcmp(s, "STM32F103C8T6")) device_fields |= 1U << 1;
    if (y == 24 && !strcmp(s, "OLED 128x64")) device_fields |= 1U << 2;
    if (y == 34 && !strcmp(s, "NOR W25Q128")) device_fields |= 1U << 3;
    if (y == 34 && !strcmp(s, "Debug")) device_fields |= 1U << 4;
    if (y == 44 && !strcmp(s, "v0.4.0")) device_fields |= 1U << 5;
    if (y == 54 && !strcmp(s, "c268801")) device_fields |= 1U << 6;
    if (y == 54 && !strcmp(s, "Modified")) device_fields |= 1U << 7;
    if (x == 74 && y >= 4 && y <= 52 && (y - 4) % 16 == 0 && strlen(s) < sizeof settings_badge)
        memcpy(settings_badge, s, strlen(s) + 1U);
    if (y == 27 && strlen(s) < sizeof message) memcpy(message, s, strlen(s) + 1U);
    if (y == 43 && strlen(s) < sizeof menu_label) memcpy(menu_label, s, strlen(s) + 1U);
    if (y == 28 && strlen(s) < sizeof detail_label) memcpy(detail_label, s, strlen(s) + 1U);
    if ((y == 27 || y == 46 || y == 52) && strlen(s) < sizeof date_status)
        memcpy(date_status, s, strlen(s) + 1U);
    if (strcmp(s, "Coming soon") == 0) placeholder = true;
}
bool OLED_SetPage(uint8_t page, const uint8_t data[OLED_WIDTH])
{
    CHECK(page < OLED_PAGE_NUM);
    if (page == 0) first_page_byte = data[0];
    ++oled_pages;
    return true;
}
HAL_StatusTypeDef WatchRTC_Init(void)
{
    ++rtc_calls;
    return test == 11 && rtc_calls == 1 ? HAL_ERROR : HAL_OK;
}
uint8_t WatchRTC_TimeInvalid(void) { return rtc_out_of_range; }
HAL_StatusTypeDef WatchRTC_Get(WatchDateTime *t)
{
    if (rtc_read_fail || rtc_out_of_range) return HAL_ERROR;
    if (test >= 42) {
        *t = rtc_time;
        return HAL_OK;
    }
    *t = (WatchDateTime){2026, 1, 1, 0, 0, rtc_second};
    return HAL_OK;
}
HAL_StatusTypeDef WatchRTC_Set(const WatchDateTime *t)
{
    ++rtc_writes;
    if (rtc_write_fail) {
        /* A failure after submission leaves the physical result uncertain. */
        rtc_time = *t;
        return HAL_TIMEOUT;
    }
    rtc_time = *t;
    rtc_out_of_range = false;
    return HAL_OK;
}
HAL_StatusTypeDef WatchFace_Update(const WatchDateTime *now, const WatchDateTime *prev)
{
    if (test >= 42) last_face = *now;
    else {
        CHECK(now->year == 2026);
        CHECK(now->second == rtc_second);
    }
    if (test == 19) {
        CHECK(!prev);
        tick += 120;
        return ++face_calls == 1 ? HAL_ERROR : HAL_OK;
    }
    if (test <= 20) CHECK((prev == NULL) == (face_calls == 0));
    if (!prev) ++full_faces;
    ++face_calls;
    return HAL_OK;
}

void WatchFace_Draw(const WatchDateTime *now) { last_face = *now; }

static void queue_key(uint8_t id, uint16_t bits, uint8_t held)
{
    CHECK(count < 32);
    fifo[(head + count++) % 32] = (KeyEvent_t){tick, bits, id, held};
}

static void key(uint8_t id, uint16_t bits)
{
    bool sliding = WatchPages_Sliding();
    ++tick;
    queue_key(id, bits, 0);
    WatchApp_Wait(10);
    /* Legacy assertions target settled pages. Slide cases sample intermediate frames. */
    if (test != 61 && test != 62 && !sliding && WatchPages_Sliding()) tick += 200;
}

static void save_picture(uint16_t id, uint8_t byte)
{
    static uint8_t pixels[IMAGE_BYTES];
    memset(pixels, byte, sizeof pixels);
    CHECK(W25QXX_Init() == W25QXX_OK);
    CHECK(ImageStore_Save(id, pixels) == IMAGE_PENDING);
    for (unsigned i = 0; i < 200; ++i) {
        tick += 10;
        ImageResult result = ImageStore_Poll();
        if (result == IMAGE_OK) return;
        CHECK(result == IMAGE_PENDING);
    }
    CHECK(false);
}

static void gallery_steps(unsigned n)
{
    for (unsigned i = 0; i < n; ++i) {
        unsigned before = nor_headers;
        tick += 10;
        WatchApp_Step();
        CHECK(nor_headers - before <= 8);
    }
}

int main(int argc, char **argv)
{
    KeyEvent_t e;
    CHECK(argc == 2);
    test = (unsigned)atoi(argv[1]);
    switch (test) {
    case 1:
        trace(1, 0);
        CHECK(count == 0 && sizeof(KeyEvent_t) == 8);
        break;
    case 2:
        trace(3, 7);
        CHECK(count == 3 && key_diag.queue_high_watermark == 3);
        for (unsigned i = 0; i < 3; ++i) {
            CHECK(KeyInput_Receive(&e, 0));
            CHECK(e.key_id == i && e.events == BUTTON_EVENT_PRESS && e.timestamp_ms == 20);
        }
        CHECK(e.pressed_mask == 7 && key_diag.event_consumed == 3);
        break;
    case 3:
        trace(6, 1);
        CHECK(count == 2 && fifo[1].events == (BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE));
        CHECK(fifo[1].pressed_mask == 0 && fifo[1].timestamp_ms == 50);
        break;
    case 4:
    case 5:
        count = test == 4 ? 22 : 21;
        trace(98, 1);
        CHECK(count == 24 && key_diag.event_generated == 3);
        CHECK(key_diag.repeat_dropped == (test == 4 ? 1U : 0U));
        CHECK(key_diag.event_enqueued + key_diag.repeat_dropped == 3);
        break;
    case 6:
        count = 31;
        trace(3, 1);
        CHECK(count == 32 && key_diag.critical_dropped == 0);
        break;
    case 7:
        count = 32;
        trace(3, 7);
        CHECK(key_diag.critical_dropped == 3 && key_diag.repeat_dropped == 0);
        break;
    case 8:
        for (unsigned i = 1; i < 32; ++i)
            fifo[i] = (KeyEvent_t){10, BUTTON_EVENT_REPEAT, 0, 1};
        trace(7, 1);
        CHECK(key_diag.critical_dropped == 1 && key_diag.sync_enqueued == 1);
        CHECK(key_diag.app_pressed_mask == 1);
        CHECK(KeyInput_Receive(&e, 0) && e.events == 0 && e.pressed_mask == 0);
        CHECK(key_diag.sync_consumed == 1 && key_diag.app_pressed_mask == 0);
        break;
    case 9:
        tick = UINT32_MAX - 24;
        trace(3, 1);
        CHECK(KeyInput_Receive(&e, 0) && key_diag.max_event_latency_ms == 10);
        CHECK(key_diag.max_scan_interval_ms == 10 && !key_diag.scan_deadline_miss);
        break;
    case 10:
        pause_ms = 105;
        trace(3, 1);
        CHECK(key_diag.scan_deadline_miss && key_diag.max_scan_interval_ms == 115);
        CHECK(count == 1 && fifo[0].timestamp_ms == 115 && tick == 135);
        break;
    case 11:
        tick = UINT32_MAX - 200;
        WatchApp_Init();
        CHECK(WatchApp_Step() == 100 && rtc_calls == 0);
        CHECK(flash_probes == 0);
        CHECK(WatchApp_Step() == 100 && rtc_calls == 1);
        tick += 4999;
        CHECK(WatchApp_Step() == 100 && rtc_calls == 1);
        ++tick;
        CHECK(WatchApp_Step() == 100 && rtc_calls == 2 && face_calls == 1);
        CHECK(flash_probes == 1);
        break;
    case 12:
        tick = UINT32_MAX - 50;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        CHECK(tick == 49 && receive_calls == 100 && !rtc_calls);
        WatchApp_Wait(WatchApp_Step());
        CHECK(tick == 149 && receive_calls == 200 && face_calls == 1);
        CHECK(WatchApp_Step() == 100 && face_calls == 2);
        break;
    case 13:
    case 14:
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        CHECK(!scan && key_diag.start_failed && tick == 100);
        CHECK(WatchApp_Step() == 100 && face_calls == 1);
        break;
    case 15:
        trace(101, 7);
        CHECK(key_diag.key_stack_min_words == 80);
        CHECK(fifo[2].key_id == KEY_ID_OK && fifo[2].events == BUTTON_EVENT_PRESS);
        CHECK(fifo[5].key_id == KEY_ID_OK && fifo[5].events == BUTTON_EVENT_LONG);
        CHECK(fifo[5].timestamp_ms - fifo[2].timestamp_ms == 800);
        CHECK(count == 8 && fifo[6].key_id == 0 && fifo[7].key_id == 1);
        break;
    case 16:
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        CHECK(WatchApp_Step() == 100 && oled_calls == 1);
        tick += 999;
        CHECK(WatchApp_Step() == 100 && oled_calls == 1);
        ++tick;
        CHECK(WatchApp_Step() == 100 && oled_calls == 2 && !face_calls);
        CHECK(key_diag.app_stack_min_words == 80 && key_diag.heap_min_bytes == 900);
        break;
    case 17:
        CHECK(KeyEvent_IsRepeat(BUTTON_EVENT_REPEAT));
        CHECK(!KeyEvent_IsRepeat(BUTTON_EVENT_REPEAT | BUTTON_EVENT_RELEASE));
        CHECK(!KeyEvent_IsRepeat(BUTTON_EVENT_REPEAT | BUTTON_EVENT_LONG));
        break;
    case 18:
        trace(6, 1);
        WatchApp_Wait(100);
        CHECK(count == 0 && tick == 160);
        CHECK(key_diag.event_consumed == 2 && !key_diag.app_pressed_mask);
        break;
    case 19:
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Wait(WatchApp_Step());
        CHECK(WatchApp_Step() == 100 && face_calls == 2);
        CHECK(key_diag.max_device_step_ms == 120);
        break;
    case 20:
        /* Missing 10 periods while repeating must not generate a backlog. */
        trace(110, 1);
        CHECK(key_diag.scan_deadline_miss == 1 && key_diag.max_scan_interval_ms == 1010);
        CHECK(count == 4 && fifo[2].events == BUTTON_EVENT_REPEAT);
        CHECK(fifo[3].timestamp_ms == 1980);
        break;
    case 40:
    case 41: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        if (test == 40) key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        if (test == 40) {
            CHECK(WatchPages_ScreenOffSeconds() == 30);
            for (unsigned i = 0; i < 4; ++i) key(KEY_ID_UP, BUTTON_EVENT_REPEAT);
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(WatchPages_ScreenOffSeconds() == 30 && list_selected[1]);
            key(KEY_ID_OK, tap);
            for (unsigned i = 0; i < 4; ++i) key(KEY_ID_UP, BUTTON_EVENT_REPEAT);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(WatchPages_ScreenOffSeconds() == 0 && list_selected[1]);
            tick += 150000;
            WatchApp_Step();
            CHECK(display_off_calls == 0);
        } else {
            key(KEY_ID_UP, tap);
            WatchApp_Step();
            CHECK(WatchPages_BrightnessTarget() == 55 && contrast_value == 140);
            unsigned frames = oled_frames;
            unsigned writes = contrast_calls;
            tick += 30100;
            WatchApp_Step();
            WatchApp_Step();
            CHECK(display_off_calls == 1 && oled_frames == frames);
            queue_key(KEY_ID_DOWN, BUTTON_EVENT_PRESS, 2);
            queue_key(KEY_ID_DOWN, BUTTON_EVENT_REPEAT, 2);
            queue_key(KEY_ID_DOWN, tap, 0);
            WatchApp_Wait(10);
            WatchApp_Step();
            WatchApp_Wait(10);
            CHECK(display_on_calls == 1 && oled_frames == frames + 1);
            CHECK(WatchPages_BrightnessTarget() == 55 && contrast_calls == writes);
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(contrast_value == 128 && displayed_brightness == 50 && list_selected[0]);
        }
        break;
    }
    case 37:
    case 38:
    case 39: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        uint32_t awake_at = tick;
        tick = awake_at + 29999;
        WatchApp_Step();
        CHECK(display_off_calls == 0);
        tick = awake_at + 30000;
        if (test == 38) fail_display_off = 1;
        WatchApp_Step();
        unsigned before = face_calls;
        CHECK(display_off_calls == 1);
        tick += 999;
        WatchApp_Step();
        CHECK(display_off_calls == 1);
        tick += 1200;
        WatchApp_Step();
        CHECK(display_off_calls == (test == 38 ? 2U : 1U));
        CHECK(oled_calls == 1 && face_calls == before);
        if (test == 39) fail_display_on = 1;
        queue_key(KEY_ID_OK, BUTTON_EVENT_PRESS, 4);
        queue_key(KEY_ID_OK, BUTTON_EVENT_LONG, 4);
        queue_key(KEY_ID_UP, BUTTON_EVENT_PRESS, 5);
        queue_key(KEY_ID_UP, BUTTON_EVENT_REPEAT, 5);
        queue_key(KEY_ID_OK, tap, 1);
        queue_key(KEY_ID_UP, tap, 0);
        WatchApp_Wait(10);
        WatchApp_Step();
        CHECK(WatchPages_IsHome());
        if (test == 39) {
            CHECK(display_on_calls == 1 && face_calls == before);
            tick += 1000;
            WatchApp_Step();
            CHECK(oled_calls == 2);
        } else {
            CHECK(display_on_calls == (test == 37 ? 1U : 0U));
            CHECK(oled_calls == (test == 38 ? 2U : 1U));
        }
        CHECK(face_calls == before + 1 && full_faces == 2);
        WatchApp_Wait(10);
        CHECK(WatchPages_IsHome());
        key(KEY_ID_OK, tap);
        CHECK(!WatchPages_IsHome());
        break;
    }
    case 33:
    case 34:
    case 35:
    case 36: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(displayed_brightness_calls && displayed_brightness == 50);
        CHECK(displayed_brightness_min_digits == 1);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(contrast_calls == 0 && contrast_value == 128);
        if (test == 33) {
            key(KEY_ID_UP, tap);
            WatchApp_Step();
            CHECK(contrast_value == 140 && contrast_calls == 1);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(displayed_brightness == 55);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(WatchPages_BrightnessTarget() == 55 && contrast_calls == 1);
            key(KEY_ID_DOWN, tap);
            WatchApp_Step();
            CHECK(contrast_value == 128);
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(contrast_value == 140 && displayed_brightness == 55);
            unsigned before_retry = contrast_calls;
            fail_frames = 2;
            key(KEY_ID_DOWN, tap);
            WatchApp_Step();
            WatchApp_Step();
            WatchApp_Step();
            CHECK(oled_calls == 1 && contrast_calls == before_retry);
            tick += 1000;
            WatchApp_Step();
            CHECK(oled_calls == 2 && contrast_value == 140 && contrast_calls == before_retry + 1);
        } else if (test == 34) {
            for (unsigned i = 0; i < 25; ++i) key(KEY_ID_UP, BUTTON_EVENT_REPEAT);
            WatchApp_Step();
            CHECK(contrast_value == 255 && contrast_calls == 1);
            key(KEY_ID_UP, tap);
            WatchApp_Step();
            CHECK(contrast_calls == 1);
            for (unsigned i = 0; i < 25; ++i) key(KEY_ID_DOWN, BUTTON_EVENT_REPEAT);
            WatchApp_Step();
            CHECK(contrast_value == 13 && contrast_calls == 2);
            key(KEY_ID_DOWN, tap);
            WatchApp_Step();
            CHECK(contrast_calls == 2);
        } else {
            contrast_failures = 1;
            key(KEY_ID_UP, tap);
            WatchApp_Step();
            CHECK(contrast_calls == 1 && contrast_value == 128);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(!strcmp(detail_label, "") && contrast_calls == 1);
            if (test == 36) {
                key(KEY_ID_OK, back);
                WatchApp_Step();
                CHECK(contrast_value == 128 && contrast_calls == 1);
                tick += 1000;
                WatchApp_Step();
                CHECK(contrast_calls == 1 && contrast_value == 128);
                CHECK(displayed_brightness == 50);
                break;
            }
            tick += 1000;
            WatchApp_Step();
            CHECK(contrast_value == 140 && contrast_calls == 2);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(displayed_brightness == 55);
        }
        CHECK(nor_programs == 0 && nor_erases == 0);
        break;
    }
    case 51:
    case 52:
    case 53:
    case 54:
    case 55:
    case 56: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        nor_bytes[0] = 0x53;
        nor_bytes[sizeof nor_bytes - 1] = 0xA6;
        CHECK(SettingsStore_Save((WatchSettings){65, 5}) == W25QXX_PENDING);
        W25QXX_Result result = W25QXX_PENDING;
        for (unsigned i = 0; i < 70 && result == W25QXX_PENDING; ++i) {
            tick += 10;
            result = SettingsStore_Poll();
        }
        CHECK(result == W25QXX_OK);
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        if (test == 56) {
            key(KEY_ID_OK, tap);
            key(KEY_ID_UP, tap);
            WatchApp_Step();
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(!strcmp(settings_badge, "SAVING"));
        }
        for (unsigned i = 0; i < 5; ++i) key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(cancel_selected && !strcmp(reset_text, "Reset"));
        if (test == 51) {
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(list_selected[3] && !strcmp(list_row[3], "Reset Settings"));
            key(KEY_ID_OK, tap);
            key(KEY_ID_DOWN, tap);
            WatchApp_Step();
            CHECK(!cancel_selected);
            tick += 5100;
            WatchApp_Step();
            CHECK(display_off_calls == 1);
            queue_key(KEY_ID_OK, BUTTON_EVENT_PRESS, 4);
            queue_key(KEY_ID_OK, tap, 0);
            WatchApp_Wait(10);
            WatchApp_Step();
            WatchApp_Wait(10);
            WatchApp_Step();
            CHECK(!cancel_selected && !strcmp(reset_text, "Reset"));
            key(KEY_ID_OK, back);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(cancel_selected && nor_erases == 1 && nor_programs == 2);
            break;
        }
        if (test == 53) nor_present = false;
        if (test == 54) nor_verify_mismatch = 3;
        if (test == 55) {
            nor_cut_program = 4;
            nor_cut_bytes = 2;
        }
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(WatchPages_ScreenOffSeconds() == 5);
        if (test != 53) {
            CHECK(!strcmp(reset_text, "Resetting..."));
            key(KEY_ID_OK, tap);
            key(KEY_ID_OK, back);
        }
        for (unsigned i = 0; i < (test == 56 ? 110U : 60U); ++i) {
            tick += 10;
            WatchApp_Step();
        }
        WatchSettings saved;
        if (test >= 53 && test <= 55) {
            CHECK(!strcmp(reset_text, "Reset Failed"));
            CHECK(WatchPages_ScreenOffSeconds() == 5 && WatchPages_BrightnessTarget() == 65);
            Nor_PowerCycle();
            CHECK(SettingsStore_Load(&saved) == W25QXX_OK && saved.brightness == 65 &&
                  saved.screen_off_seconds == 5);
            key(KEY_ID_OK, tap);
            for (unsigned i = 0; i < 60; ++i) {
                tick += 10;
                WatchApp_Step();
            }
        }
        CHECK(!strcmp(reset_text, "Reset Done") && contrast_value == 128);
        CHECK(WatchPages_ScreenOffSeconds() == 30 && !rtc_writes);
        CHECK(nor_bytes[0] == 0x53 && nor_bytes[sizeof nor_bytes - 1] == 0xA6);
        tick += 1100;
        WatchApp_Step();
        CHECK(list_selected[3] && !strcmp(list_row[3], "Reset Settings"));
        unsigned erases = nor_erases, programs = nor_programs;
        key(KEY_ID_OK, tap);
        key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(reset_text, "Reset Done") && erases == nor_erases && programs == nor_programs);
        Nor_PowerCycle();
        CHECK(SettingsStore_Load(&saved) == W25QXX_OK && saved.brightness == 50 &&
              saved.screen_off_seconds == 30 && SettingsStore_HasRecord());
        break;
    }
    case 50: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        for (unsigned i = 0; i < 4; ++i) key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(list_row[0], "Device & Version") && list_selected[0]);
        key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(system_title, "MEMORY 1/3"));
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(system_title, "MEMORY 2/3"));
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(system_title, "MEMORY 3/3"));
        key(KEY_ID_OK, back);
        WatchApp_Step();
        CHECK(!strcmp(list_row[1], "Memory") && list_selected[1]);
        key(KEY_ID_OK, back);
        WatchApp_Step();
        CHECK(!strcmp(list_row[3], "About") && list_selected[3]);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(list_row[1], "Memory") && list_selected[1]);
        key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(system_title, "STORAGE"));
        key(KEY_ID_OK, back);
        key(KEY_ID_OK, back);
        key(KEY_ID_OK, back);
        WatchApp_Step();
        CHECK(!strcmp(menu_label, "Settings"));
        CHECK(!nor_headers && !nor_erases && !nor_programs);
        break;
    }
    case 47:
    case 48:
    case 49: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        if (test == 48) nor_present = false;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        CHECK(!nor_erases && !nor_programs && contrast_value == 128);
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        WatchApp_Step();
        CHECK(contrast_value == 140 && !nor_erases && !nor_programs);
        key(KEY_ID_OK, back);
        WatchApp_Step();
        CHECK(contrast_value == 128 && !nor_erases && !nor_programs);
        key(KEY_ID_OK, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!nor_erases && !nor_programs);
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        if (test == 48) {
            CHECK(!strcmp(settings_badge, "RAM ONLY") && !nor_erases && !nor_programs);
            CHECK(WatchPages_ConfirmedSettings().brightness == 55 && contrast_value == 140);
            break;
        }
        CHECK(!strcmp(settings_badge, "SAVING") && !nor_erases);
        if (test == 49) nor_verify_mismatch = 1;
        /* Another confirm stays responsive while the first transaction is pending. */
        key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        key(KEY_ID_DOWN, tap);
        key(KEY_ID_OK, tap);
        for (unsigned i = 0; i < 110; ++i) {
            tick += 10;
            WatchApp_Step();
        }
        CHECK(WatchPages_ScreenOffSeconds() == 15 && !settings_badge[0]);
        CHECK(nor_erases == 2 && nor_programs == (test == 49 ? 3U : 4U));
        const unsigned writes = nor_programs;
        Nor_PowerCycle();
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        CHECK(WatchPages_ScreenOffSeconds() == 15 && contrast_value == 140);
        CHECK(nor_programs == writes && nor_erases == 2);
        tick += 15100;
        WatchApp_Step();
        CHECK(display_off_calls == 1);
        break;
    }
    case 42:
    case 43:
    case 44:
    case 45:
    case 46: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        key(KEY_ID_DOWN, tap);
        key(KEY_ID_DOWN, tap);
        rtc_read_fail = test == 44;
        rtc_out_of_range = test == 46;
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        if (test == 44) {
            CHECK(!strcmp(date_status, "OK: RETRY") && !rtc_writes);
            rtc_read_fail = false;
            key(KEY_ID_OK, tap);
            WatchApp_Step();
        } else if (test == 46) {
            CHECK(!strcmp(date_status, "OK: SET NEW TIME") && !rtc_writes);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(date_focus == 2000 && rtc_out_of_range && !rtc_writes);
        }
        if (test != 46) CHECK(date_focus == 2024);

        key(KEY_ID_UP, BUTTON_EVENT_REPEAT);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(date_focus == (test == 46 ? 1U : 2U) && !rtc_writes);
        if (test == 43 || test == 45) {
            key(KEY_ID_UP, tap);
            WatchApp_Step();
            CHECK(date_focus == 3);
            if (test == 45) {
                tick += 30100;
                WatchApp_Step();
                CHECK(display_off_calls == 1);
                queue_key(KEY_ID_OK, BUTTON_EVENT_PRESS, 4);
                queue_key(KEY_ID_OK, BUTTON_EVENT_LONG, 4);
                queue_key(KEY_ID_OK, BUTTON_EVENT_RELEASE, 0);
                WatchApp_Wait(10);
                WatchApp_Step();
                WatchApp_Wait(10);
                CHECK(display_on_calls == 1 && date_focus == 3 && !rtc_writes);
                key(KEY_ID_OK, tap);
                WatchApp_Step();
                CHECK(date_focus == 28);
            }
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(list_selected[2] && !strcmp(list_row[2], "Date & Time"));
            CHECK(rtc_time.year == 2024 && rtc_time.month == 2 && !rtc_writes);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(date_focus == 2024);
            break;
        }

        if (test == 42) {
            /* Hardware rolls across midnight while the isolated draft is open. */
            rtc_time = (WatchDateTime){2024, 3, 1, 0, 0, 0};
            WatchApp_Step();
            CHECK(date_focus == 2 && !rtc_writes);
        }
        for (unsigned i = 0; i < 5; ++i) key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(date_status, "OK: SAVE") && !rtc_writes);
        if (test == 44) {
            rtc_write_fail = true;
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(!strcmp(date_status, "WRITE UNVERIFIED") && rtc_writes == 1);
            WatchApp_Step();
            CHECK(rtc_writes == 1);
            rtc_write_fail = false;
        }
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(list_selected[2] && !strcmp(list_row[2], "Date & Time") && !rtc_out_of_range);
        CHECK(rtc_writes == (test == 44 ? 2U : 1U));
        CHECK(rtc_time.year == (test == 46 ? 2001 : 2025));
        CHECK(rtc_time.day == (test == 46 ? 1 : 28));
        key(KEY_ID_OK, back);
        key(KEY_ID_OK, back);
        WatchApp_Step();
        CHECK(WatchPages_IsHome() && last_face.year == rtc_time.year &&
              last_face.day == rtc_time.day && full_faces == 2);
        CHECK(!nor_programs && !nor_erases);
        break;
    }
    case 32: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!placeholder && contrast_value == 128);
        key(KEY_ID_UP, tap);
        WatchApp_Step();
        CHECK(contrast_value > 128);
        key(KEY_ID_OK, back);
        WatchApp_Step();
        CHECK(contrast_value == 128);
        break;
    }
    case 30:
    case 31: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(list_row[0], "Brightness") && list_selected[0]);
        CHECK(!strcmp(list_row[3], "Watch Face") && !list_selected[3]);
        unsigned frames = oled_frames;
        key(KEY_ID_UP, tap);
        WatchApp_Step();
        CHECK(oled_frames == frames);
        for (unsigned i = 0; i < 4; ++i) key(KEY_ID_DOWN, BUTTON_EVENT_REPEAT);
        tick += 180;
        WatchApp_Step();
        CHECK(!strcmp(list_row[0], "Screen Off") && !list_selected[0]);
        CHECK(!strcmp(list_row[3], "About") && list_selected[3]);
        if (test == 30) {
            key(KEY_ID_DOWN, tap);
            tick += 180;
            WatchApp_Step();
            CHECK(!strcmp(list_row[3], "Reset Settings") && list_selected[3]);
            frames = oled_frames;
            key(KEY_ID_DOWN, tap);
            WatchApp_Step();
            CHECK(oled_frames == frames);
        }
        if (test == 31) {
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(!placeholder && !strcmp(list_row[0], "Device & Version"));
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(!strcmp(system_title, "DEVICE & VERSION") && device_fields == 0xffU);
            key(KEY_ID_OK, back);
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(!placeholder && !strcmp(list_row[0], "Screen Off") && list_selected[3]);
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Settings"));
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(!strcmp(list_row[0], "Screen Off") && list_selected[3]);
        }
        break;
    }
    case 26: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        WatchPages_Init();
        CHECK(WatchPages_Event(&(KeyEvent_t){100, tap, KEY_ID_OK, 0}));
        CHECK(!WatchPages_Event(&(KeyEvent_t){100, BUTTON_EVENT_PRESS, KEY_ID_DOWN, 2}));
        CHECK(!WatchPages_Event(&(KeyEvent_t){150, tap, KEY_ID_DOWN, 0}));
        CHECK(WatchPages_Event(&(KeyEvent_t){200, tap, KEY_ID_OK, 0}));
        CHECK(!WatchPages_HasWork() && !WatchPages_IsHome()); /* Watch placeholder */
        CHECK(WatchPages_Render() && placeholder);
        CHECK(WatchPages_Event(&(KeyEvent_t){250, BUTTON_EVENT_LONG, KEY_ID_OK, 4}));
        CHECK(!WatchPages_Event(&(KeyEvent_t){250, tap, KEY_ID_OK, 0}));
        CHECK(WatchPages_Render() && !strcmp(menu_label, "Watch"));
        break;
    }
    case 27:
    case 28:
    case 29: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        if (test == 29) fail_frames = 2;
        WatchApp_Step();
        CHECK(!strcmp(menu_label, "Watch") && oled_frames == 1);
        if (test == 29) {
            WatchApp_Step();
            CHECK(oled_frames == 2);
            WatchApp_Step();
            CHECK(oled_frames == 2);
            tick += 1000;
            WatchApp_Step();
            CHECK(oled_calls == 2 && oled_frames == 3 && !strcmp(menu_label, "Watch"));
            CHECK(watch_ui_timing.page_switch.count == 0 && watch_ui_timing.page_switch.failures == 1);
            rtc_second = 25;
            WatchApp_Step();
            CHECK(oled_frames == 3 && face_calls == 1);
            key(KEY_ID_OK, BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(face_calls == 2 && full_faces == 2);
        } else if (test == 27) {
            CHECK(watch_ui_timing.page_switch.count == 1 && watch_ui_timing.page_switch.last_ticks == 205);
            key(KEY_ID_UP, BUTTON_EVENT_PRESS);
            WatchApp_Step();
            CHECK(oled_frames == 1);
            key(KEY_ID_UP, tap);
            tick += 220;
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Settings"));
            key(KEY_ID_DOWN, tap);
            tick += 220;
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Watch"));
            for (unsigned i = 0; i < 302; ++i) key(KEY_ID_DOWN, BUTTON_EVENT_REPEAT);
            tick += 220;
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Games"));
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(placeholder && !WatchPages_IsHome());
            key(KEY_ID_OK, BUTTON_EVENT_LONG);
            key(KEY_ID_OK, BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(!placeholder && !strcmp(menu_label, "Games"));
            key(KEY_ID_DOWN, tap);
            key(KEY_ID_DOWN, tap);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(placeholder);
            key(KEY_ID_OK, BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(!placeholder && !strcmp(menu_label, "Pet"));
        } else {
            key(KEY_ID_DOWN, tap);
            key(KEY_ID_OK, tap);
            gallery_steps(140);
            CHECK(!strcmp(message, "No pictures") && nor_programs == 0 && nor_erases == 0);
            key(KEY_ID_OK, BUTTON_EVENT_LONG);
            key(KEY_ID_OK, BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Gallery"));
            key(KEY_ID_OK, BUTTON_EVENT_LONG);
            key(KEY_ID_OK, BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(WatchPages_IsHome() && full_faces == 2);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Gallery"));
        }
        break;
    }
    case 21:
    case 22:
    case 23:
    case 24:
    case 25: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        if (test == 22 || test == 23) {
            save_picture(0, 0x51);
            save_picture(7, 0x72);
            if (test == 23) nor_bytes[256] ^= 1U;
        }
        if (test == 24) nor_present = false;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        CHECK(face_calls == 1 && full_faces == 1);
        if (test == 25) {
            queue_key(KEY_ID_OK, tap, (1U << KEY_ID_DOWN));
            queue_key(KEY_ID_OK, tap, (1U << KEY_ID_DOWN));
            WatchApp_Wait(10); /* switch once, same timestamp cannot enter Gallery */
            ++tick;
            queue_key(KEY_ID_DOWN, tap, 0); /* started on the old page */
            WatchApp_Wait(10);
        } else key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(oled_frames == 1 && face_calls == 1);
        if (test != 21) {
            key(KEY_ID_DOWN, tap);
            key(KEY_ID_OK, tap);
            gallery_steps(140);
            if (test == 22) {
                CHECK(oled_pages == 8 && first_page_byte == 0x51 && oled_frames == 3);
                tick += 30100;
                WatchApp_Step();
                CHECK(display_off_calls == 1 && oled_frames == 3);
                queue_key(KEY_ID_DOWN, BUTTON_EVENT_PRESS, 2);
                queue_key(KEY_ID_DOWN, tap, 0);
                WatchApp_Wait(10);
                WatchApp_Step();
                WatchApp_Wait(10);
                CHECK(display_on_calls == 1 && oled_frames == 4 &&
                      oled_pages == 8 && first_page_byte == 0x51);
                key(KEY_ID_DOWN, tap);
                gallery_steps(10);
                CHECK(oled_pages == 16 && first_page_byte == 0x72);
                key(KEY_ID_UP, tap);
                gallery_steps(10);
                CHECK(oled_pages == 24 && first_page_byte == 0x51);
            } else if (test == 23) {
                CHECK(!strcmp(message, "Image CRC error") && oled_frames == 3);
                key(KEY_ID_DOWN, tap);
                gallery_steps(10);
                CHECK(first_page_byte == 0x72 && oled_frames == 4);
            } else if (test == 24) {
                CHECK(!strcmp(message, "Flash offline") && !oled_pages);
            } else {
                CHECK(!strcmp(message, "No pictures") && !oled_pages);
            }
            key(KEY_ID_OK, BUTTON_EVENT_LONG);
            key(KEY_ID_OK, BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(face_calls == 1);
        }
        key(KEY_ID_OK, BUTTON_EVENT_LONG);
        key(KEY_ID_OK, BUTTON_EVENT_RELEASE);
        WatchApp_Step();
        CHECK(face_calls == 2 && full_faces == 2);
        break;
    }
    case 57:
    case 58: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(!strcmp(menu_label, "Watch"));
        key(KEY_ID_DOWN, tap);
        WatchApp_Step();
        CHECK(menu_partial_frames == 0);
        tick += 34;
        WatchApp_Step();
        CHECK(!strcmp(menu_label, "Watch") && menu_partial_frames == 1);
        tick += 68;
        if (test == 57) {
            WatchApp_Wait(WatchApp_Step());
            CHECK(watch_ui_timing.menu_missed_frames > 0);
            key(KEY_ID_UP, BUTTON_EVENT_REPEAT);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(placeholder && !WatchPages_IsHome()); /* Select Watch during reversal. */
            key(KEY_ID_OK, BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Watch"));
            unsigned frames = oled_frames;
            tick += 300;
            WatchApp_Step();
            CHECK(oled_frames == frames);
        } else {
            tick += 31000;
            unsigned frames = oled_frames;
            WatchApp_Step();
            CHECK(display_off_calls == 1 && oled_frames == frames);
            ++tick;
            queue_key(KEY_ID_OK, BUTTON_EVENT_PRESS, 4);
            WatchApp_Wait(10);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(display_on_calls == 1 && !strcmp(menu_label, "Gallery"));
            CHECK(menu_partial_frames == 1 && oled_frames == frames + 1);

            key(KEY_ID_DOWN, tap);
            WatchApp_Step();
            tick += 34;
            fail_frames = 1;
            WatchApp_Step();
            CHECK(watch_ui_timing.menu_transfer.failures == 1 && menu_partial_frames == 2);
            WatchApp_Step();
            CHECK(!strcmp(menu_label, "Games") && oled_frames == frames + 3);
            tick += 300;
            WatchApp_Step();
            CHECK(oled_frames == frames + 3 && menu_partial_frames == 2);
        }
        break;
    }
    case 59:
    case 60: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(list_selected[0] && !strcmp(list_row[0], "Brightness"));
        key(KEY_ID_DOWN, tap);
        if (test == 59) key(KEY_ID_DOWN, BUTTON_EVENT_REPEAT);
        WatchApp_Step();
        CHECK(list_mask_spans == 9 && !list_selected[0]);
        tick += 50;
        if (test == 59) {
            key(KEY_ID_DOWN, BUTTON_EVENT_REPEAT);
            key(KEY_ID_UP, tap);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(date_focus && list_mask_spans == 9);
            key(KEY_ID_OK, BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE);
            WatchApp_Step();
            CHECK(list_selected[2]);
        } else {
            tick += 31000;
            unsigned frames = oled_frames;
            WatchApp_Step();
            CHECK(display_off_calls == 1 && oled_frames == frames);
            ++tick;
            queue_key(KEY_ID_OK, BUTTON_EVENT_PRESS, 4);
            WatchApp_Wait(10);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(display_on_calls == 1 && list_selected[1] && list_mask_spans == 9);
        }
        unsigned frames = oled_frames;
        tick += 250;
        WatchApp_Step();
        CHECK(oled_frames == frames);
        break;
    }
    case 61:
    case 62: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        const uint16_t back = BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        CHECK(WatchPages_Sliding() && !WatchPages_IsHome());
        tick += 40;
        WatchApp_Step();
        CHECK(slide_draws == 1 && viewport == 0 && !strcmp(menu_label, "Watch"));
        if (test == 61) {
            key(KEY_ID_UP, tap);
            key(KEY_ID_OK, tap);
            CHECK(!WatchPages_Sliding());
            WatchApp_Step();
            CHECK(!strcmp(list_row[0], "Brightness"));
            key(KEY_ID_OK, tap);
            CHECK(WatchPages_Sliding());
            tick += 40;
            WatchApp_Step();
            CHECK(slide_draws == 2 && displayed_brightness == 50);
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(!WatchPages_Sliding() && list_selected[0]);
            key(KEY_ID_OK, back);
            CHECK(WatchPages_Sliding());
            key(KEY_ID_OK, back);
            WatchApp_Step();
            CHECK(WatchPages_IsHome() && !WatchPages_Sliding() && full_faces == 2);
            CHECK(nor_erases == 0 && nor_programs == 0 && rtc_writes == 0);
        } else {
            tick += 31000;
            unsigned frames = oled_frames;
            WatchApp_Step();
            CHECK(display_off_calls == 1 && !WatchPages_Sliding() && oled_frames == frames);
            ++tick;
            queue_key(KEY_ID_OK, BUTTON_EVENT_PRESS, 4);
            WatchApp_Wait(10);
            key(KEY_ID_OK, tap);
            WatchApp_Step();
            CHECK(display_on_calls == 1 && !strcmp(menu_label, "Watch"));
            CHECK(oled_frames == frames + 1 && slide_draws == 1);
        }
        break;
    }
    case 63:
    case 64: {
        const uint16_t tap = BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE;
        Nor_Reset();
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        if (test == 64) {
            unsigned frames = oled_frames;
            tick += 3000;
            WatchApp_Step();
            CHECK(star_updates == 1 && oled_frames == frames);
            tick += 120;
            WatchApp_Step();
            CHECK(star_updates == 2 && oled_frames == frames);
            tick += 31000;
            WatchApp_Step();
            CHECK(star_updates == 2 && display_off_calls == 1);
            break;
        }
        key(KEY_ID_UP, tap);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        key(KEY_ID_UP, tap);
        WatchApp_Step();
        CHECK(contrast_value == 140 && !nor_erases && !nor_programs);
        tick += 45;
        WatchApp_Step();
        CHECK(bar_updates == 1);
        key(KEY_ID_DOWN, BUTTON_EVENT_REPEAT);
        WatchApp_Step();
        CHECK(contrast_value == 128 && !nor_erases && !nor_programs);
        tick += 31000;
        WatchApp_Step();
        CHECK(display_off_calls == 1 && bar_updates == 1);
        ++tick;
        queue_key(KEY_ID_OK, BUTTON_EVENT_PRESS, 4);
        WatchApp_Wait(10);
        key(KEY_ID_OK, tap);
        WatchApp_Step();
        CHECK(display_on_calls == 1 && bar_updates == 1);
        key(KEY_ID_UP, tap);
        WatchApp_Step();
        key(KEY_ID_OK, BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE);
        WatchApp_Step();
        CHECK(contrast_value == 128 && !nor_erases && !nor_programs);
        break;
    }
    default: return 1;
    }
    return 0;
}
