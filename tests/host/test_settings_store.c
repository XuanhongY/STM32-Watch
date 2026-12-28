#include "SettingsStore.h"
#include "ImageStore.h"
#include "CRC32.h"
#include "nor.h"
#include "spi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

static uint32_t tick;
uint32_t HAL_GetTick(void) { return tick; }
GPIO_TypeDef port_a, port_b;

static const WatchSettings first = {55, 5}, second = {65, 0}, third = {95, 120};

static void expect(WatchSettings expected)
{
    WatchSettings actual = {0};
    CHECK(SettingsStore_Load(&actual) == W25QXX_OK);
    CHECK(actual.brightness == expected.brightness);
    CHECK(actual.screen_off_seconds == expected.screen_off_seconds);
}

static W25QXX_Result complete(void)
{
    for (unsigned i = 0; i < 80; ++i) {
        W25QXX_Result result = SettingsStore_Poll();
        if (result != W25QXX_PENDING) return result;
        tick += 10;
    }
    CHECK(false);
    return W25QXX_ERROR_TIMEOUT;
}

static void save(WatchSettings values)
{
    uint32_t start = tick;
    CHECK(SettingsStore_Save(values) == W25QXX_PENDING);
    CHECK(complete() == W25QXX_OK);
    printf("Simulated save under 10 ms polling: %lu ms\n", (unsigned long)(tick - start));
}

static void rewrite_crc(uint8_t *record)
{
    uint32_t crc = CRC32_Update(UINT32_MAX, record, 14) ^ UINT32_MAX;
    for (unsigned i = 0; i < 4; ++i) record[14 + i] = (uint8_t)(crc >> (8U * i));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    int test = atoi(argv[1]);
    Nor_Reset();
    if (test == 1) {
        expect((WatchSettings){50, 30});
        CHECK(SettingsStore_Save((WatchSettings){50, 30}) == W25QXX_OK);
        CHECK(!nor_programs && !nor_erases);
        return 0;
    }
    save(first);
    CHECK(nor_erases == 1 && nor_programs == 2);
    if (test == 2) {
        Nor_PowerCycle();
        expect(first);
        CHECK(SettingsStore_Save(first) == W25QXX_OK && nor_programs == 2 && nor_erases == 1);
        return 0;
    }
    if (test == 16) {
        nor_present = false;
        WatchSettings actual = {100, 60};
        CHECK(SettingsStore_Load(&actual) == W25QXX_ERROR_DEVICE);
        CHECK(actual.brightness == 100 && actual.screen_off_seconds == 60);
        CHECK(SettingsStore_Save(second) == W25QXX_ERROR_DEVICE && nor_erases == 1);
        Nor_PowerCycle();
        expect(first);
        return 0;
    }
    if (test == 17) {
        nor_read_error_address = W25QXX_SETTINGS_BASE + W25QXX_SECTOR_SIZE + 256U;
        CHECK(SettingsStore_Save(second) == W25QXX_ERROR_SPI && nor_erases == 1);
        return 0;
    }
    save(second);
    uint8_t *a = nor_settings, *b = nor_settings + W25QXX_SECTOR_SIZE;
    CHECK(a[8] == 1 && b[8] == 2 && b[256] != 0xFF);
    switch (test) {
    case 3:
        save(third);
        Nor_PowerCycle();
        expect(third);
        CHECK(a[8] == 3 && b[8] == 2 && nor_erases == 3 && nor_programs == 6);
        return 0;
    case 4: b[14] ^= 1U; break;
    case 5: b[4] = 2; rewrite_crc(b); break;
    case 6: b[6] = 3; rewrite_crc(b); break;
    case 7: b[12] = 64; rewrite_crc(b); break;
    case 8: b[13] = 7; rewrite_crc(b); break;
    case 9:
        memset(a + 8, 0xFF, 4);
        memset(b + 8, 0, 4);
        rewrite_crc(a);
        rewrite_crc(b);
        expect(second);
        save(third);
        CHECK(a[8] == 1);
        expect(third);
        return 0;
    case 10: nor_cut_erase = nor_erases + 1; nor_cut_bytes = 11; break;
    case 11: nor_cut_program = nor_programs + 1; nor_cut_bytes = 13; break;
    case 12: nor_cut_program = nor_programs + 2; nor_cut_bytes = 2; break;
    case 13: nor_verify_mismatch = nor_programs + 1; break;
    case 14: break;
    case 15:
        nor_bytes[0] = 0x17;
        nor_bytes[sizeof nor_bytes - 1] = 0x51;
        CHECK(W25QXX_StartErase(W25QXX_SETTINGS_BASE) == W25QXX_ERROR_RANGE);
        CHECK(W25QXX_StartSettingsErase(2) == W25QXX_ERROR_RANGE);
        CHECK(W25QXX_StartSettingsProgram(1, 4095, a, 2) == W25QXX_ERROR_RANGE);
        CHECK(ImageStore_Delete(IMAGE_SLOTS) == IMAGE_INVALID);
        save(third);
        CHECK(nor_bytes[0] == 0x17 && nor_bytes[sizeof nor_bytes - 1] == 0x51);
        return 0;
    case 18: nor_cut_program = nor_programs + 2; nor_cut_bytes = 4; break;
    default: return 1;
    }
    if (test >= 4 && test <= 8) {
        expect(first);
        return 0;
    }
    uint8_t previous[260];
    memcpy(previous, b, sizeof previous);
    CHECK(SettingsStore_Save(third) == W25QXX_PENDING);
    if (test == 14) {
        CHECK(SettingsStore_Poll() == W25QXX_PENDING); /* NOR accepted the erase. */
        nor_busy_forever = true;
    }
    W25QXX_Result failure = complete();
    CHECK(failure == (test == 13 ? W25QXX_ERROR_VERIFY :
                      test == 14 ? W25QXX_ERROR_TIMEOUT : W25QXX_ERROR_SPI));
    CHECK(!memcmp(previous, b, sizeof previous));
    Nor_PowerCycle();
    expect(test == 18 ? third : second);
    if (test == 18) {
        CHECK(SettingsStore_Save(third) == W25QXX_OK);
        save(first);
        CHECK(b[8] == 4 && a[8] == 3);
        expect(first);
    } else {
        save(third);
        expect(third);
    }
    return 0;
}
