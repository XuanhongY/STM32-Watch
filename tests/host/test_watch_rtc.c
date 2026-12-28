#include "WatchRTC.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

RTC_TypeDef rtc = {.CRL = RTC_CRL_RTOFF};
RCC_TypeDef rcc;
uint32_t mock_rtc_source = RCC_RTCCLKSOURCE_LSE;
uint32_t lse_ready = 1;
static uint32_t tick, marker, commits, marker_writes;
static enum { NORMAL, TIMEOUT, CORRUPT, ONE_SECOND_LATER } outcome;

static void counter(uint32_t seconds)
{
    rtc.CNTH = seconds >> 16;
    rtc.CNTL = seconds & 0xffffU;
}

void MockRtc_EndWrite(RTC_HandleTypeDef *handle)
{
    CHECK(handle->Instance == RTC && (rtc.CRL & RTC_CRL_CNF));
    rtc.CRL &= ~RTC_CRL_CNF;
    ++commits;
    if (outcome == TIMEOUT) rtc.CRL &= ~RTC_CRL_RTOFF;
    if (outcome == CORRUPT) rtc.CNTH ^= 1U;
    if (outcome == ONE_SECOND_LATER) counter((rtc.CNTH << 16 | rtc.CNTL) + 1U);
}

void HAL_PWR_EnableBkUpAccess(void) {}
uint32_t HAL_GetTick(void) { return tick++; }
HAL_StatusTypeDef HAL_RTC_WaitForSynchro(RTC_HandleTypeDef *h)
{
    CHECK(h->Instance == RTC);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_RTC_Init(RTC_HandleTypeDef *h)
{
    (void)h;
    CHECK(0); /* An existing LSE backup domain must only resynchronize. */
    return HAL_ERROR;
}
uint32_t HAL_RTCEx_BKUPRead(RTC_HandleTypeDef *h, uint32_t reg)
{
    CHECK(h->Instance == RTC && reg == RTC_BKP_DR1);
    return marker;
}
void HAL_RTCEx_BKUPWrite(RTC_HandleTypeDef *h, uint32_t reg, uint32_t value)
{
    CHECK(h->Instance == RTC && reg == RTC_BKP_DR1);
    marker = value;
    ++marker_writes;
}

int main(void)
{
    WatchDateTime snapshot;
    const WatchDateTime leap = {2024, 2, 29, 23, 59, 59};
    uint32_t seconds;
    CHECK(WatchCalendar_Encode(&leap, &seconds));
    counter(seconds);
    CHECK(WatchRTC_Init() == HAL_OK && !commits && !marker_writes);
    CHECK(WatchRTC_Get(&snapshot) == HAL_OK && snapshot.day == 29 && snapshot.second == 59);
    counter(seconds + 1U);
    CHECK(WatchRTC_Get(&snapshot) == HAL_OK);
    CHECK(snapshot.month == 3 && snapshot.day == 1 && snapshot.hour == 0 && snapshot.second == 0);
    lse_ready = 0;
    CHECK(WatchRTC_Get(&snapshot) == HAL_ERROR && !WatchRTC_TimeInvalid());
    CHECK(WatchRTC_Set(&leap) == HAL_ERROR && !commits);
    lse_ready = 1;
    rtc.CRL &= ~RTC_CRL_RTOFF;
    tick = UINT32_MAX - 10U;
    CHECK(WatchRTC_Set(&leap) == HAL_TIMEOUT && !commits && tick < 25U);
    CHECK(WatchRTC_Get(&snapshot) == HAL_OK && snapshot.month == 3);
    rtc.CRL |= RTC_CRL_RTOFF;
    outcome = TIMEOUT;
    CHECK(WatchRTC_Set(&leap) == HAL_TIMEOUT && commits == 1 && !marker_writes);
    CHECK(!(rtc.CRL & RTC_CRL_CNF));
    rtc.CRL |= RTC_CRL_RTOFF;
    outcome = CORRUPT;
    CHECK(WatchRTC_Set(&leap) == HAL_ERROR && commits == 2 && !marker_writes);
    outcome = ONE_SECOND_LATER;
    CHECK(WatchRTC_Set(&leap) == HAL_OK && commits == 3 && marker_writes == 1);
    CHECK(WatchRTC_Get(&snapshot) == HAL_OK && snapshot.month == 3 && snapshot.day == 1);
    counter(36525U * 86400U);
    CHECK(WatchRTC_Get(&snapshot) == HAL_ERROR && WatchRTC_TimeInvalid());
    CHECK(WatchRTC_Set(&leap) == HAL_OK && !WatchRTC_TimeInvalid() && marker_writes == 2);
    return 0;
}
