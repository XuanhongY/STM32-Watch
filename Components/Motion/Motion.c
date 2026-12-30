#include "Motion.h"

#define ONE INT32_C(65536)
#define BACK INT32_C(111514) /* 1.70158 in Q16.16. */

_Static_assert(sizeof(Motion) <= 32, "Motion object exceeds 32 bytes");

static int32_t multiply_q16(int32_t a, int32_t b)
{
    return (int32_t)((int64_t)a * b / ONE);
}

static int32_t cube_q16(int32_t x)
{
    return multiply_q16(multiply_q16(x, x), x);
}

static int32_t ease(MotionCurve curve, int32_t t)
{
    switch (curve) {
    case MOTION_EASE_OUT_CUBIC:
        return ONE - cube_q16(ONE - t);
    case MOTION_EASE_IN_OUT_CUBIC:
        return t <= ONE / 2 ? cube_q16(2 * t) / 2
                            : ONE - cube_q16(2 * (ONE - t)) / 2;
    case MOTION_EASE_OUT_BACK:
    case MOTION_EASE_OUT_BACK_SOFT: {
        int32_t back = curve == MOTION_EASE_OUT_BACK_SOFT ? INT32_C(72090) : BACK;
        int32_t rest = ONE - t;
        int32_t factor = back - multiply_q16(back + ONE, rest);
        return ONE + multiply_q16(multiply_q16(rest, rest), factor);
    }
    case MOTION_LINEAR:
    default:
        return t;
    }
}

void Motion_Start(Motion *motion, int32_t from, int32_t target, uint32_t now_ms,
                  uint32_t duration_ms, MotionCurve curve, uint32_t max_overshoot)
{
    bool active = duration_ms != 0 && from != target;
    *motion = (Motion){
        .origin = from, .target = target, .value = active ? from : target,
        .start_ms = now_ms, .duration_ms = duration_ms,
        .max_overshoot = max_overshoot, .curve = curve, .active = active
    };
}

int32_t Motion_Update(Motion *motion, uint32_t now_ms)
{
    if (!motion->active) return motion->value;
    uint32_t elapsed = now_ms - motion->start_ms;
    if (elapsed >= motion->duration_ms) {
        Motion_Finish(motion);
        return motion->value;
    }

    int32_t fraction = (int32_t)((uint64_t)elapsed * ONE / motion->duration_ms);
    int32_t progress = ease(motion->curve, fraction);
    int64_t delta = (int64_t)motion->target - motion->origin;
    int64_t value = motion->origin + delta * progress / ONE;
    /* Limit Back overshoot in the direction of travel before narrowing. */
    if (delta > 0) {
        int64_t limit = (int64_t)motion->target + motion->max_overshoot;
        if (value > limit) value = limit;
        if (value > INT32_MAX) value = INT32_MAX;
    } else {
        int64_t limit = (int64_t)motion->target - motion->max_overshoot;
        if (value < limit) value = limit;
        if (value < INT32_MIN) value = INT32_MIN;
    }
    motion->value = (int32_t)value;
    return motion->value;
}

int32_t Motion_GetValue(const Motion *motion)
{
    return motion->value;
}

bool Motion_IsActive(const Motion *motion)
{
    return motion->active;
}

void Motion_Retarget(Motion *motion, int32_t target, uint32_t now_ms, uint32_t duration_ms)
{
    int32_t value = Motion_Update(motion, now_ms);
    Motion_Start(motion, value, target, now_ms, duration_ms, motion->curve, motion->max_overshoot);
}

void Motion_Stop(Motion *motion, uint32_t now_ms)
{
    motion->target = Motion_Update(motion, now_ms);
    motion->active = false;
}

void Motion_Finish(Motion *motion)
{
    motion->value = motion->target;
    motion->active = false;
}
