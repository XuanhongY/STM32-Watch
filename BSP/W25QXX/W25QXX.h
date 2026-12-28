#ifndef WATCH_W25QXX_H
#define WATCH_W25QXX_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define W25QXX_CAPACITY 0x01000000UL
#define W25QXX_ID 0xEF4018UL
#define W25QXX_WRITE_BASE 0x100000UL
#define W25QXX_WRITE_LIMIT 0x500000UL /* exclusive */
#define W25QXX_SECTOR_SIZE 4096U
#define W25QXX_SETTINGS_BASE 0x500000UL
#define W25QXX_SETTINGS_SLOTS 2U

typedef enum {
    W25QXX_OK, W25QXX_ERROR_PARAM, W25QXX_ERROR_TIMEOUT, W25QXX_ERROR_SPI,
    W25QXX_ERROR_DEVICE, W25QXX_ERROR_RANGE, W25QXX_ERROR_BUSY,
    W25QXX_ERROR_BUS_BUSY, W25QXX_PENDING, W25QXX_ERROR_WEL, W25QXX_ERROR_VERIFY
} W25QXX_Result;

typedef struct {
    uint32_t jedec_id;
    uint8_t recognized;
    uint8_t last_hal_error; /* Most recent non-OK HAL_StatusTypeDef */
} W25QXX_Info;

/* Single task, after MX_GPIO_Init and MX_SPI2_Init. */
W25QXX_Result W25QXX_Init(void);
W25QXX_Result W25QXX_ReadJEDECID(uint32_t *id);
W25QXX_Result W25QXX_ReadStatus(unsigned reg, uint8_t *value);
W25QXX_Result W25QXX_IsBusy(bool *busy);
W25QXX_Result W25QXX_Read(uint32_t address, uint8_t *dst, size_t length);
const W25QXX_Info *W25QXX_GetInfo(void);

/* One write job. Source stays valid until PollWrite stops returning PENDING.
 * Program verifies the exact bytes and never erases. Erase needs an aligned address.
 * Keep polling in task context. These two address-based APIs only write images. */
W25QXX_Result W25QXX_StartProgram(uint32_t address, const uint8_t *src, size_t length);
W25QXX_Result W25QXX_StartErase(uint32_t address);
W25QXX_Result W25QXX_StartSettingsProgram(unsigned slot, unsigned offset,
                                          const uint8_t *src, size_t length);
W25QXX_Result W25QXX_StartSettingsErase(unsigned slot);
W25QXX_Result W25QXX_PollWrite(void);
#endif
