#ifndef HOST_RTC_MAIN_H
#define HOST_RTC_MAIN_H

#include <stdint.h>

typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef struct { uint32_t CRL, CNTH, CNTL; } RTC_TypeDef;
typedef struct { uint32_t BDCR; } RCC_TypeDef;
typedef struct {
    RTC_TypeDef *Instance;
    struct { uint32_t AsynchPrediv, OutPut; } Init;
} RTC_HandleTypeDef;

extern RTC_TypeDef rtc;
extern RCC_TypeDef rcc;
extern uint32_t mock_rtc_source;
extern uint32_t lse_ready;

#define RTC (&rtc)
#define RCC (&rcc)
#define RTC_CRL_RTOFF (1U << 5)
#define RTC_CRL_CNF (1U << 4)
#define RCC_BDCR_RTCEN (1U << 15)
#define RCC_RTCCLKSOURCE_LSE 1U
#define LSE_STARTUP_TIMEOUT 5000U
#define LSE_VALUE 32768U
#define RTC_OUTPUTSOURCE_NONE 0U
#define RTC_BKP_DR1 1U

#define __HAL_RCC_GET_FLAG(flag) (lse_ready)
#define __HAL_RCC_GET_RTC_SOURCE() (mock_rtc_source)
#define __HAL_RCC_PWR_CLK_ENABLE() ((void)0)
#define __HAL_RCC_BKP_CLK_ENABLE() ((void)0)
#define __HAL_RCC_LSE_CONFIG(value) ((void)0)
#define __HAL_RCC_RTC_CONFIG(value) (mock_rtc_source = (value))
#define __HAL_RCC_RTC_ENABLE() (rcc.BDCR |= RCC_BDCR_RTCEN)
#define __HAL_RTC_WRITEPROTECTION_DISABLE(handle) ((handle)->Instance->CRL |= RTC_CRL_CNF)
#define __HAL_RTC_WRITEPROTECTION_ENABLE(handle) MockRtc_EndWrite(handle)

void MockRtc_EndWrite(RTC_HandleTypeDef *handle);
void HAL_PWR_EnableBkUpAccess(void);
uint32_t HAL_GetTick(void);
HAL_StatusTypeDef HAL_RTC_WaitForSynchro(RTC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_RTC_Init(RTC_HandleTypeDef *handle);
uint32_t HAL_RTCEx_BKUPRead(RTC_HandleTypeDef *handle, uint32_t reg);
void HAL_RTCEx_BKUPWrite(RTC_HandleTypeDef *handle, uint32_t reg, uint32_t value);

#endif
