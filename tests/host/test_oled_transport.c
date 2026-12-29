#include "OLED.h"
#include "OLED_Timing.h"
#include "WatchFace.h"
#include "i2c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

I2C_HandleTypeDef hi2c1;
static unsigned writes, data_writes, fail_at;
static uint32_t tick = UINT32_MAX - 15U;
uint32_t HAL_GetTick(void) { return tick; }
static uint8_t commands[3];
static struct {
    unsigned page, column, length;
    uint8_t bytes[OLED_WIDTH];
} transfer[OLED_PAGE_NUM];

HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *bus, uint16_t addr, uint16_t control,
                                    uint16_t address_size, const uint8_t *bytes, uint16_t length,
                                    uint32_t timeout)
{
    CHECK(bus == &hi2c1 && addr == OLED_ADDR && address_size == I2C_MEMADD_SIZE_8BIT);
    CHECK(timeout == OLED_TIMEOUT && bytes && length);
    ++tick;
    if (++writes == fail_at) return HAL_TIMEOUT;
    if (control == OLED_CMD) {
        CHECK(length <= 2);
        commands[0] = commands[1];
        commands[1] = commands[2];
        commands[2] = bytes[0];
    } else {
        CHECK(control == OLED_DATA && length <= OLED_WIDTH && data_writes < OLED_PAGE_NUM);
        unsigned n = data_writes++;
        CHECK((commands[0] & 0xf0) == 0xb0 && (commands[1] & 0xf0) == 0);
        CHECK((commands[2] & 0xf0) == 0x10);
        transfer[n].page = commands[0] & 0x0f;
        transfer[n].column = ((commands[2] & 0x0fU) << 4) | commands[1];
        transfer[n].length = length;
        memcpy(transfer[n].bytes, bytes, length);
    }
    return HAL_OK;
}

HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *bus, uint16_t addr, uint32_t trials,
                                       uint32_t timeout)
{
    CHECK(bus == &hi2c1 && addr == OLED_ADDR && trials == 3 && timeout == OLED_TIMEOUT);
    return HAL_OK;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    OLED_TimingInit();
    CHECK(!watch_ui_timing.uses_cycles && watch_ui_timing.ticks_per_second == 1000);
    switch (atoi(argv[1])) {
    case 1: {
        WatchDateTime now = {.year = 2026, .month = 1, .day = 2, .hour = 3, .minute = 4, .second = 5};
        CHECK(WatchFace_Update(&now, NULL) == HAL_OK && data_writes == 8 && writes == 32);
        for (unsigned i = 0; i < OLED_PAGE_NUM; ++i)
            CHECK(transfer[i].page == i && transfer[i].column == 2 && transfer[i].length == 128);
        CHECK(OLED_GetPixel(64, 30) && !OLED_GetPixel(0, 0));
        writes = data_writes = 0;
        CHECK(WatchFace_Update(&now, &now) == HAL_OK && writes == 0);
        WatchDateTime previous = now;
        ++now.second;
        CHECK(WatchFace_Update(&now, &previous) == HAL_OK && data_writes == 2 && writes == 8);
        CHECK(transfer[0].page == 5 && transfer[1].page == 6);
        CHECK(transfer[0].column == 110 && transfer[1].column == 110);
        CHECK(transfer[0].length == 12 && transfer[1].length == 12);
        CHECK(watch_ui_timing.full_flush.count == 1 && watch_ui_timing.full_flush.last_ticks == 32);
        CHECK(watch_ui_timing.partial_flush.count == 1 && watch_ui_timing.partial_flush.last_ticks == 8);
        break;
    }
    case 2: {
        uint8_t pixels[OLED_WIDTH] = {0x01, 0x80, 0x55};
        pixels[OLED_WIDTH - 1] = 0xfe;
        OLED_Clear();
        CHECK(OLED_SetPage(3, pixels));
        CHECK(writes == 0 && OLED_Update() == HAL_OK && data_writes == 8);
        CHECK(memcmp(transfer[3].bytes, pixels, sizeof pixels) == 0);
        CHECK(transfer[2].bytes[0] == 0 && transfer[4].bytes[0] == 0);
        writes = data_writes = 0;
        fail_at = 3;
        CHECK(OLED_Update() == HAL_TIMEOUT && writes == 3 && data_writes == 0);
        CHECK(watch_ui_timing.full_flush.count == 1 && watch_ui_timing.full_flush.failures == 1);
        CHECK(watch_ui_timing.full_flush.min_ticks == 32 && watch_ui_timing.full_flush.max_ticks == 32);
        CHECK(watch_ui_timing.full_flush.total_ticks == 32 && watch_ui_timing.partial_flush.count == 0);
        break;
    }
    default: return 1;
    }
    return 0;
}
