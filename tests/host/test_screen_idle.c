#include "ScreenIdle.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int main(void)
{
    ScreenIdle idle = {0};
    CHECK(!ScreenIdle_Timeout(&idle, 4999, 5));
    CHECK(ScreenIdle_Timeout(&idle, 5000, 5));
    CHECK(idle.sleeping && !ScreenIdle_Timeout(&idle, 8000, 5));
    CHECK(ScreenIdle_Input(&idle, 9000, 1, true) && !idle.sleeping);
    CHECK(ScreenIdle_Input(&idle, 9500, 3, true));
    CHECK(ScreenIdle_Input(&idle, 10000, 2, true));
    CHECK(!ScreenIdle_Timeout(&idle, 90000, 5));
    CHECK(ScreenIdle_Input(&idle, 90000, 0, true));
    CHECK(!ScreenIdle_Input(&idle, 90001, 0, true));
    CHECK(!ScreenIdle_Timeout(&idle, 95000, 5));
    CHECK(!ScreenIdle_Timeout(&idle, 100000, 0));
    CHECK(ScreenIdle_Timeout(&idle, 95001, 5));
    CHECK(ScreenIdle_Input(&idle, 96000, 0, true) && idle.sleeping);
    CHECK(ScreenIdle_Input(&idle, 97000, 4, false) && !idle.sleeping);
    CHECK(ScreenIdle_Input(&idle, UINT32_MAX - 999, 0, false));
    CHECK(!ScreenIdle_Timeout(&idle, 3999, 5));
    CHECK(ScreenIdle_Timeout(&idle, 4000, 5));
    return 0;
}
