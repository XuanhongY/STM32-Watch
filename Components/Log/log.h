#ifndef LOG_H
#define LOG_H

/* 日志功能开关 */
#define LOG_ENABLE      1

/* 日志最大长度 */
#define LOG_MAX_LEN     128

#if LOG_ENABLE

void Log_Init(void);

void Log_Printf(const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

#define LOG(tag, ...) Log_Printf(tag, __VA_ARGS__)

#else

#define Log_Init()    ((void)0)
#define LOG(...)      ((void)0)

#endif

#endif