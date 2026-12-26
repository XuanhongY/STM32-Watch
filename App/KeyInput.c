#include "KeyInput.h"
#include "BSP_Key.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "cmsis_os2.h"

enum { PERIOD = 10, CAPACITY = 32, RESERVED = 8, STACK_BYTES = 768 };
_Static_assert(configSUPPORT_STATIC_ALLOCATION && configTICK_RATE_HZ == 1000 &&
               sizeof(TickType_t) == 4, "Key timestamps require 32-bit millisecond ticks");
_Static_assert(STACK_BYTES % sizeof(StackType_t) == 0 && KEY_ID_COUNT <= 8,
               "Check stack depth and pressed mask");
_Static_assert(osPriorityNormal1 < configMAX_PRIORITIES, "Invalid key priority");

static const ButtonConfig_t repeat = BUTTON_CONFIG_DEFAULT(true);
static const ButtonConfig_t single = BUTTON_CONFIG_DEFAULT(false);
static Button_t keys[KEY_ID_COUNT];
static StaticTask_t scan_tcb;
_Alignas(8) static StackType_t scan_stack[STACK_BYTES / sizeof(StackType_t)];
static StaticQueue_t queue_cb;
static uint8_t storage[CAPACITY * sizeof(KeyEvent_t)];
static QueueHandle_t queue;
volatile KeyDiagnostics key_diag;

static void track_peak(uint32_t depth)
{
    if (depth > key_diag.queue_high_watermark) key_diag.queue_high_watermark = depth;
}

/* False means a lost critical event. Pure repeats may be shed earlier. */
static bool publish(uint32_t now, uint8_t id, uint8_t pressed, ButtonEvent_t bits)
{
    ++key_diag.event_generated;
    unsigned depth = uxQueueMessagesWaiting(queue);
    bool optional = KeyEvent_IsRepeat(bits);
    if (optional && depth >= CAPACITY - RESERVED) {
        ++key_diag.repeat_dropped;
        return true;
    }

    if (bits <= UINT16_MAX) {
        KeyEvent_t event = {now, (uint16_t)bits, id, pressed};
        if (xQueueSend(queue, &event, 0) == pdPASS) {
            ++key_diag.event_enqueued;
            track_peak(depth + 1U);
            return true;
        }
    }
    if (optional) ++key_diag.repeat_dropped;
    else ++key_diag.critical_dropped;
    return optional;
}

static void scan_task(void *argument)
{
    (void)argument;
    TickType_t anchor = xTaskGetTickCount();
    uint32_t last = anchor;
    uint8_t pressed = 0;
    bool pending = false;

    for (;;) {
        uint32_t now = xTaskGetTickCount();
        uint32_t gap = now - last;
        last = now;
        if (gap > key_diag.max_scan_interval_ms) key_diag.max_scan_interval_ms = gap;
        ++key_diag.scan_count;

        for (unsigned i = 0; i < KEY_ID_COUNT; ++i) {
            ButtonEvent_t bits = Button_Update(&keys[i], BSP_Key_Read((KeyId_t)i), now);
            if (!bits) continue;
            if (bits & BUTTON_EVENT_PRESS) pressed |= (uint8_t)(1U << i);
            if (bits & BUTTON_EVENT_RELEASE) pressed &= (uint8_t)~(1U << i);
            if (!publish(now, (uint8_t)i, pressed, bits)) pending = true;
        }

        /* Preserve FIFO order. A quiet keyboard must also repair a lost release. */
        if (pending) {
            KeyEvent_t sync = {now, 0, KEY_ID_COUNT, pressed};
            if (xQueueSend(queue, &sync, 0) == pdPASS) {
                pending = false;
                ++key_diag.sync_enqueued;
                track_peak(uxQueueMessagesWaiting(queue));
            }
        }
        if (key_diag.scan_count % 100U == 0)
            key_diag.key_stack_min_words = uxTaskGetStackHighWaterMark(NULL);
        TickType_t end = xTaskGetTickCount();
        if (end - anchor >= PERIOD) {
            ++key_diag.scan_deadline_miss;
            anchor = end;
        }
        vTaskDelayUntil(&anchor, PERIOD);
    }
}

bool KeyInput_Start(void)
{
    for (unsigned i = 0; i < KEY_ID_COUNT; ++i)
        if (!Button_Init(&keys[i], i == KEY_ID_OK ? &single : &repeat)) return false;

    queue = xQueueCreateStatic(CAPACITY, sizeof(KeyEvent_t), storage, &queue_cb);
    if (!queue) return false;
    /* The higher priority task can run immediately, before create returns. */
    if (!xTaskCreateStatic(scan_task, "KeyScanTask", STACK_BYTES / sizeof(StackType_t),
                           NULL, osPriorityNormal1, scan_stack, &scan_tcb)) {
        queue = NULL;
        return false;
    }
    return true;
}

bool KeyInput_Receive(KeyEvent_t *event, uint32_t timeout_ticks)
{
    if (!queue) {
        vTaskDelay(timeout_ticks);
        return false;
    }
    if (xQueueReceive(queue, event, timeout_ticks) != pdTRUE) return false;
    if (event->events) ++key_diag.event_consumed;
    else ++key_diag.sync_consumed;
    key_diag.app_pressed_mask = event->pressed_mask;
    uint32_t latency = xTaskGetTickCount() - event->timestamp_ms;
    if (latency > key_diag.max_event_latency_ms) key_diag.max_event_latency_ms = latency;
    return true;
}
