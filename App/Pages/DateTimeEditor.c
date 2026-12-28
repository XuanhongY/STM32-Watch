#include "DateTimeEditor.h"
#include "ValueEditor.h"

bool DateTimeEditor_Adjust(WatchDateTime *t, DateTimeField field, bool increase)
{
    if (!t || (unsigned)field >= DATE_EDIT_CONFIRM) return false;

    ValueEditor editor;
    uint8_t *component = 0;
    bool valid;
    if (field == DATE_EDIT_YEAR) {
        valid = ValueEditor_Begin(&editor, WATCH_YEAR_MIN, WATCH_YEAR_MAX, 1,
                                  t->year, VALUE_CLAMP);
    } else {
        uint8_t *const fields[] = {&t->month, &t->day, &t->hour, &t->minute, &t->second};
        const uint8_t upper[] = {12, WatchCalendar_MonthDays(t->year, t->month), 23, 59, 59};
        unsigned index = (unsigned)field - DATE_EDIT_MONTH;
        component = fields[index];
        valid = ValueEditor_Begin(&editor, field <= DATE_EDIT_DAY ? 1 : 0, upper[index],
                                  1, *component, VALUE_WRAP);
    }
    if (!valid || !(increase ? ValueEditor_Increase(&editor) : ValueEditor_Decrease(&editor)))
        return false;

    if (component) *component = (uint8_t)editor.value;
    else t->year = (uint16_t)editor.value;
    if (field <= DATE_EDIT_MONTH) {
        uint8_t days = WatchCalendar_MonthDays(t->year, t->month);
        if (t->day > days) t->day = days;
    }
    return true;
}
