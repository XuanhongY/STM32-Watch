#include "WatchRTC.h"
#include <string.h>

#define RTC_MAGIC 0x5743U
#define RTC_WRITE_TIMEOUT_MS 25U

static RTC_HandleTypeDef clock_handle = {.Instance = RTC};
static uint8_t ready;
static uint8_t invalid_time;
static uint8_t sampled;
static uint32_t last_seconds, last_change;

uint8_t WatchRTC_TimeInvalid(void)
{
    return invalid_time;
}

static uint32_t read_counter(void)
{
    uint32_t high = RTC->CNTH;
    uint32_t low = RTC->CNTL;
    /* 低 16 位进位时重新取样。 */
    if (high != RTC->CNTH) {
        high = RTC->CNTH;
        low = RTC->CNTL;
    }
    return (high << 16) | low;
}

/* F1 HAL 的日期存在 RAM 中。直接让硬件计数器保存自 2000-01-01
 * 起的秒数，避免复位丢失日期。不要与 HAL_RTC_GetTime 等日历接口混用。 */
static bool clock_available(void)
{
    return __HAL_RCC_GET_FLAG(RCC_FLAG_LSERDY) &&
           __HAL_RCC_GET_RTC_SOURCE() == RCC_RTCCLKSOURCE_LSE &&
           (RCC->BDCR & RCC_BDCR_RTCEN);
}

static HAL_StatusTypeDef wait_write(void)
{
    uint32_t start = HAL_GetTick();
    while (!(RTC->CRL & RTC_CRL_RTOFF)) {
        if (!clock_available()) return HAL_ERROR;
        if (HAL_GetTick() - start >= RTC_WRITE_TIMEOUT_MS) return HAL_TIMEOUT;
    }
    return HAL_OK;
}

HAL_StatusTypeDef WatchRTC_Set(const WatchDateTime *t)
{
    uint32_t seconds;
    if (!ready || !clock_available() || !WatchCalendar_Encode(t, &seconds)) return HAL_ERROR;

    HAL_StatusTypeDef status = wait_write();
    if (status != HAL_OK) return status;
    __HAL_RTC_WRITEPROTECTION_DISABLE(&clock_handle);
    RTC->CNTH = seconds >> 16;
    RTC->CNTL = seconds & 0xffffU;
    __HAL_RTC_WRITEPROTECTION_ENABLE(&clock_handle);
    status = wait_write();
    if (status != HAL_OK) return status;
    if (!clock_available()) return HAL_ERROR;
    uint32_t actual = read_counter();
    if (actual != seconds && actual != seconds + 1U) return HAL_ERROR;
    sampled = 0;
    invalid_time = 0;
    HAL_RTCEx_BKUPWrite(&clock_handle, RTC_BKP_DR1, RTC_MAGIC);
    return HAL_OK;
}

HAL_StatusTypeDef WatchRTC_Get(WatchDateTime *t)
{
    invalid_time = 0;
    if (!ready || !t || !clock_available()) return HAL_ERROR;

    uint32_t seconds = read_counter();
    uint32_t now = HAL_GetTick();
    /* TIM4 独立于 LSE。重同步不能清掉停走证据，计数前进后才恢复。 */
    if (!sampled || seconds != last_seconds) {
        last_seconds = seconds;
        last_change = now;
        sampled = 1;
    } else if (now - last_change >= 3000U) {
        return HAL_TIMEOUT;
    }
    if (!WatchCalendar_Decode(seconds, t)) {
        invalid_time = 1;
        return HAL_ERROR;
    }

    return HAL_OK;
}

static unsigned two_digits(const char *s)
{
    return (s[0] == ' ' ? 0 : s[0] - '0') * 10 + (s[1] - '0');
}

static HAL_StatusTypeDef seed_clock(void)
{
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    unsigned m = 1;
    while (m <= 12 && memcmp(months + 3 * (m - 1), __DATE__, 3)) ++m;
    WatchDateTime t = {
        (uint16_t)(100 * two_digits(__DATE__ + 7) + two_digits(__DATE__ + 9)),
        (uint8_t)m, (uint8_t)two_digits(__DATE__ + 4), (uint8_t)two_digits(__TIME__),
        (uint8_t)two_digits(__TIME__ + 3), (uint8_t)two_digits(__TIME__ + 6)
    };
    return WatchRTC_Set(&t);
}

HAL_StatusTypeDef WatchRTC_Init(void)
{
    static uint8_t waiting;
    static uint8_t cold_start;
    static uint32_t start;
    ready = 0;
    invalid_time = 0;
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_RCC_BKP_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();
    uint32_t source = __HAL_RCC_GET_RTC_SOURCE();
    /* 更换已选时钟源需要复位备份域，禁止自动清除。 */
    if (source && source != RCC_RTCCLKSOURCE_LSE) {
        waiting = 0;
        return HAL_ERROR;
    }

    if (!__HAL_RCC_GET_FLAG(RCC_FLAG_LSERDY)) {
        if (!waiting) {
            __HAL_RCC_LSE_CONFIG(RCC_LSE_ON);
            start = HAL_GetTick();
            waiting = 1;
        }
        if (HAL_GetTick() - start < LSE_STARTUP_TIMEOUT) return HAL_BUSY;
        waiting = 0;
        return HAL_TIMEOUT;
    }
    waiting = 0;
    if (!source) {
        cold_start = 1;
        __HAL_RCC_RTC_CONFIG(RCC_RTCCLKSOURCE_LSE);
    }
    __HAL_RCC_RTC_ENABLE();

    HAL_StatusTypeDef status;
    if (!cold_start) {
        /* 已选 LSE 时即使标记丢失也不能覆盖原计数。 */
        status = HAL_RTC_WaitForSynchro(&clock_handle);
        ready = status == HAL_OK;
        return status;
    }

    clock_handle.Init.AsynchPrediv = LSE_VALUE - 1U;
    clock_handle.Init.OutPut = RTC_OUTPUTSOURCE_NONE;
    status = HAL_RTC_Init(&clock_handle);
    if (status != HAL_OK) return status;
    cold_start = 0;
    ready = 1;
    /* 只给全新、无标记且计数为零的备份域写入初始值。 */
    if (HAL_RTCEx_BKUPRead(&clock_handle, RTC_BKP_DR1) != 0U || read_counter() != 0U)
        return HAL_OK;
    status = seed_clock();
    if (status != HAL_OK) ready = 0;
    return status;
}
