#include "ValueEditor.h"
#include <stddef.h>

bool ValueEditor_Begin(ValueEditor *e, int32_t lo, int32_t hi, int32_t step,
                       int32_t initial, ValueBoundary boundary)
{
    if (!e) return false;
    *e = (ValueEditor){0};
    if (lo > hi || step <= 0 || initial < lo || initial > hi ||
        (boundary != VALUE_CLAMP && boundary != VALUE_WRAP)) return false;
    *e = (ValueEditor){lo, hi, step, initial, initial, boundary, true};
    return true;
}

static bool move(ValueEditor *e, bool up)
{
    if (!e || !e->active) return false;
    int64_t candidate = (int64_t)e->value + (up ? (int64_t)e->step : -(int64_t)e->step);
    if (candidate > e->maximum)
        candidate = e->boundary == VALUE_WRAP && e->value == e->maximum ? e->minimum : e->maximum;
    if (candidate < e->minimum)
        candidate = e->boundary == VALUE_WRAP && e->value == e->minimum ? e->maximum : e->minimum;
    if (candidate == e->value) return false;
    e->value = (int32_t)candidate;
    return true;
}

bool ValueEditor_Increase(ValueEditor *e) { return move(e, true); }
bool ValueEditor_Decrease(ValueEditor *e) { return move(e, false); }
bool ValueEditor_GetValue(const ValueEditor *e, int32_t *value)
{
    if (!e || !e->active || !value) return false;
    *value = e->value;
    return true;
}
bool ValueEditor_IsChanged(const ValueEditor *e)
{
    return e && e->active && e->value != e->original;
}
bool ValueEditor_Confirm(ValueEditor *e, int32_t *value)
{
    if (!ValueEditor_GetValue(e, value)) return false;
    e->active = false;
    return true;
}
bool ValueEditor_Cancel(ValueEditor *e, int32_t *value)
{
    if (!e || !e->active || !value) return false;
    e->value = e->original;
    *value = e->value;
    e->active = false;
    return true;
}
