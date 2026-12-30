#ifndef WATCH_UI_PAGE_SLIDE_H
#define WATCH_UI_PAGE_SLIDE_H

#include "Motion.h"

typedef struct {
    Motion position;
    int16_t shown;
} UIPageSlide;

typedef void (*UIPagePaint)(const void *data);

void UIPageSlide_Start(UIPageSlide *slide, uint32_t now, bool entering);
/* Retain the outgoing pixels already in RAM. Paint must clear its own viewport.
 * At completion returns false and leaves the caller to paint the static page. */
bool UIPageSlide_Draw(UIPageSlide *slide, uint32_t now, UIPagePaint paint, const void *data);

#endif
