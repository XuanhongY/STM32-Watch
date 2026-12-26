#include "KeyInput.h"
#include "WatchApp.h"
#include "BSP_Key.h"
#include "WatchFace.h"
#include "OLED_Text.h"
#include "task.h"
#include "queue.h"
#include "log.h"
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
static unsigned test, round_no, rounds, count, head, levels, reads, logs;
static uint32_t tick, pause_ms;
static KeyEvent_t fifo[32];
static unsigned rtc_calls, face_calls, oled_calls;
static unsigned discarded;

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
        CHECK(logs < 2200);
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

void Log_Init(void) {}
void Log_Printf(const char *tag, const char *fmt, ...)
{
    (void)fmt;
    if (test == 18) {
        ++discarded;
        return;
    }
    if (!strcmp(tag, "KEY")) ++logs;
}
HAL_StatusTypeDef OLED_Init(void) { ++oled_calls; return test == 16 ? HAL_ERROR : HAL_OK; }
HAL_StatusTypeDef OLED_Update(void) { return HAL_OK; }
void OLED_Clear(void) {}
void OLED_DrawString(int16_t x, int16_t y, const char *s, uint8_t c)
{ (void)x; (void)y; (void)s; (void)c; }
HAL_StatusTypeDef WatchRTC_Init(void)
{
    ++rtc_calls;
    return test == 11 && rtc_calls == 1 ? HAL_ERROR : HAL_OK;
}
uint8_t WatchRTC_TimeInvalid(void) { return 0; }
HAL_StatusTypeDef WatchRTC_Get(WatchDateTime *t)
{
    *t = (WatchDateTime){2026, 1, 1, 0, 0, 0};
    return HAL_OK;
}
HAL_StatusTypeDef WatchFace_Update(const WatchDateTime *now, const WatchDateTime *prev)
{
    CHECK(now->year == 2026);
    if (test == 19) {
        CHECK(!prev);
        tick += 120;
        return ++face_calls == 1 ? HAL_ERROR : HAL_OK;
    }
    CHECK((prev == NULL) == (face_calls == 0));
    ++face_calls;
    return HAL_OK;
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
        CHECK(WatchApp_Step() == 2000 && rtc_calls == 0);
        CHECK(WatchApp_Step() == 100 && rtc_calls == 1);
        tick += 4999;
        CHECK(WatchApp_Step() == 100 && rtc_calls == 1);
        ++tick;
        CHECK(WatchApp_Step() == 100 && rtc_calls == 2 && face_calls == 1);
        break;
    case 12:
        tick = UINT32_MAX - 50;
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        CHECK(tick == 1949 && logs && !rtc_calls);
        WatchApp_Wait(WatchApp_Step());
        CHECK(tick == 2049 && face_calls == 1);
        CHECK(WatchApp_Step() == 100 && face_calls == 2);
        break;
    case 13:
    case 14:
        WatchApp_Init();
        WatchApp_Wait(WatchApp_Step());
        CHECK(!scan && key_diag.start_failed && tick == 2000);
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
        CHECK(discarded == 2 && count == 0 && tick == 160);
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
    default: return 1;
    }
    return 0;
}
