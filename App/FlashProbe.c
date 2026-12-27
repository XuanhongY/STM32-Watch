#include "FlashProbe.h"
#include "W25QXX.h"
#include "log.h"

/* Debugger snapshot. done is published after the last field is filled. */
static volatile struct {
    uint32_t jedec_id;
    uint8_t sr[3], sample[8], sr_count;
    uint8_t init_result, result, last_hal_error, recognized, done;
} flash_diag;

void FlashProbe_Run(void)
{
    W25QXX_Result result = W25QXX_Init();
    const W25QXX_Info *info = W25QXX_GetInfo();
    flash_diag.init_result = (uint8_t)result;
    flash_diag.jedec_id = info->jedec_id;
    flash_diag.recognized = info->recognized;
    for (unsigned i = 0; i < 3 && result == W25QXX_OK; ++i) {
        uint8_t value;
        result = W25QXX_ReadStatus(i + 1, &value);
        if (result == W25QXX_OK) {
            flash_diag.sr[i] = value;
            flash_diag.sr_count = (uint8_t)(i + 1);
        }
    }
    if (result == W25QXX_OK) {
        uint8_t sample[8];
        result = W25QXX_Read(0, sample, sizeof sample);
        if (result == W25QXX_OK)
            for (unsigned i = 0; i < sizeof sample; ++i) flash_diag.sample[i] = sample[i];
    }
    flash_diag.last_hal_error = info->last_hal_error;
    flash_diag.result = (uint8_t)result;
    flash_diag.done = 1;
    LOG("FLASH", "id=%06lX init=%u sr_count=%u sr=%02X/%02X/%02X result=%u hal=%u",
        (unsigned long)info->jedec_id, (unsigned)flash_diag.init_result,
        (unsigned)flash_diag.sr_count,
        (unsigned)flash_diag.sr[0], (unsigned)flash_diag.sr[1], (unsigned)flash_diag.sr[2],
        (unsigned)result, (unsigned)info->last_hal_error);
}
