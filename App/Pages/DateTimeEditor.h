#ifndef DATE_TIME_EDITOR_H
#define DATE_TIME_EDITOR_H

#include "WatchCalendar.h"

typedef enum {
    DATE_EDIT_YEAR, DATE_EDIT_MONTH, DATE_EDIT_DAY, DATE_EDIT_HOUR,
    DATE_EDIT_MINUTE, DATE_EDIT_SECOND, DATE_EDIT_CONFIRM
} DateTimeField;

/* Increment or decrement one field. Year clamps; the other fields wrap locally. */
bool DateTimeEditor_Adjust(WatchDateTime *time, DateTimeField field, bool increase);

#endif
