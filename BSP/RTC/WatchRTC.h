#ifndef WATCH_RTC_H
#define WATCH_RTC_H

#include "main.h"

typedef struct {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
} WatchDateTime;

/* 同一任务内使用，支持 2000-2099 年，24 小时制。占用 BKP_DR1。 */
/* LSE 启动期间返回 HAL_BUSY，由应用定期继续调用，超时返回 HAL_TIMEOUT。 */
HAL_StatusTypeDef WatchRTC_Init(void);
HAL_StatusTypeDef WatchRTC_Get(WatchDateTime *time);
/* Get 失败后区分超出日历范围和硬件故障。前者允许显式 Set 校时。 */
uint8_t WatchRTC_TimeInvalid(void);
HAL_StatusTypeDef WatchRTC_Set(const WatchDateTime *time);

#endif
