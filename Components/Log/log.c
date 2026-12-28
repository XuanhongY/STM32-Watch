#include "log.h"

#if LOG_ENABLE

#include "main.h"
#include "usbd_cdc_if.h"

#include "FreeRTOS.h"
#include "semphr.h"

#include <stdio.h>
#include <stdarg.h>

_Static_assert(LOG_MAX_LEN <= APP_TX_DATA_SIZE, "CDC TX must hold a full log line");

static uint32_t dropped;

static void count_drop(void)
{
    taskENTER_CRITICAL();
    ++dropped;
    taskEXIT_CRITICAL();
}

uint32_t Log_GetDroppedCount(void)
{
    taskENTER_CRITICAL();
    uint32_t value = dropped;
    taskEXIT_CRITICAL();
    return value;
}

/* 日志发送缓冲区 */
static uint8_t log_buffer[LOG_MAX_LEN];

/* 日志互斥锁 */
static SemaphoreHandle_t log_mutex = NULL;


/**
 * @brief 日志模块初始化，启动阶段调用一次
 */
void Log_Init(void)
{
    log_mutex = xSemaphoreCreateMutex();
}


/**
 * @brief 日志格式化输出，仅允许任务上下文调用
 * @param tag 模块名称
 * @param fmt 格式化字符串
 */
void Log_Printf(const char *tag, const char *fmt, ...)
{
    if (log_mutex == NULL || tag == NULL || fmt == NULL)
    {
        count_drop();
        return;
    }

    /* 获取互斥锁，失败直接放弃本次日志 */
    if (xSemaphoreTake(log_mutex, 0) != pdTRUE)
    {
        count_drop();
        return;
    }

    /* 格式化日志前缀 */
    int len = snprintf(
        (char *)log_buffer,
        LOG_MAX_LEN - 2,
        "[%08lu][%s] ",
        (unsigned long)HAL_GetTick(),
        tag
    );

    if (len < 0 || len >= LOG_MAX_LEN - 2)
    {
        goto exit;
    }

    /* 格式化日志正文 */
    va_list args;

    va_start(args, fmt);

    int ret = vsnprintf(
        (char *)&log_buffer[len],
        LOG_MAX_LEN - len - 2,
        fmt,
        args
    );

    va_end(args);

    if (ret < 0)
    {
        goto exit;
    }

    /* 防止字符串截断后长度越界 */
    if (ret >= LOG_MAX_LEN - len - 2)
    {
        len = LOG_MAX_LEN - 3;
    }
    else
    {
        len += ret;
    }

    /* 添加回车换行 */
    log_buffer[len++] = '\r';
    log_buffer[len++] = '\n';
    log_buffer[len] = '\0';

    /* USB发送 */
    if (CDC_Transmit_FS(log_buffer, (uint16_t)len) == USBD_OK)
        goto done;

exit:
    count_drop();
done:
    xSemaphoreGive(log_mutex);
}

#endif
