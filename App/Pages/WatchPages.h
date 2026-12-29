#ifndef WATCH_PAGES_H
#define WATCH_PAGES_H
#include "KeyInput.h"
#include "SettingsStore.h"
#include "WatchCalendar.h"

typedef enum { SETTINGS_STORED, SETTINGS_SAVING, SETTINGS_RAM_ONLY } SettingsStatus;

void WatchPages_Init(void);
bool WatchPages_IsHome(void);
bool WatchPages_Event(const KeyEvent_t *event); /* true if page or System view changed */
void WatchPages_Update(void);
bool WatchPages_Render(void); /* true if a complete frame is ready to flush */
enum { WATCH_FRAME_MENU_ICONS = 1, WATCH_FRAME_MENU_LABEL = 2, WATCH_FRAME_MENU_PILL = 4,
       WATCH_FRAME_BRIGHTNESS_BAR = 8, WATCH_FRAME_MENU_STAR = 16 };
uint8_t WatchPages_FrameRegions(void); /* Zero requests a full flush. */
uint32_t WatchPages_MenuWait(uint32_t now_ms, uint32_t limit_ms);
void WatchPages_StopMenuMotion(void);
typedef enum { WATCH_SLIDE_NONE, WATCH_SLIDE_WAIT, WATCH_SLIDE_DRAWN } WatchSlideFrame;
WatchSlideFrame WatchPages_RenderSlide(const WatchDateTime *face, bool clock_ok);
void WatchPages_FrameDisplayed(bool usable);
bool WatchPages_Sliding(void);
void WatchPages_DisplayReset(void); /* OLED_Init cleared RAM and hardware */
void WatchPages_RetryRender(void);
bool WatchPages_HasWork(void);
uint8_t WatchPages_BrightnessTarget(void);
uint16_t WatchPages_ScreenOffSeconds(void);
void WatchPages_ContrastResult(bool applied);
WatchSettings WatchPages_ConfirmedSettings(void);
void WatchPages_RestoreSettings(WatchSettings settings);
void WatchPages_SettingsStatus(SettingsStatus status);
void WatchPages_ResetResult(bool success);

#endif
