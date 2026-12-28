#include "W25QXX.h"
#include "spi.h"
#include <string.h>

static W25QXX_Info info;
enum { TRANSFER_TIMEOUT_MS = 10, READ_CHUNK = 256 };
_Static_assert(W25QXX_SETTINGS_BASE >= W25QXX_WRITE_LIMIT &&
               W25QXX_SETTINGS_BASE % W25QXX_SECTOR_SIZE == 0 &&
               W25QXX_SETTINGS_BASE + W25QXX_SETTINGS_SLOTS * W25QXX_SECTOR_SIZE <= W25QXX_CAPACITY,
               "Settings sector geometry");

static struct {
    const uint8_t *src;
    uint32_t address, remaining, started;
    uint16_t page_left;
    uint8_t phase;
    bool erase;
} write_job;
enum { IDLE, ISSUE, WAIT_READY, VERIFY };

static W25QXX_Result transfer(const uint8_t *tx, uint8_t *rx, uint16_t size)
{
    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(&hspi2, tx, rx, size, TRANSFER_TIMEOUT_MS);
    if (status == HAL_OK) return W25QXX_OK;
    info.last_hal_error = (uint8_t)status;
    if (status == HAL_TIMEOUT) return W25QXX_ERROR_TIMEOUT;
    if (status == HAL_BUSY) return W25QXX_ERROR_BUS_BUSY;
    return W25QXX_ERROR_SPI;
}

const W25QXX_Info *W25QXX_GetInfo(void)
{
    return &info;
}

static W25QXX_Result transaction(uint8_t *header, uint16_t count, uint8_t *data, uint16_t n)
{
    if (__get_IPSR()) return W25QXX_ERROR_PARAM;
    HAL_GPIO_WritePin(FLASH_CS_GPIO_Port, FLASH_CS_Pin, GPIO_PIN_RESET);
    /* The blocking STM32F1 HAL sends each byte before overwriting it with RX.
     * In-place transfers discard the header reply and avoid a second data buffer. */
    W25QXX_Result result = transfer(header, header, count);
    if (result == W25QXX_OK && n) {
        memset(data, 0xFF, n);
        result = transfer(data, data, n);
    }
    HAL_GPIO_WritePin(FLASH_CS_GPIO_Port, FLASH_CS_Pin, GPIO_PIN_SET);
    return result;
}

W25QXX_Result W25QXX_ReadJEDECID(uint32_t *id)
{
    if (!id) return W25QXX_ERROR_PARAM;
    uint8_t cmd = 0x9F, bytes[3];
    W25QXX_Result result = transaction(&cmd, 1, bytes, sizeof bytes);
    if (result == W25QXX_OK)
        *id = ((uint32_t)bytes[0] << 16) | ((uint32_t)bytes[1] << 8) | bytes[2];
    return result;
}

W25QXX_Result W25QXX_Init(void)
{
    if (__get_IPSR()) return W25QXX_ERROR_PARAM;
    if (write_job.phase != IDLE) return W25QXX_ERROR_BUSY;
    info = (W25QXX_Info){0};
    W25QXX_Result result = W25QXX_ReadJEDECID(&info.jedec_id);
    if (result != W25QXX_OK) return result;
    info.recognized = info.jedec_id == W25QXX_ID;
    return info.recognized ? W25QXX_OK : W25QXX_ERROR_DEVICE;
}

W25QXX_Result W25QXX_ReadStatus(unsigned reg, uint8_t *value)
{
    static const uint8_t commands[] = {0x05, 0x35, 0x15};
    if (!value || reg < 1 || reg > 3) return W25QXX_ERROR_PARAM;
    uint8_t cmd = commands[reg - 1], byte;
    W25QXX_Result result = transaction(&cmd, 1, &byte, 1);
    if (result == W25QXX_OK) *value = byte;
    return result;
}

W25QXX_Result W25QXX_IsBusy(bool *busy)
{
    if (!busy) return W25QXX_ERROR_PARAM;
    uint8_t sr;
    W25QXX_Result result = W25QXX_ReadStatus(1, &sr);
    if (result == W25QXX_OK) *busy = (sr & 1U) != 0;
    return result;
}

W25QXX_Result W25QXX_Read(uint32_t address, uint8_t *dst, size_t length)
{
    if (__get_IPSR()) return W25QXX_ERROR_PARAM;
    if (address >= W25QXX_CAPACITY || length > W25QXX_CAPACITY - address)
        return W25QXX_ERROR_RANGE;
    if (!length) return W25QXX_OK;
    if (!dst) return W25QXX_ERROR_PARAM;
    if (!info.recognized) return W25QXX_ERROR_DEVICE;
    while (length) {
        bool busy;
        W25QXX_Result result = W25QXX_IsBusy(&busy);
        if (result != W25QXX_OK) return result;
        if (busy) return W25QXX_ERROR_BUSY;
        uint16_t n = (uint16_t)(length > READ_CHUNK ? READ_CHUNK : length);
        uint8_t header[] = {0x03, (uint8_t)(address >> 16), (uint8_t)(address >> 8), (uint8_t)address};
        result = transaction(header, sizeof header, dst, n);
        if (result != W25QXX_OK) return result;
        address += n;
        dst += n;
        length -= n;
    }
    return W25QXX_OK;
}

static W25QXX_Result start_write(uint32_t address, const uint8_t *src, size_t length, bool erase)
{
    if (__get_IPSR() || !length || (!erase && !src)) return W25QXX_ERROR_PARAM;
    if (!info.recognized) return W25QXX_ERROR_DEVICE;
    if (write_job.phase != IDLE) return W25QXX_ERROR_BUSY;
    write_job.address = address;
    write_job.src = src;
    write_job.remaining = (uint32_t)length;
    write_job.erase = erase;
    write_job.phase = ISSUE;
    return W25QXX_PENDING;
}

static bool image_range(uint32_t address, size_t length)
{
    return address >= W25QXX_WRITE_BASE && address < W25QXX_WRITE_LIMIT &&
           length <= W25QXX_WRITE_LIMIT - address;
}

W25QXX_Result W25QXX_StartProgram(uint32_t address, const uint8_t *src, size_t length)
{
    if (!length || !src || __get_IPSR()) return W25QXX_ERROR_PARAM;
    if (!image_range(address, length)) return W25QXX_ERROR_RANGE;
    return start_write(address, src, length, false);
}

W25QXX_Result W25QXX_StartErase(uint32_t address)
{
    if (address % W25QXX_SECTOR_SIZE || __get_IPSR()) return W25QXX_ERROR_PARAM;
    if (!image_range(address, W25QXX_SECTOR_SIZE)) return W25QXX_ERROR_RANGE;
    return start_write(address, NULL, W25QXX_SECTOR_SIZE, true);
}

W25QXX_Result W25QXX_StartSettingsProgram(unsigned slot, unsigned offset,
                                          const uint8_t *src, size_t length)
{
    if (slot >= W25QXX_SETTINGS_SLOTS || offset >= W25QXX_SECTOR_SIZE ||
        length > W25QXX_SECTOR_SIZE - offset) return W25QXX_ERROR_RANGE;
    return start_write(W25QXX_SETTINGS_BASE + slot * W25QXX_SECTOR_SIZE + offset,
                       src, length, false);
}

W25QXX_Result W25QXX_StartSettingsErase(unsigned slot)
{
    if (slot >= W25QXX_SETTINGS_SLOTS) return W25QXX_ERROR_RANGE;
    return start_write(W25QXX_SETTINGS_BASE + slot * W25QXX_SECTOR_SIZE,
                       NULL, W25QXX_SECTOR_SIZE, true);
}

static W25QXX_Result issue_write(void)
{
    uint8_t sr, cmd = 0x06;
    W25QXX_Result result = W25QXX_ReadStatus(1, &sr);
    if (result != W25QXX_OK) return result;
    if (sr & 1U) return W25QXX_ERROR_BUSY;
    result = transaction(&cmd, 1, NULL, 0);
    if (result != W25QXX_OK) return result;
    result = W25QXX_ReadStatus(1, &sr);
    if (result != W25QXX_OK) return result;
    if ((sr & 3U) != 2U) return W25QXX_ERROR_WEL;

    uint32_t address = write_job.address;
    uint8_t header[] = {write_job.erase ? 0x20U : 0x02U,
                        (uint8_t)(address >> 16), (uint8_t)(address >> 8), (uint8_t)address};
    uint16_t room = (uint16_t)(256U - (address & 255U));
    write_job.page_left = write_job.remaining < room ? (uint16_t)write_job.remaining : room;
    HAL_GPIO_WritePin(FLASH_CS_GPIO_Port, FLASH_CS_Pin, GPIO_PIN_RESET);
    result = transfer(header, header, sizeof header);
    uint8_t discard[32];
    for (uint16_t offset = 0; result == W25QXX_OK && !write_job.erase && offset < write_job.page_left;) {
        uint16_t n = write_job.page_left - offset;
        if (n > sizeof discard) n = sizeof discard;
        result = transfer(write_job.src + offset, discard, n);
        offset += n;
    }
    HAL_GPIO_WritePin(FLASH_CS_GPIO_Port, FLASH_CS_Pin, GPIO_PIN_SET);
    if (result != W25QXX_OK) return result;
    write_job.started = HAL_GetTick();
    write_job.phase = WAIT_READY;
    return W25QXX_PENDING;
}

static W25QXX_Result step_write(void)
{
    if (write_job.phase == ISSUE) return issue_write();
    if (write_job.phase == WAIT_READY) {
        uint8_t sr;
        W25QXX_Result result = W25QXX_ReadStatus(1, &sr);
        if (result != W25QXX_OK) return result;
        if (sr & 1U)
            return HAL_GetTick() - write_job.started >= (write_job.erase ? 500U : 20U)
                ? W25QXX_ERROR_TIMEOUT : W25QXX_PENDING;
        if (sr & 2U) return W25QXX_ERROR_WEL;
        if (write_job.erase) return W25QXX_OK;
        write_job.phase = VERIFY;
        return W25QXX_PENDING;
    }

    uint8_t actual[32];
    uint16_t n = write_job.page_left;
    if (n > sizeof actual) n = sizeof actual;
    W25QXX_Result result = W25QXX_Read(write_job.address, actual, n);
    if (result != W25QXX_OK) return result;
    if (memcmp(actual, write_job.src, n)) return W25QXX_ERROR_VERIFY;
    write_job.address += n;
    write_job.src += n;
    write_job.remaining -= n;
    write_job.page_left -= n;
    if (!write_job.remaining) return W25QXX_OK;
    if (!write_job.page_left) write_job.phase = ISSUE;
    return W25QXX_PENDING;
}

W25QXX_Result W25QXX_PollWrite(void)
{
    if (__get_IPSR() || write_job.phase == IDLE) return W25QXX_ERROR_PARAM;
    W25QXX_Result result = step_write();
    if (result != W25QXX_PENDING) write_job.phase = IDLE;
    return result;
}
