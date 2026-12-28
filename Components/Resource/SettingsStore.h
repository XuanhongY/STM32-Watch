#ifndef WATCH_SETTINGS_STORE_H
#define WATCH_SETTINGS_STORE_H

#include "W25QXX.h"

enum { SETTINGS_TIMEOUT_COUNT = 7, SETTINGS_TIMEOUT_DEFAULT_INDEX = 3,
       SETTINGS_BRIGHTNESS_DEFAULT = 50 };
extern const uint8_t settings_timeout_options[SETTINGS_TIMEOUT_COUNT];

typedef struct {
    uint8_t brightness;
    uint8_t screen_off_seconds; /* zero means Never */
} WatchSettings;

/* All calls run in the Flash owner task, outside other Flash jobs.
 * Load changes *settings only on success (defaults when both slots are invalid).
 * Save may return OK without writing when the requested values are already stored. */
W25QXX_Result SettingsStore_Load(WatchSettings *settings);
W25QXX_Result SettingsStore_Save(WatchSettings settings);
WatchSettings SettingsStore_Defaults(void);
W25QXX_Result SettingsStore_Reset(void);
W25QXX_Result SettingsStore_Poll(void);
bool SettingsStore_HasRecord(void);

#endif
