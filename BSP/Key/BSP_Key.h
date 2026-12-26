#ifndef WATCH_BSP_KEY_H
#define WATCH_BSP_KEY_H

#include <stdbool.h>

typedef enum {
    KEY_ID_UP = 0,
    KEY_ID_DOWN,
    KEY_ID_OK,
    KEY_ID_COUNT
} KeyId_t;

/* Raw active-low sample after MX_GPIO_Init. Invalid IDs return false. */
bool BSP_Key_Read(KeyId_t id);

#endif
