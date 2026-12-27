#include "OLED_GFX.h"
#include "i2c.h"
#include <string.h>

/* SH1106 每页 8 行，每字节对应同一列的 8 个像素。 */
static uint8_t oled_buffer[OLED_PAGE_NUM][OLED_WIDTH];

static HAL_StatusTypeDef OLED_WriteCmd(uint8_t cmd)
{
    return HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR, OLED_CMD,
                             I2C_MEMADD_SIZE_8BIT, &cmd, 1U, OLED_TIMEOUT);
}

static HAL_StatusTypeDef OLED_WriteData(uint8_t *data, uint16_t len)
{
    return HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR, OLED_DATA,
                             I2C_MEMADD_SIZE_8BIT, data, len, OLED_TIMEOUT);
}

static HAL_StatusTypeDef OLED_SetCursor(uint8_t page, uint8_t x)
{
    /* 132 列 RAM 中取中间 128 列，按模组布线调整偏移。 */
    uint8_t col = (uint8_t)(x + OLED_COLUMN_OFFSET);
    HAL_StatusTypeDef status = OLED_WriteCmd(0xB0U | page);
    if (status != HAL_OK)
        return status;

    status = OLED_WriteCmd(col & 0x0FU);
    if (status != HAL_OK)
        return status;

    return OLED_WriteCmd(0x10U | (col >> 4));
}

void OLED_Clear(void)
{
    memset(oled_buffer, 0, sizeof oled_buffer);
}

void OLED_Fill(void)
{
    memset(oled_buffer, 0xFF, sizeof oled_buffer);
}

bool OLED_SetPage(uint8_t page, const uint8_t data[OLED_WIDTH])
{
    if (page >= OLED_PAGE_NUM || !data) return false;
    memcpy(oled_buffer[page], data, OLED_WIDTH);
    return true;
}

void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t color)
{
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
        return;

    uint8_t *pixel = &oled_buffer[y / 8U][x];
    uint8_t mask = (uint8_t)(1U << (y % 8U));
    if (color)
        *pixel |= mask;
    else
        *pixel &= (uint8_t)~mask;
}

HAL_StatusTypeDef OLED_DisplayOn(void)
{
    return OLED_WriteCmd(0xAFU);
}

HAL_StatusTypeDef OLED_DisplayOff(void)
{
    return OLED_WriteCmd(0xAEU);
}

HAL_StatusTypeDef OLED_SetContrast(uint8_t contrast)
{
    uint8_t cmd[] = {0x81U, contrast};
    return HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR, OLED_CMD,
                             I2C_MEMADD_SIZE_8BIT, cmd, sizeof cmd, OLED_TIMEOUT);
}

HAL_StatusTypeDef OLED_SetInvert(uint8_t enable)
{
    return OLED_WriteCmd(enable ? 0xA7U : 0xA6U);
}

HAL_StatusTypeDef OLED_UpdateArea(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (w <= 0 || h <= 0) return HAL_OK;
    int32_t right = (int32_t)x + w;
    int32_t bottom = (int32_t)y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (right > (int32_t)OLED_WIDTH) right = OLED_WIDTH;
    if (bottom > (int32_t)OLED_HEIGHT) bottom = OLED_HEIGHT;
    if (right <= x || bottom <= y) return HAL_OK;

    uint8_t last = (uint8_t)((bottom - 1) / 8);
    for (uint8_t page = (uint8_t)(y / 8); page <= last; ++page)
    {
        HAL_StatusTypeDef status = OLED_SetCursor(page, (uint8_t)x);
        if (status != HAL_OK)
            return status;

        status = OLED_WriteData(&oled_buffer[page][x], (uint16_t)(right - x));
        if (status != HAL_OK)
            return status;
    }
    return HAL_OK;
}

HAL_StatusTypeDef OLED_Update(void)
{
    return OLED_UpdateArea(0, 0, OLED_WIDTH, OLED_HEIGHT);
}

HAL_StatusTypeDef OLED_Init(void)
{
    static const uint8_t init_cmd[] = {
        0xAE,        /* 关屏 */
        0xD5, 0x80,  /* 显示时钟 */
        0xA8, 0x3F,  /* 64 行 */
        0xD3, 0x00,  /* 垂直偏移 */
        0x40,        /* 起始行 0 */
        0xAD, 0x8B,  /* 内部 DC-DC 升压 */
        0xA1, 0xC8,  /* SEG 映射和 COM 扫描方向 */
        0xDA, 0x12,  /* COM 引脚配置 */
        0x81, 0x80,  /* 对比度 */
        0xD9, 0x22,  /* 预充电 */
        0xDB, 0x35,  /* VCOM */
        0xA4, 0xA6   /* 按显存正常显示 */
    };

    HAL_StatusTypeDef status =
        HAL_I2C_IsDeviceReady(&hi2c1, OLED_ADDR, 3U, OLED_TIMEOUT);
    if (status != HAL_OK)
        return status;

    for (size_t i = 0; i < sizeof init_cmd; ++i)
    {
        status = OLED_WriteCmd(init_cmd[i]);
        if (status != HAL_OK)
            return status;
    }

    /* 先同步空白画面，再开屏，避免显示随机数据。 */
    OLED_Clear();
    status = OLED_Update();
    if (status != HAL_OK)
        return status;

    return OLED_DisplayOn();
}

void OLED_InvertArea(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (w <= 0 || h <= 0) return;
    for (int32_t row = y < 0 ? 0 : y; row < y + h && row < (int32_t)OLED_HEIGHT; ++row)
    {
        uint8_t mask = (uint8_t)(1U << (row % 8));
        for (int32_t col = x < 0 ? 0 : x; col < x + w && col < (int32_t)OLED_WIDTH; ++col)
            oled_buffer[row / 8][col] ^= mask;
    }
}
