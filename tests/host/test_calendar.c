#include "DateTimeEditor.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

static void roundtrip_days(void)
{
    /* Every midnight plus the preceding second exercise leap days and rollovers. */
    for (uint32_t day = 0; day < 36525U; ++day) {
        uint32_t input = day * 86400U + 86399U;
        WatchDateTime t;
        uint32_t encoded;
        CHECK(WatchCalendar_Decode(input, &t));
        CHECK(t.hour == 23 && t.minute == 59 && t.second == 59);
        CHECK(WatchCalendar_Encode(&t, &encoded) && encoded == input);
    }
}

int main(void)
{
    WatchDateTime t;
    uint32_t seconds;
    CHECK(WatchCalendar_MonthDays(2000, 2) == 29);
    CHECK(WatchCalendar_MonthDays(2004, 2) == 29);
    CHECK(WatchCalendar_MonthDays(2099, 2) == 28);
    CHECK(WatchCalendar_MonthDays(2100, 2) == 28);
    CHECK(WatchCalendar_MonthDays(2000, 0) == 0);
    CHECK(WatchCalendar_Decode(0, &t) && t.year == 2000 && t.month == 1 && t.day == 1);
    CHECK(WatchCalendar_Decode(60U * 86400U - 1U, &t));
    CHECK(t.year == 2000 && t.month == 2 && t.day == 29 && t.second == 59);
    CHECK(WatchCalendar_Decode(60U * 86400U, &t));
    CHECK(t.year == 2000 && t.month == 3 && t.day == 1 && t.hour == 0 && t.second == 0);
    CHECK(WatchCalendar_Decode(36525U * 86400U - 1U, &t));
    CHECK(t.year == 2099 && t.month == 12 && t.day == 31);
    CHECK(!WatchCalendar_Decode(36525U * 86400U, &t) && t.year == 2099);
    CHECK(!WatchCalendar_Decode(UINT32_MAX, &t) && !WatchCalendar_Decode(0, NULL));
    t = (WatchDateTime){2025, 2, 29, 0, 0, 0};
    CHECK(!WatchCalendar_Encode(&t, &seconds));
    t = (WatchDateTime){2025, 13, 1, 0, 0, 0};
    CHECK(!WatchCalendar_Encode(&t, &seconds));
    t = (WatchDateTime){2024, 2, 29, 23, 59, 59};
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_YEAR, true) && t.year == 2025 && t.day == 28);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_DAY, true) && t.day == 1);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_DAY, false) && t.day == 28);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_HOUR, true) && t.hour == 0);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_MINUTE, true) && t.minute == 0);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_SECOND, true) && t.second == 0);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_HOUR, false) && t.hour == 23);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_MINUTE, false) && t.minute == 59);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_SECOND, false) && t.second == 59);
    t = (WatchDateTime){2099, 12, 31, 0, 0, 0};
    CHECK(!DateTimeEditor_Adjust(&t, DATE_EDIT_YEAR, true));
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_MONTH, true) && t.month == 1 && t.year == 2099);
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_MONTH, true) && t.month == 2 && t.day == 28);
    t = (WatchDateTime){2000, 1, 31, 0, 0, 0};
    CHECK(!DateTimeEditor_Adjust(&t, DATE_EDIT_YEAR, false));
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_MONTH, true) && t.day == 29);
    t = (WatchDateTime){2028, 3, 31, 0, 0, 0};
    CHECK(DateTimeEditor_Adjust(&t, DATE_EDIT_MONTH, true) && t.month == 4 && t.day == 30);
    CHECK(!DateTimeEditor_Adjust(&t, DATE_EDIT_CONFIRM, true));
    CHECK(!DateTimeEditor_Adjust(&t, (DateTimeField)-1, true));
    CHECK(!WatchCalendar_Encode(NULL, &seconds) && !WatchCalendar_Encode(&t, NULL));
    roundtrip_days();
    return 0;
}
