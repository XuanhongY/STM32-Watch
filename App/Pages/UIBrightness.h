#ifndef WATCH_UI_BRIGHTNESS_H
#define WATCH_UI_BRIGHTNESS_H
#include <stdbool.h>
#include <stdint.h>
#include "Motion.h"

/* Draw one frame to the existing OLED framebuffer. */
void UIBrightness_Draw(uint8_t percent, bool applied);
void UIBrightness_DrawFrame(uint8_t percent, bool applied, uint16_t bar);
void UIBrightness_DrawBar(uint16_t bar);
void UIBrightness_MoveBar(Motion *motion, uint8_t from, uint8_t to, uint32_t now);
void UIBrightness_Roll(uint8_t from, uint8_t to, uint32_t age);
#endif
