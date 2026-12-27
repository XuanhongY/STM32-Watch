#ifndef WATCH_IMAGE_STORE_H
#define WATCH_IMAGE_STORE_H

#include <stdbool.h>
#include <stdint.h>

enum { IMAGE_WIDTH = 128, IMAGE_HEIGHT = 64, IMAGE_PAGES = 8,
       IMAGE_BYTES = 1024, IMAGE_SLOTS = 1024, IMAGE_NO_SLOT = 1024 };

typedef enum {
    IMAGE_OK, IMAGE_PENDING, IMAGE_EMPTY, IMAGE_BAD_HEADER, IMAGE_BAD_CRC,
    IMAGE_OFFLINE, IMAGE_BUSY, IMAGE_INVALID, IMAGE_OCCUPIED, IMAGE_IO
} ImageResult;

typedef struct {
    uint32_t address, expected_crc, crc;
    uint8_t page;
} ImageReader;

typedef struct {
    uint8_t candidates[IMAGE_SLOTS / 8];
    uint16_t next_slot;
    bool damaged;
} ImageIndex;

/* IDs are physical slots 0..1023. Save requires a wholly erased slot.
 * Source remains valid through completion. Only Delete requests an erase. */
ImageResult ImageStore_Save(uint16_t id, const uint8_t data[IMAGE_BYTES]);
ImageResult ImageStore_Delete(uint16_t id);
ImageResult ImageStore_Poll(void);

/* One header or one page per call. Do not display pages until LoadPage
 * returns IMAGE_OK on the final page (CRC validated). */
ImageResult ImageStore_Open(uint16_t id, ImageReader *reader);
ImageResult ImageStore_LoadPage(ImageReader *reader, uint8_t data[IMAGE_WIDTH]);
ImageResult ImageStore_Scan(ImageIndex *index); /* start with zero-initialized index */
uint16_t ImageStore_FindNext(const ImageIndex *index, uint16_t current);
uint16_t ImageStore_FindPrevious(const ImageIndex *index, uint16_t current);

#endif
