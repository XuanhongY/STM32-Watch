#include "FreeRTOS.h"
TaskHandle_t xTaskCreateStatic(void (*fn)(void *), const char *, unsigned, void *,
                               unsigned, StackType_t *, StaticTask_t *);
TickType_t xTaskGetTickCount(void);
void vTaskDelayUntil(TickType_t *, TickType_t);
void vTaskDelay(TickType_t);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t);
