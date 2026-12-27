#ifndef TEST_FREERTOS_H
#define TEST_FREERTOS_H
#include <stdint.h>
#include <stddef.h>
typedef uint32_t TickType_t, StackType_t, UBaseType_t;
typedef int BaseType_t, StaticQueue_t, StaticTask_t;
typedef void *QueueHandle_t, *TaskHandle_t;
#define configTICK_RATE_HZ 1000U
#define configSUPPORT_STATIC_ALLOCATION 1
#define configMAX_PRIORITIES 56
#define pdPASS 1
#define pdTRUE 1
size_t xPortGetFreeHeapSize(void);
size_t xPortGetMinimumEverFreeHeapSize(void);
#endif
