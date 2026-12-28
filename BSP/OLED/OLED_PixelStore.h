#ifndef WATCH_OLED_PIXEL_STORE_H
#define WATCH_OLED_PIXEL_STORE_H

#include "OLED_Pixels.h"

/* Private to the pixel implementation, OLED transport and host renderer. */
typedef struct {
#ifdef WATCH_RENDER_TEST
    uint8_t before[16];
#endif
    uint8_t pages[OLED_PAGE_NUM][OLED_WIDTH];
#ifdef WATCH_RENDER_TEST
    uint8_t after[16];
#endif
} OLED_PixelStore;

extern OLED_PixelStore oled_pixel_store;

#endif
