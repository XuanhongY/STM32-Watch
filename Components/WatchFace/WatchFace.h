#ifndef WATCH_FACE_H
#define WATCH_FACE_H

#include "WatchRTC.h"

/* 仅绘制显存，由调用方刷新。 */
void WatchFace_Draw(const WatchDateTime *time);

/* previous 为上次成功显示的时间，首次或切换界面时传 NULL。 */
HAL_StatusTypeDef WatchFace_Update(const WatchDateTime *now, const WatchDateTime *previous);

#endif
