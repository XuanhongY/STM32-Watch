#ifndef WATCH_APP_H
#define WATCH_APP_H

#include "WatchCalendar.h"

/* USB 初始化后由 defaultTask 调用一次。 */
void WatchApp_Init(void);

/* 在同一任务内执行一轮，返回下一轮前应等待的 RTOS tick 数。 */
uint32_t WatchApp_Step(void);

/* Consume key events until the next device step is due. */
void WatchApp_Wait(uint32_t ticks);

typedef enum { WATCH_TIME_VALID, WATCH_TIME_OUT_OF_RANGE, WATCH_TIME_UNAVAILABLE } WatchTimeResult;

/* 仅供应用任务中的页面编辑事务调用。 */
WatchTimeResult WatchApp_ReadTime(WatchDateTime *time);
bool WatchApp_CommitTime(const WatchDateTime *time);
void WatchApp_SettingsChanged(void);
void WatchApp_RequestReset(void);

#endif
