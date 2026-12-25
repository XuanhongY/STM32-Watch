#ifndef WATCH_APP_H
#define WATCH_APP_H

#include <stdint.h>

/* USB 初始化后由 defaultTask 调用一次。 */
void WatchApp_Init(void);

/* 在同一任务内执行一轮，返回下一轮前应等待的 RTOS tick 数。 */
uint32_t WatchApp_Step(void);

#endif
