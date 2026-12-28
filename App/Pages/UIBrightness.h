#ifndef WATCH_UI_BRIGHTNESS_H
#define WATCH_UI_BRIGHTNESS_H
#include <stdbool.h>
#include <stdint.h>

/* Draw one frame to the existing OLED framebuffer. */
void UIBrightness_Draw(uint8_t percent, bool applied);
#endif
