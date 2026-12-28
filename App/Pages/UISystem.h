#ifndef UI_SYSTEM_H
#define UI_SYSTEM_H

#include "MenuModel.h"

#define SYSTEM_NA UINT32_MAX
enum { SYS_DEVICE, SYS_MEMORY, SYS_STORAGE, SYS_VERSION, SYS_HEAP, SYS_STACK,
       SYS_LIST };

typedef struct {
    uint32_t cpu_mhz, flash, flash_capacity, ram, ram_capacity;
    uint32_t heap_free, heap_min, app_stack, key_stack;
    const char *version, *commit, *worktree, *build;
    uint16_t images;
    bool flash_ready;
    const char *settings;
} SystemMetrics;

extern const MenuDef system_menu;
void SystemMetrics_Read(SystemMetrics *metrics);
void UISystem_Draw(unsigned view, unsigned selection, const SystemMetrics *metrics);

#endif
