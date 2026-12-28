#include "OLED_PixelStore.h"
#include "OLED_Text.h"
#include "UIWidgets.h"
#include <stdio.h>
#include <stdlib.h>

static void basic(void)
{
    static const uint8_t cat[] = {62, 126, 236, 184, 184, 236, 126, 62};
    OLED_DrawString(4, 2, "PIXEL PRIMITIVES", OLED_WHITE);
    OLED_DrawHLine(4, 13, 120, OLED_WHITE);
    OLED_DrawRectangle(9, 23, 27, 19, OLED_WHITE);
    OLED_DrawLine(9, 41, 35, 23, OLED_WHITE);
    OLED_FillCircle(62, 32, 11, OLED_WHITE);
    OLED_FillCircle(62, 32, 4, OLED_BLACK);
    OLED_DrawRoundRect(90, 20, 24, 24, UI_ROW_RADIUS, OLED_WHITE);
    OLED_DrawBitmap(98, 28, 8, 8, cat, sizeof cat, OLED_WHITE);
    OLED_DrawString(5, 53, "LINES", OLED_WHITE);
    OLED_DrawString(49, 53, "DOTS", OLED_WHITE);
    OLED_DrawString(84, 53, "BITMAP", OLED_WHITE);
}

static void corners(void)
{
    static const int16_t radius[] = {0, 2, 4, UI_CARD_RADIUS};
    OLED_DrawString(4, 2, "ROUND CORNERS", OLED_WHITE);
    for (int i = 0; i < 4; ++i) {
        int16_t x = (int16_t)(3 + 31 * i);
        OLED_DrawRoundRect(x, 16, 27, 16, radius[i], OLED_WHITE);
        OLED_FillRoundRect(x, 36, 27, 16, radius[i], OLED_WHITE);
        OLED_DrawUInt((int16_t)(x + 11), 55, (uint32_t)radius[i], 1, OLED_WHITE);
    }
}

static void text_sample(void)
{
    OLED_DrawString(4, 2, "INVERTED TEXT", OLED_WHITE);
    OLED_DrawString(10, 17, "White on black", OLED_WHITE);
    OLED_FillRoundRect(4, 31, 120, 28, UI_CARD_RADIUS, OLED_WHITE);
    OLED_DrawString(10, 41, "Black on white", OLED_BLACK);
    OLED_DrawHLine(106, 44, 7, OLED_BLACK);
    OLED_DrawVLine(109, 41, 7, OLED_BLACK);
    OLED_DrawPixel(116, 48, OLED_BLACK);
}

static void list(void)
{
    UI_DrawListItem(0, "Watch face", false);
    UI_DrawListItem(UI_ROW_HEIGHT, "Brightness", true);
    UI_DrawListItem(2 * UI_ROW_HEIGHT, "Screen off", false);
    UI_DrawListItem(3 * UI_ROW_HEIGHT, "Date & time", false);
}

static void indicator(void)
{
    OLED_DrawString(4, 2, "PAGE INDICATOR", OLED_WHITE);
    UI_DrawPageIndicator(20, 6, 0);
    UI_DrawPageIndicator(36, 6, 2);
    UI_DrawPageIndicator(52, 6, 5);
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*draw)(void);
    } samples[] = {
        {"primitives", basic}, {"round-corners", corners}, {"inverted-text", text_sample},
        {"selected-list", list}, {"page-indicator", indicator}
    };
    if (argc != 2) return EXIT_FAILURE;
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; ++i) {
        OLED_Clear();
        samples[i].draw();
        char path[512];
        int n = snprintf(path, sizeof path, "%s/%s.bin", argv[1], samples[i].name);
        if (n < 0 || (size_t)n >= sizeof path) return EXIT_FAILURE;
        FILE *file = fopen(path, "wb");
        if (!file) {
            perror(path);
            return EXIT_FAILURE;
        }
        size_t written = fwrite(oled_pixel_store.pages, 1, sizeof oled_pixel_store.pages, file);
        if (fclose(file) || written != sizeof oled_pixel_store.pages) return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
