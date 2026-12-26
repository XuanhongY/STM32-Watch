#include "Button.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

static const ButtonConfig_t repeat = BUTTON_CONFIG_DEFAULT(true);
static const ButtonConfig_t single = BUTTON_CONFIG_DEFAULT(false);

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static bool sample(Button_t *b, bool pressed, uint32_t ms, ButtonEvent_t expected)
{
    ButtonEvent_t actual = Button_Update(b, pressed, ms);
    printf("%" PRIu32 " %c expected=%" PRIu32 " actual=%" PRIu32 " %s\n",
           ms, pressed ? 'P' : 'R', expected, actual, actual == expected ? "PASS" : "FAIL");
    return actual == expected;
}

#define P(ms, event) CHECK(sample(&b, true, (ms), (event)))
#define R(ms, event) CHECK(sample(&b, false, (ms), (event)))
#define HOLD() do { P(0, 0); P(20, BUTTON_EVENT_PRESS); } while (0)
#define LONG_HOLD() do { HOLD(); P(820, BUTTON_EVENT_LONG); } while (0)
#define SHORT_UP (BUTTON_EVENT_SHORT | BUTTON_EVENT_RELEASE)
#define LONG_UP (BUTTON_EVENT_LONG | BUTTON_EVENT_RELEASE)

static int run(int id)
{
    Button_t b, other, ok;
    ButtonConfig_t custom = {3, 7, 30, 11, true};
    CHECK(Button_Init(&b, id == 11 ? &single : &repeat));
    printf("BTN-%03d initial=IDLE repeat=%d\n", id, id != 11);
    switch (id) {
    case 1:
        R(0, 0); R(100, 0); break;
    case 2:
        HOLD(); R(100, 0); R(120, SHORT_UP); R(130, 0); break;
    case 3:
        LONG_HOLD(); R(900, 0); R(920, BUTTON_EVENT_RELEASE); break;
    case 4:
        P(0, 0); R(5, 0); P(10, 0); R(15, 0); P(20, 0);
        P(39, 0); P(40, BUTTON_EVENT_PRESS); break;
    case 5:
        HOLD(); R(100, 0); P(105, 0); R(110, 0); R(129, 0); R(130, SHORT_UP); break;
    case 6:
        P(0, 0); R(19, 0); R(100, 0); break;
    case 7:
        HOLD();
        for (uint32_t t = 30; t <= 700; t += 10) P(t, 0);
        break;
    case 8:
        LONG_HOLD();
        for (uint32_t t = 830; t <= 5000; t += 10)
            P(t, (t - 820) % 150 == 0 ? BUTTON_EVENT_REPEAT : 0U);
        break;
    case 9:
        LONG_HOLD(); R(1000, 0); R(1020, BUTTON_EVENT_RELEASE); R(1040, 0); break;
    case 10:
        LONG_HOLD(); P(969, 0); P(970, BUTTON_EVENT_REPEAT);
        P(1119, 0); P(1120, BUTTON_EVENT_REPEAT); break;
    case 11:
        LONG_HOLD(); P(970, 0); P(3000, 0); R(3010, 0); R(3030, BUTTON_EVENT_RELEASE); break;
    case 12:
        CHECK(Button_Init(&other, &repeat) && Button_Init(&ok, &single));
        P(0, 0); CHECK(sample(&other, true, 0, 0)); CHECK(sample(&ok, true, 0, 0));
        P(20, BUTTON_EVENT_PRESS);
        CHECK(sample(&other, true, 20, BUTTON_EVENT_PRESS));
        CHECK(sample(&ok, true, 20, BUTTON_EVENT_PRESS)); break;
    case 13:
        CHECK(Button_Init(&other, &repeat));
        HOLD(); CHECK(sample(&other, true, 50, 0));
        CHECK(sample(&other, true, 70, BUTTON_EVENT_PRESS));
        CHECK(sample(&other, false, 100, 0)); CHECK(sample(&other, false, 120, SHORT_UP));
        P(820, BUTTON_EVENT_LONG); break;
    case 14:
        P(UINT32_MAX - 15U, 0); P(3, 0); P(4, BUTTON_EVENT_PRESS); break;
    case 15: {
        LONG_HOLD();
        uint32_t now = 820;
        for (int i = 0; i < 6; ++i) {
            now += 1000000000U;
            P(now, BUTTON_EVENT_REPEAT);
        }
        R(now, 0); R(now + 20U, BUTTON_EVENT_RELEASE); break;
    }
    case 16:
        P(0, 0); P(19, 0); P(20, BUTTON_EVENT_PRESS);
        R(80, 0); R(99, 0); R(100, SHORT_UP); break;
    case 17:
        HOLD(); P(819, 0); P(820, BUTTON_EVENT_LONG); P(821, 0); break;
    case 18:
        P(0, 0); P(13, 0); P(27, BUTTON_EVENT_PRESS);
        R(100, 0); R(127, SHORT_UP); break;
    case 19:
        HOLD(); R(40, 0); R(60, SHORT_UP); P(70, 0); P(90, BUTTON_EVENT_PRESS);
        R(110, 0); R(130, SHORT_UP); break;
    case 20:
        HOLD(); R(100, 0); P(110, 0); P(819, 0); P(820, BUTTON_EVENT_LONG); break;
    case 21:
        P(12000, 0); P(12020, BUTTON_EVENT_PRESS); P(12820, BUTTON_EVENT_LONG); break;
    case 22:
        LONG_HOLD(); P(3000, BUTTON_EVENT_REPEAT); P(3001, 0);
        P(3149, 0); P(3150, BUTTON_EVENT_REPEAT); break;
    case 23:
        CHECK(!Button_Init(NULL, &repeat)); CHECK(!Button_Init(&b, NULL));
        CHECK(sample(NULL, true, 0, 0)); P(0, 0); P(200, 0);
        for (int i = 0; i < 4; ++i) {
            ButtonConfig_t bad = repeat;
            if (i == 0) bad.press_debounce_ms = 0;
            if (i == 1) bad.release_debounce_ms = 0;
            if (i == 2) bad.long_press_ms = 0;
            if (i == 3) bad.repeat_period_ms = 0;
            CHECK(!Button_Init(&b, &bad)); P(0, 0);
        }
        custom.repeat_enabled = false; custom.repeat_period_ms = 0;
        CHECK(Button_Init(&b, &custom)); break;
    case 24:
        HOLD(); R(150, 0); R(170, 0x06U); break;
    case 25:
        LONG_HOLD(); R(900, 0); P(910, 0); P(970, BUTTON_EVENT_REPEAT);
        R(1100, 0); R(1120, BUTTON_EVENT_RELEASE); break;
    case 26:
        HOLD(); R(810, 0); R(830, SHORT_UP); break;
    case 27:
        HOLD(); R(815, 0); P(825, BUTTON_EVENT_LONG); P(826, 0);
        P(974, 0); P(975, BUTTON_EVENT_REPEAT); break;
    case 28:
        HOLD(); R(820, 0); R(840, LONG_UP); break;
    case 29:
        P(UINT32_MAX - 920U, 0); P(UINT32_MAX - 900U, BUTTON_EVENT_PRESS);
        P(UINT32_MAX - 100U, BUTTON_EVENT_LONG); P(48, 0); P(49, BUTTON_EVENT_REPEAT); break;
    case 30:
        P(0, 0); P(0, 0); P(20, BUTTON_EVENT_PRESS); P(20, 0);
        P(820, BUTTON_EVENT_LONG); P(820, 0); P(970, BUTTON_EVENT_REPEAT); P(970, 0); break;
    case 31:
        HOLD(); R(819, 0); R(839, SHORT_UP); break;
    case 32:
        HOLD(); R(821, 0); R(841, LONG_UP); break;
    case 33:
        CHECK(Button_Init(&b, &custom)); P(1, 0); P(4, BUTTON_EVENT_PRESS);
        P(34, BUTTON_EVENT_LONG); P(45, BUTTON_EVENT_REPEAT);
        R(46, 0); R(52, 0); R(53, BUTTON_EVENT_RELEASE); break;
    case 34:
        P(UINT32_MAX - 850U, 0); P(UINT32_MAX - 830U, BUTTON_EVENT_PRESS);
        R(UINT32_MAX - 10U, 0); R(9, LONG_UP);
        b.state = UINT8_MAX; P(10, 0); P(20, 0); P(40, BUTTON_EVENT_PRESS); break;
    default:
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    return run(atoi(argv[1]));
}
