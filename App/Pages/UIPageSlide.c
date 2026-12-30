#include "UIPageSlide.h"
#include "OLED_Pixels.h"

void UIPageSlide_Start(UIPageSlide *slide, uint32_t now, bool entering)
{
    slide->shown = 0;
    Motion_Start(&slide->position, 0, entering ? -(int32_t)OLED_WIDTH : (int32_t)OLED_WIDTH,
                 now, entering ? 190U : 170U, MOTION_EASE_OUT_CUBIC, 0);
}

bool UIPageSlide_Draw(UIPageSlide *slide, uint32_t now, UIPagePaint paint, const void *data)
{
    int16_t offset = (int16_t)Motion_Update(&slide->position, now);
    if (!Motion_IsActive(&slide->position) || offset == slide->shown) return false;
    OLED_ShiftHorizontal((int16_t)(offset - slide->shown));
    OLED_SetViewportX((int16_t)(offset + (offset < 0 ? (int)OLED_WIDTH : -(int)OLED_WIDTH)));
    paint(data);
    OLED_SetViewportX(0);
    slide->shown = offset;
    return true;
}
