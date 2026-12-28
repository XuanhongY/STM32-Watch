#include "CRC32.h"

uint32_t CRC32_Update(uint32_t crc, const uint8_t *data, unsigned count)
{
    while (count--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320UL : 0U);
    }
    return crc;
}
