#include "UISystem.h"
#include "WatchVersion.h"
#include "main.h"
#include "KeyInput.h"
#include "FreeRTOS.h"

extern const char __watch_flash_used, __watch_flash_capacity;
extern const char __watch_ram_used, __watch_ram_capacity;
extern bool watch_app_metrics_ready;

void SystemMetrics_Read(SystemMetrics *m)
{
    m->cpu_mhz = HAL_RCC_GetHCLKFreq() / 1000000U;
    m->flash = (uint32_t)(uintptr_t)&__watch_flash_used;
    m->flash_capacity = (uint32_t)(uintptr_t)&__watch_flash_capacity;
    m->ram = (uint32_t)(uintptr_t)&__watch_ram_used;
    m->ram_capacity = (uint32_t)(uintptr_t)&__watch_ram_capacity;
    m->heap_free = watch_app_metrics_ready ? key_diag.heap_free_bytes : SYSTEM_NA;
    m->heap_min = watch_app_metrics_ready ? key_diag.heap_min_bytes : SYSTEM_NA;
    m->app_stack = watch_app_metrics_ready ? key_diag.app_stack_min_words * sizeof(StackType_t) : SYSTEM_NA;
    m->key_stack = key_diag.scan_count >= 100 ? key_diag.key_stack_min_words * sizeof(StackType_t) : SYSTEM_NA;
    m->version = WATCH_VERSION;
    m->commit = WATCH_COMMIT;
    m->worktree = WATCH_WORKTREE;
    m->build = WATCH_BUILD;
}
