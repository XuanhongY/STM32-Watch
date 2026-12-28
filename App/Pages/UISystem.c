#include "UISystem.h"
#include "UIWidgets.h"
#include "UIIcons.h"
#include "OLED_Text.h"
#include <string.h>

static const MenuItem entries[] = {
    {"Device Info", SYS_DEVICE, false}, {"Memory", SYS_MEMORY, false},
    {"Storage", SYS_STORAGE, false}, {"Version", SYS_VERSION, false}
};
const MenuDef system_menu = {entries, 4, MENU_LIST};

static void text_row(int16_t y, const char *label, const char *value)
{
    OLED_DrawString(4, y, label, OLED_WHITE);
    OLED_DrawString((int16_t)(124 - strlen(value) * OLED_CHAR_WIDTH), y, value, OLED_WHITE);
}

static void number_row(int16_t y, const char *label, uint32_t value, const char *unit)
{
    if (value == SYSTEM_NA) {
        text_row(y, label, "N/A");
        return;
    }
    OLED_DrawString(4, y, label, OLED_WHITE);
    int16_t unit_x = (int16_t)(124 - strlen(unit) * OLED_CHAR_WIDTH);
    int16_t x = unit_x - OLED_CHAR_WIDTH - (*unit ? 4 : 0);
    for (uint32_t n = value; n >= 10; n /= 10U) x -= OLED_CHAR_WIDTH;
    OLED_DrawUInt(x, y, value, 1, OLED_WHITE);
    OLED_DrawString(unit_x, y, unit, OLED_WHITE);
}

void UISystem_Draw(unsigned view, unsigned selection, const SystemMetrics *m)
{
    static const char *const titles[] = {
        "DEVICE INFO", "MEMORY 1/3", "STORAGE", "VERSION", "MEMORY 2/3", "MEMORY 3/3"
    };
    OLED_Clear();
    if (view == SYS_LIST) {
        for (unsigned i = 0; i < system_menu.count; ++i)
            UI_DrawListItem((int16_t)(i * UI_ROW_HEIGHT), entries[i].label, i == selection);
        return;
    }
    OLED_DrawString(4, 3, titles[view], OLED_WHITE);
    UIDecoration_Draw(UI_DECOR_STAR_SMALL, 116, 2, false);
    switch (view) {
    case SYS_DEVICE:
        text_row(16, "MCU", "STM32F103C8T6");
        number_row(28, "CPU", m->cpu_mhz, "MHz");
        text_row(40, "OLED", "128x64");
        text_row(52, "NOR", "W25Q128");
        break;
    case SYS_MEMORY:
        number_row(17, "Flash used", m->flash, "B");
        UI_DrawProgressBar(4, 27, 120, 7, 0, (int32_t)m->flash_capacity, (int32_t)m->flash);
        number_row(39, "SRAM linked", m->ram, "B");
        UI_DrawProgressBar(4, 48, 120, 7, 0, (int32_t)m->ram_capacity, (int32_t)m->ram);
        OLED_DrawString(70, 56, "OK: NEXT", OLED_WHITE);
        break;
    case SYS_HEAP:
        number_row(19, "Heap free", m->heap_free, "B");
        number_row(34, "Heap min", m->heap_min, "B");
        break;
    case SYS_STACK:
        number_row(19, "WatchApp min", m->app_stack, "B");
        number_row(34, "KeyScan min", m->key_stack, "B");
        break;
    case SYS_STORAGE:
        text_row(16, "W25Q128", m->flash_ready ? "Detected" : "Unknown");
        text_row(28, "Capacity", m->flash_ready ? "16 MiB" : "N/A");
        number_row(40, "Gallery", m->images == UINT16_MAX ? SYSTEM_NA : m->images, "");
        text_row(52, "Settings", m->settings);
        break;
    case SYS_VERSION:
        text_row(16, "Firmware", m->version);
        text_row(28, "Git", m->commit);
        text_row(40, "Worktree", m->worktree);
        text_row(52, "Build", m->build);
        break;
    }
    if (view == SYS_HEAP || view == SYS_STACK)
        OLED_DrawString(4, 53, "OK: NEXT  HOLD: BACK", OLED_WHITE);
}
