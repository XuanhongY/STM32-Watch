#ifndef WATCH_MOTION_H
#define WATCH_MOTION_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MOTION_LINEAR,
    MOTION_EASE_OUT_CUBIC,
    MOTION_EASE_IN_OUT_CUBIC,
    MOTION_EASE_OUT_BACK,
    MOTION_EASE_OUT_BACK_SOFT /* 1.1 coefficient, suitable for the menu carousel. */
} MotionCurve;

typedef struct {
    int32_t origin, target, value;
    uint32_t start_ms, duration_ms, max_overshoot;
    MotionCurve curve;
    bool active;
} Motion;

/* Values and overshoot use the same caller-defined units. */
void Motion_Start(Motion *motion, int32_t from, int32_t target, uint32_t now_ms,
                  uint32_t duration_ms, MotionCurve curve, uint32_t max_overshoot);
/* Call with chronological timestamps, allowing uint32_t wrap. */
int32_t Motion_Update(Motion *motion, uint32_t now_ms);
int32_t Motion_GetValue(const Motion *motion);
bool Motion_IsActive(const Motion *motion);
/* Sample the existing segment at now_ms and retain its curve and overshoot limit. */
void Motion_Retarget(Motion *motion, int32_t target, uint32_t now_ms, uint32_t duration_ms);
/* Freeze at the sampled value, or snap to the segment target, respectively. */
void Motion_Stop(Motion *motion, uint32_t now_ms);
void Motion_Finish(Motion *motion);

#endif
