#include "OLED_GFX.h"
#include "OLED_PixelStore.h"
#include "OLED_Text.h"
#include "UIWidgets.h"
#include "UIBrightness.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)
#define P(x, y) OLED_GetPixel((int16_t)(x), (int16_t)(y))

static unsigned lit(void)
{
    unsigned count = 0;
    for (int y = 0; y < (int)OLED_HEIGHT; ++y)
        for (int x = 0; x < (int)OLED_WIDTH; ++x) count += P(x, y);
    return count;
}

static void guards(void)
{
    for (size_t i = 0; i < sizeof oled_pixel_store.before; ++i) {
        CHECK(oled_pixel_store.before[i] == 0x5a);
        CHECK(oled_pixel_store.after[i] == 0xa5);
    }
}

int main(int argc, char **argv)
{
    static uint8_t snapshot[OLED_PAGE_NUM][OLED_WIDTH];
    CHECK(argc == 2);
    memset(oled_pixel_store.before, 0x5a, sizeof oled_pixel_store.before);
    memset(oled_pixel_store.after, 0xa5, sizeof oled_pixel_store.after);
    OLED_Clear();

    switch (atoi(argv[1])) {
    case 1:
        OLED_DrawPixel(0, 0, OLED_WHITE);
        OLED_DrawPixel(127, 0, OLED_WHITE);
        OLED_DrawPixel(0, 63, OLED_WHITE);
        OLED_DrawPixel(127, 63, OLED_WHITE);
        CHECK(lit() == 4 && P(0, 0) && P(0, 63) && P(127, 0) && P(127, 63));
        CHECK(oled_pixel_store.pages[0][0] == 1 && oled_pixel_store.pages[7][127] == 128);
        OLED_DrawPixel(0, 0, OLED_BLACK);
        OLED_DrawPixel(128, 63, OLED_WHITE);
        OLED_DrawPixel(127, 64, OLED_WHITE);
        CHECK(!P(-1, 0) && !P(0, -1) && !P(128, 0) && !P(0, 64) && lit() == 3);
        break;
    case 2:
        OLED_FillRectangle(-3, -4, 7, 7, OLED_WHITE);
        OLED_DrawRectangle(126, 62, 4, 4, OLED_WHITE);
        OLED_DrawLine(-1, 10, 2, 10, OLED_WHITE);
        OLED_DrawLine(20, 20, 22, 22, OLED_WHITE);
        CHECK(lit() == 21 && P(3, 2) && P(127, 62) && !P(127, 63) && P(22, 22));
        break;
    case 3:
        OLED_DrawLine(-100, -100, -2, -2, OLED_WHITE);
        OLED_DrawRoundRect(INT16_MAX, INT16_MIN, INT16_MAX, INT16_MAX, INT16_MAX, OLED_WHITE);
        OLED_FillRoundRect(-12, -12, 2, 2, 100, OLED_WHITE);
        OLED_FillRectangle(0, 0, 5, 0, OLED_WHITE);
        OLED_DrawRectangle(0, 0, 0, 5, OLED_WHITE);
        OLED_InvertArea(0, 0, 0, 5);
        OLED_DrawRoundRect(0, 0, 8, 8, -1, OLED_WHITE);
        CHECK(lit() == 0);
        OLED_FillRectangle(-1, 63, INT16_MAX, INT16_MAX, OLED_WHITE);
        CHECK(lit() == 128 && P(0, 63) && P(127, 63));
        break;
    case 4:
        OLED_DrawRectangle(2, 3, 13, 7, OLED_WHITE);
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        OLED_Clear();
        OLED_DrawRoundRect(2, 3, 13, 7, 0, OLED_WHITE);
        CHECK(lit() == 36 && memcmp(snapshot, oled_pixel_store.pages, sizeof snapshot) == 0);
        OLED_Clear();
        OLED_FillRoundRect(2, 3, 13, 7, 0, OLED_WHITE);
        CHECK(lit() == 91);
        break;
    case 5:
        OLED_DrawRoundRect(5, 8, 18, 12, 5, OLED_WHITE);
        CHECK(P(13, 8) && P(5, 14) && !P(5, 8) && !P(13, 14));
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        OLED_Clear();
        OLED_DrawRoundRect(5, 8, 18, 12, INT16_MAX, OLED_WHITE);
        CHECK(memcmp(snapshot, oled_pixel_store.pages, sizeof snapshot) == 0);
        for (int dy = 0; dy < 12; ++dy)
            for (int dx = 0; dx < 18; ++dx) {
                CHECK(P(5 + dx, 8 + dy) == P(22 - dx, 8 + dy));
                CHECK(P(5 + dx, 8 + dy) == P(5 + dx, 19 - dy));
            }
        break;
    case 6:
        OLED_FillRoundRect(5, 8, 18, 12, 5, OLED_WHITE);
        CHECK(lit() > 150 && lit() < 216 && !P(5, 8) && P(11, 8));
        for (int y = 8; y < 20; ++y) {
            CHECK(P(13, y));
            for (int x = 5; x < 23; ++x) CHECK(P(x, y) == P(27 - x, 27 - y));
        }
        OLED_FillRoundRect(5, 8, 18, 12, 5, OLED_BLACK);
        CHECK(lit() == 0);
        break;
    case 7:
        OLED_Fill();
        OLED_FillRectangle(4, 4, 5, 5, OLED_BLACK);
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        OLED_InvertArea(-2, 6, 10, 8);
        CHECK(P(4, 6) && !P(0, 6) && !P(0, 13) && P(0, 14) && P(8, 9));
        OLED_InvertArea(-2, 6, 10, 8);
        CHECK(memcmp(snapshot, oled_pixel_store.pages, sizeof snapshot) == 0);
        break;
    case 8: {
        const uint8_t icon[] = {0x01, 0x80, 0x01, 0xFE};
        CHECK(OLED_DrawBitmap(126, 7, 2, 9, icon, sizeof icon, OLED_WHITE));
        CHECK(lit() == 3 && P(126, 7) && P(127, 14) && P(126, 15) && !P(127, 15));
        CHECK(!OLED_DrawBitmap(0, 0, 2, 9, icon, 3, OLED_WHITE));
        CHECK(!OLED_DrawBitmap(0, 0, 0, 9, icon, 4, OLED_WHITE));
        CHECK(!OLED_DrawBitmap(0, 0, 2, 9, NULL, 4, OLED_WHITE));
        CHECK(OLED_DrawBitmap(127, 7, 2, 9, icon, 4, OLED_WHITE) && P(127, 7));
        CHECK(OLED_DrawBitmap(-1, -7, 2, 9, icon, 4, OLED_WHITE) && P(0, 0));
        CHECK(OLED_DrawBitmap(126, 7, 2, 9, icon, 4, OLED_BLACK));
        CHECK(lit() == 3 && P(127, 7) && P(127, 15) && P(0, 0));
        CHECK(!P(126, 7) && !P(127, 14) && !P(126, 15));
        break;
    }
    case 9:
        OLED_DrawString(8, 4, "A", OLED_WHITE);
        OLED_DrawString(20, 12, "A", OLED_BLACK);
        CHECK(!P(8, 4) && P(8, 5) && P(20, 12) && !P(20, 13));
        CHECK(P(25, 19) && !P(13, 11));
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 6; ++x) CHECK(P(8 + x, 4 + y) != P(20 + x, 12 + y));
        break;
    case 10:
        UI_DrawPageIndicator(60, 6, 2);
        CHECK(P(34, 61) && P(58, 60) && P(54, 61) && !P(53, 61));
        CHECK(P(69, 61) && P(70, 61) && !P(68, 61));
        CHECK(P(94, 61) && !P(95, 60));
        UI_DrawPageIndicator(60, 6, 3);
        CHECK(!P(54, 61) && P(58, 61) && P(66, 61));
        CHECK(!P(0, 61));
        UI_DrawPageIndicator(60, 6, 5);
        CHECK(P(98, 61));
        UI_DrawPageIndicator(60, 3, 1);
        CHECK(!P(98, 61) && !P(34, 61) && P(64, 61));
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        UI_DrawPageIndicator(60, 0, 0);
        UI_DrawPageIndicator(60, 7, 0);
        UI_DrawPageIndicator(60, 6, 6);
        CHECK(memcmp(snapshot, oled_pixel_store.pages, sizeof snapshot) == 0);
        break;
    case 11:
        UI_DrawListItem(0, "About", false);
        UI_DrawListItem(16, "About", true);
        UI_DrawListItem(32, "About", false);
        UI_DrawListItem(48, "Long label must clip to this row", true);
        CHECK(!P(2, 16) && P(6, 16) && P(120, 25) && !P(1, 25));
        CHECK(P(50, 15) == false && P(50, 16) && P(50, 31) && !P(50, 32));
        for (int y = 4; y < 12; ++y)
            for (int x = 8; x < 38; ++x) CHECK(P(x, y) != P(x, 16 + y));
        CHECK(!P(126, 55) && P(124, 55));
        UI_DrawListItem(16, "A", false);
        CHECK(!P(120, 25) && lit() > 0);
        break;
    case 12:
        UI_DrawListItem(-7, NULL, true);
        UI_DrawPageIndicator(-1, 6, 0);
        OLED_FillRoundRect(113, 52, INT16_MAX, 24, 99, OLED_WHITE);
        CHECK(lit() > 0);
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        UI_DrawListItem(-7, NULL, true);
        UI_DrawPageIndicator(-1, 6, 0);
        OLED_FillRoundRect(113, 52, INT16_MAX, 24, 99, OLED_WHITE);
        CHECK(memcmp(snapshot, oled_pixel_store.pages, sizeof snapshot) == 0);
        guards();
        break;
    case 13: {
        uint8_t page[OLED_WIDTH] = {0};
        page[0] = 0x81;
        page[127] = 0x08;
        CHECK(OLED_SetPage(7, page));
        CHECK(!OLED_SetPage(8, page) && !OLED_SetPage(0, NULL));
        CHECK(lit() == 3 && P(0, 56) && P(0, 63) && P(127, 59));
        break;
    }
    case 14:
        UI_DrawProgressBar(12, 15, 40, 10, INT32_MIN, INT32_MAX, INT32_MIN);
        CHECK(P(25, 15) && !P(12, 15) && !P(14, 19) && !P(49, 19));
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        UI_DrawProgressBar(12, 15, 40, 10, INT32_MIN, INT32_MAX, INT32_MAX);
        CHECK(P(14, 19) && P(49, 19) && !P(50, 19) && !P(52, 19));
        UI_DrawProgressBar(12, 15, 40, 10, INT32_MIN, INT32_MAX, INT32_MIN + 1);
        CHECK(P(14, 19) && !P(15, 19) && !P(49, 19));
        UI_DrawProgressBar(12, 15, 40, 10, INT32_MIN, INT32_MAX, INT32_MIN);
        CHECK(memcmp(snapshot, oled_pixel_store.pages, sizeof snapshot) == 0);
        break;
    case 15:
        UI_DrawProgressBar(5, 5, 24, 10, 0, 100, 75);
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        OLED_Clear();
        UI_DrawProgressBar(-4, 60, 24, 10, 0, 100, 75);
        for (int y = 60; y < 64; ++y) {
            for (int x = 0; x < 128; ++x) {
                int rx = x + 9, ry = y - 55;
                bool expected = rx < 128 && (snapshot[ry / 8][rx] & (1U << (ry % 8))) != 0;
                CHECK(P(x, y) == expected);
            }
        }
        memcpy(snapshot, oled_pixel_store.pages, sizeof snapshot);
        UI_DrawProgressBar(INT16_MAX, INT16_MIN, INT16_MAX, INT16_MAX, 0, 100, 100);
        UI_DrawProgressBar(0, 0, 40, 10, 20, 20, 20);
        CHECK(memcmp(snapshot, oled_pixel_store.pages, sizeof snapshot) == 0);
        break;
    case 16:
        UIBrightness_Draw(5, true);
        CHECK(!P(26, 26) && !P(26, 15) && P(26, 17));
        CHECK(P(10, 48) && !P(50, 48));
        UIBrightness_Draw(25, true);
        CHECK(!P(26, 26) && P(26, 17));
        UIBrightness_Draw(30, true);
        CHECK(P(26, 26) && P(26, 15) && !P(26, 12));
        UIBrightness_Draw(60, true);
        CHECK(P(26, 26) && P(26, 15) && !P(26, 12));
        UIBrightness_Draw(65, true);
        CHECK(P(26, 26) && P(26, 12));
        UIBrightness_Draw(100, true);
        CHECK(P(26, 12) && P(118, 48) && !P(119, 48));
        UIBrightness_Draw(5, true);
        CHECK(!P(50, 48) && !P(26, 26));
        break;
    default: return 1;
    }

    guards();
    return 0;
}
