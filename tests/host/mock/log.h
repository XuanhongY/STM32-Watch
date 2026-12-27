void Log_Init(void);
void Log_Printf(const char *, const char *, ...);
#define LOG(tag, ...) Log_Printf(tag, __VA_ARGS__)
