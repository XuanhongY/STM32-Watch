#include "Motion.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)
_Static_assert(sizeof(Motion) <= 32, "Motion object exceeds 32 bytes");

static void samples(void)
{
    puts("curve,ms,millipixels");
    for (int curve = MOTION_LINEAR; curve <= MOTION_EASE_OUT_BACK; ++curve) {
        Motion motion;
        Motion_Start(&motion, 0, 44000, 0, 220, (MotionCurve)curve, 2000);
        for (uint32_t ms = 0; ms <= 220; ++ms)
            printf("%d,%" PRIu32 ",%" PRId32 "\n", curve, ms, Motion_Update(&motion, ms));
    }
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (!strcmp(argv[1], "--samples")) {
        samples();
        return 0;
    }

    Motion motion;
    switch (atoi(argv[1])) {
    case 1:
        Motion_Start(&motion, -100, 100, 123, 200, MOTION_LINEAR, 0);
        CHECK(Motion_IsActive(&motion) && Motion_GetValue(&motion) == -100);
        CHECK(Motion_Update(&motion, 223) == 0);
        CHECK(Motion_Update(&motion, 323) == 100 && !Motion_IsActive(&motion));
        break;
    case 2:
    case 3: {
        bool ease_out = atoi(argv[1]) == 2;
        Motion_Start(&motion, 0, 6400, 0, 200,
                     ease_out ? MOTION_EASE_OUT_CUBIC : MOTION_EASE_IN_OUT_CUBIC, 0);
        int32_t previous = 0;
        for (uint32_t ms = 0; ms <= 200; ++ms) {
            int32_t value = Motion_Update(&motion, ms);
            CHECK(value >= previous && value <= 6400);
            if (ms == 50) CHECK(value == (ease_out ? 3700 : 400));
            if (ms == 100) CHECK(value == (ease_out ? 5600 : 3200));
            if (ms == 150) CHECK(value == (ease_out ? 6300 : 6000));
            previous = value;
        }
        CHECK(previous == 6400 && !Motion_IsActive(&motion));
        break;
    }
    case 4:
        for (int32_t sign = -1; sign <= 1; sign += 2) {
            bool overshot = false;
            Motion_Start(&motion, 0, sign * 44000, 0, 220, MOTION_EASE_OUT_BACK, 2000);
            for (uint32_t ms = 0; ms <= 220; ++ms) {
                int32_t value = sign * Motion_Update(&motion, ms);
                CHECK(value >= 0 && value <= 46000);
                overshot |= value > 44000;
            }
            CHECK(overshot && Motion_GetValue(&motion) == sign * 44000);
        }
        Motion_Start(&motion, 0, 44000, 0, 220, MOTION_EASE_OUT_BACK, 0);
        CHECK(Motion_Update(&motion, 140) <= 44000);
        Motion_Start(&motion, 0, 64000, 0, 200, MOTION_EASE_OUT_BACK, 20000);
        CHECK(Motion_Update(&motion, 140) > 69000 && Motion_GetValue(&motion) < 71000);
        break;
    case 5:
        Motion_Start(&motion, 0, 256, UINT32_MAX - 63, 256, MOTION_LINEAR, 0);
        CHECK(Motion_Update(&motion, 64) == 128);
        CHECK(Motion_Update(&motion, 425) == 256 && !Motion_IsActive(&motion));
        break;
    case 6:
        Motion_Start(&motion, 44, 44, 0, 100, MOTION_LINEAR, 0);
        CHECK(!Motion_IsActive(&motion) && Motion_GetValue(&motion) == 44);
        Motion_Start(&motion, 44, -44, 0, 0, MOTION_EASE_OUT_BACK, 2);
        CHECK(!Motion_IsActive(&motion) && Motion_GetValue(&motion) == -44);
        break;
    case 7:
        Motion_Start(&motion, 0, 128, 0, 128, MOTION_LINEAR, 0);
        Motion_Retarget(&motion, 160, 64, 128);
        CHECK(Motion_GetValue(&motion) == 64);
        Motion_Retarget(&motion, -16, 96, 128);
        CHECK(Motion_GetValue(&motion) == 88);
        CHECK(Motion_Update(&motion, 160) == 36);
        CHECK(Motion_Update(&motion, 224) == -16 && !Motion_IsActive(&motion));
        break;
    case 8:
        Motion_Start(&motion, 0, 100, 0, 100, MOTION_LINEAR, 0);
        Motion_Stop(&motion, 50);
        CHECK(!Motion_IsActive(&motion) && Motion_Update(&motion, 100) == 50);
        Motion_Finish(&motion);
        CHECK(Motion_GetValue(&motion) == 50);
        Motion_Retarget(&motion, -100, 100, 128);
        Motion_Finish(&motion);
        CHECK(!Motion_IsActive(&motion) && Motion_GetValue(&motion) == -100);
        break;
    case 9:
        Motion_Start(&motion, INT32_MIN, INT32_MAX, 0, UINT32_MAX, MOTION_LINEAR, 0);
        CHECK(Motion_Update(&motion, 0x80000000U) == -1);
        CHECK(Motion_Update(&motion, UINT32_MAX) == INT32_MAX);
        Motion_Start(&motion, INT32_MIN, INT32_MAX, 0, 200, MOTION_EASE_OUT_BACK, UINT32_MAX);
        CHECK(Motion_Update(&motion, 140) == INT32_MAX);
        Motion_Start(&motion, INT32_MAX, INT32_MIN, 0, 200, MOTION_EASE_OUT_BACK, UINT32_MAX);
        CHECK(Motion_Update(&motion, 140) == INT32_MIN);
        break;
    case 10:
        for (int32_t direction = -1; direction <= 1; direction += 2) {
            int32_t peak = 0;
            Motion_Start(&motion, 0, direction * 44000, 0, 220, MOTION_EASE_OUT_BACK_SOFT, 2000);
            for (uint32_t ms = 0; ms <= 220; ++ms) {
                int32_t sample = direction * Motion_Update(&motion, ms);
                CHECK(sample < 46000);
                if (sample > peak) peak = sample;
            }
            CHECK(peak >= 45900);
            CHECK(Motion_GetValue(&motion) == direction * 44000);
        }
        break;
    default:
        return 1;
    }
    return 0;
}
