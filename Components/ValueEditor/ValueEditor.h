#ifndef WATCH_VALUE_EDITOR_H
#define WATCH_VALUE_EDITOR_H
#include <stdbool.h>
#include <stdint.h>
/* A partial step lands on the boundary. Wrap occurs on the next step. */
typedef enum { VALUE_CLAMP, VALUE_WRAP } ValueBoundary;
typedef struct {
    int32_t minimum, maximum, step, original, value;
    ValueBoundary boundary;
    bool active;
} ValueEditor;
/* Invalid configuration rejects out-of-range initial values and deactivates editor. */
bool ValueEditor_Begin(ValueEditor *editor, int32_t minimum, int32_t maximum,
                       int32_t step, int32_t initial, ValueBoundary boundary);
bool ValueEditor_Increase(ValueEditor *editor);
bool ValueEditor_Decrease(ValueEditor *editor);
bool ValueEditor_Confirm(ValueEditor *editor, int32_t *value);
bool ValueEditor_Cancel(ValueEditor *editor, int32_t *value);
bool ValueEditor_GetValue(const ValueEditor *editor, int32_t *value);
bool ValueEditor_IsChanged(const ValueEditor *editor);
#endif
