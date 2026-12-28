#ifndef WATCH_CRC32_H
#define WATCH_CRC32_H

#include <stdint.h>

uint32_t CRC32_Update(uint32_t crc, const uint8_t *data, unsigned count);

#endif
