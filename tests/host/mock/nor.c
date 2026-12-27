#include "nor.h"
#include "spi.h"
#include "W25QXX.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(expr) do { if (!(expr)) { fprintf(stderr, "NOR mock line %d\n", __LINE__); abort(); } } while (0)

SPI_HandleTypeDef hspi2;
uint8_t nor_bytes[0x400000];
unsigned nor_programs, nor_erases, nor_headers, nor_fail_program;
bool nor_wel_fail, nor_busy_forever, nor_present;
static bool selected, wel;
static uint8_t command, data[256];
static unsigned offset;
static uint32_t address, started, busy_ms;

uint32_t __get_IPSR(void) { return 0; }

void Nor_Reset(void)
{
    memset(nor_bytes, 0xFF, sizeof nor_bytes);
    nor_programs = nor_erases = nor_headers = nor_fail_program = 0;
    nor_wel_fail = nor_busy_forever = selected = wel = false;
    nor_present = true;
    busy_ms = 0;
}

static bool busy(void)
{
    return busy_ms && (nor_busy_forever || HAL_GetTick() - started < busy_ms);
}

static size_t relative_address(void)
{
    REQUIRE(address >= W25QXX_WRITE_BASE && address < W25QXX_WRITE_LIMIT);
    return address - W25QXX_WRITE_BASE;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState value)
{
    REQUIRE(port == GPIOB && pin == GPIO_PIN_12);
    REQUIRE(selected == (value == GPIO_PIN_SET));
    selected = !selected;
    if (selected) {
        command = 0;
        offset = 0;
    } else if (!busy() && nor_present) {
        if (command == 0x06 && !nor_wel_fail) wel = true;
        if (command == 0x02 && wel && offset) {
            size_t where = relative_address();
            REQUIRE(offset <= 256U - (address & 255U));
            for (unsigned i = 0; i < offset; ++i) nor_bytes[where + i] &= data[i];
            ++nor_programs;
            started = HAL_GetTick();
            busy_ms = 3;
            wel = false;
        }
        if (command == 0x20 && wel) {
            REQUIRE(address % W25QXX_SECTOR_SIZE == 0);
            memset(nor_bytes + relative_address(), 0xFF, W25QXX_SECTOR_SIZE);
            ++nor_erases;
            started = HAL_GetTick();
            busy_ms = 400;
            wel = false;
        }
    }
}

HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *handle, const uint8_t *tx,
                                         uint8_t *rx, uint16_t count, uint32_t timeout)
{
    REQUIRE(selected && handle == &hspi2 && count && timeout && timeout <= 20);
    if (!nor_present) {
        memset(rx, 0xFF, count);
        return HAL_OK;
    }
    if (command == 0) {
        uint8_t op = tx[0];
        if (op == 0x02 || op == 0x03 || op == 0x20) {
            REQUIRE(count == 4);
            address = ((uint32_t)tx[1] << 16) | ((uint32_t)tx[2] << 8) | tx[3];
            if (op == 0x02 && nor_fail_program == nor_programs + 1) return HAL_ERROR;
            if (op == 0x03 && address % W25QXX_SECTOR_SIZE == 0) ++nor_headers;
        } else REQUIRE(count == 1 && (op == 0x05 || op == 0x06 || op == 0x9F ||
                                      op == 0x35 || op == 0x15));
        command = op;
        memset(rx, 0xFF, count);
    } else if (command == 0x02) {
        REQUIRE(offset + count <= sizeof data);
        memcpy(data + offset, tx, count);
        offset += count;
        memset(rx, 0xFF, count);
    } else if (command == 0x03) {
        REQUIRE(!busy());
        if (address < W25QXX_WRITE_BASE || address >= W25QXX_WRITE_LIMIT)
            memset(rx, 0xFF, count);
        else {
            size_t where = relative_address();
            REQUIRE(count <= sizeof nor_bytes - where);
            memcpy(rx, nor_bytes + where, count);
        }
    } else if (command == 0x9F) {
        static const uint8_t id[] = {0xEF, 0x40, 0x18};
        REQUIRE(count == sizeof id);
        memcpy(rx, id, sizeof id);
    } else {
        REQUIRE((command == 0x05 || command == 0x35 || command == 0x15) && count == 1);
        rx[0] = command == 0x05 ? (uint8_t)((busy() ? 1U : 0U) | (wel ? 2U : 0U)) : 0;
    }
    return HAL_OK;
}
