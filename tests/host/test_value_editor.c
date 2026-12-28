#include "ValueEditor.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
int main(void)
{
    ValueEditor e = {0};
    int32_t v = 0;
    CHECK(!ValueEditor_Begin(NULL, 0, 10, 1, 5, VALUE_CLAMP));
    CHECK(!ValueEditor_Begin(&e, 0, 10, 0, 5, VALUE_CLAMP));
    CHECK(!ValueEditor_Begin(&e, 0, 10, -1, 5, VALUE_CLAMP));
    CHECK(!ValueEditor_Begin(&e, 0, 10, 1, -1, VALUE_CLAMP));
    CHECK(!ValueEditor_Begin(&e, 0, 10, 1, 5, (ValueBoundary)9));
    CHECK(!ValueEditor_Begin(&e, 10, 0, 1, 5, VALUE_CLAMP));
    CHECK(!ValueEditor_Begin(&e, 0, 10, 1, 11, VALUE_CLAMP));
    CHECK(ValueEditor_Begin(&e, 0, 10, 6, 5, VALUE_CLAMP));
    CHECK(ValueEditor_Increase(&e) && ValueEditor_GetValue(&e, &v) && v == 10);
    CHECK(!ValueEditor_Increase(&e));
    CHECK(ValueEditor_Decrease(&e) && ValueEditor_IsChanged(&e));
    CHECK(ValueEditor_Cancel(&e, &v) && v == 5);
    for (unsigned iteration = 0; iteration < 100; ++iteration) {
        CHECK(ValueEditor_Begin(&e, -10, 11, 7, 4, VALUE_CLAMP));
        CHECK(!ValueEditor_IsChanged(&e));
        CHECK(ValueEditor_Decrease(&e) && ValueEditor_GetValue(&e, &v) && v == -3);
        CHECK(ValueEditor_Decrease(&e) && ValueEditor_GetValue(&e, &v) && v == -10);
        CHECK(!ValueEditor_Decrease(&e));
        CHECK(ValueEditor_Confirm(&e, &v) && v == -10);
        CHECK(!ValueEditor_Increase(&e) && !ValueEditor_Decrease(&e));
    }
    CHECK(ValueEditor_Begin(&e, INT32_MIN, INT32_MAX, INT32_MAX, INT32_MIN, VALUE_CLAMP));
    CHECK(!ValueEditor_Decrease(&e));
    CHECK(ValueEditor_Increase(&e) && ValueEditor_GetValue(&e, &v) && v == -1);
    CHECK(ValueEditor_Increase(&e) && ValueEditor_GetValue(&e, &v) && v == INT32_MAX - 1);
    CHECK(ValueEditor_Increase(&e) && ValueEditor_GetValue(&e, &v) && v == INT32_MAX);
    CHECK(!ValueEditor_Increase(&e));
    CHECK(ValueEditor_Cancel(&e, &v) && v == INT32_MIN);
    CHECK(!ValueEditor_Increase(&e));
    CHECK(ValueEditor_Begin(&e, INT32_MIN, INT32_MAX, INT32_MAX, INT32_MAX, VALUE_WRAP));
    CHECK(ValueEditor_Increase(&e) && ValueEditor_GetValue(&e, &v) && v == INT32_MIN);
    CHECK(ValueEditor_Decrease(&e) && ValueEditor_GetValue(&e, &v) && v == INT32_MAX);
    CHECK(ValueEditor_Confirm(&e, &v) && v == INT32_MAX);
    CHECK(ValueEditor_Begin(&e, 5, 5, 1, 5, VALUE_WRAP));
    CHECK(!ValueEditor_Increase(&e) && !ValueEditor_Decrease(&e));
    CHECK(ValueEditor_Confirm(&e, &v) && v == 5);
    CHECK(!ValueEditor_GetValue(&e, &v) && !ValueEditor_IsChanged(&e));
    CHECK(!ValueEditor_Confirm(&e, &v) && !ValueEditor_Cancel(&e, &v));
    CHECK(ValueEditor_Begin(&e, 0, 10, 6, 5, VALUE_WRAP));
    CHECK(ValueEditor_Increase(&e) && ValueEditor_GetValue(&e, &v) && v == 10);
    CHECK(ValueEditor_Increase(&e) && ValueEditor_GetValue(&e, &v) && v == 0);
    CHECK(ValueEditor_Decrease(&e) && ValueEditor_GetValue(&e, &v) && v == 10);
    CHECK(!ValueEditor_Confirm(&e, NULL) && e.active);
    CHECK(ValueEditor_Cancel(&e, &v) && v == 5);
    CHECK(e.value == 5 && !e.active);
    CHECK(ValueEditor_Begin(&e, 0, 10, 1, 5, VALUE_CLAMP));
    CHECK(!ValueEditor_Begin(&e, 0, 10, 1, 20, VALUE_CLAMP));
    v = 42;
    CHECK(!ValueEditor_GetValue(&e, &v) && v == 42);
    return 0;
}
