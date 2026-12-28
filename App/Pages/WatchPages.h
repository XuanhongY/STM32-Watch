#ifndef WATCH_PAGES_H
#define WATCH_PAGES_H
#include "KeyInput.h"

void WatchPages_Init(void);
bool WatchPages_IsHome(void);
bool WatchPages_Event(const KeyEvent_t *event); /* true if the top page changed */
void WatchPages_Update(void);
bool WatchPages_Render(void); /* true if a complete frame is ready to flush */
void WatchPages_DisplayReset(void); /* OLED_Init cleared RAM and hardware */
void WatchPages_RetryRender(void);
bool WatchPages_HasWork(void);
uint8_t WatchPages_BrightnessTarget(void);
uint16_t WatchPages_ScreenOffSeconds(void);
void WatchPages_ContrastResult(bool applied);

#endif
