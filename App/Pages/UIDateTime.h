#ifndef UI_DATE_TIME_H
#define UI_DATE_TIME_H

#include "DateTimeEditor.h"

typedef enum {
    DATE_VIEW_EDIT, DATE_VIEW_READ_ERROR, DATE_VIEW_OUT_OF_RANGE, DATE_VIEW_WRITE_ERROR
} DateTimeView;

void UIDateTime_Draw(const WatchDateTime *time, DateTimeField field, DateTimeView view);

#endif
