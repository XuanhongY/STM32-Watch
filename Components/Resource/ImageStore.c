#include "ImageStore.h"
#include "W25QXX.h"

enum { VERSION = 1, META_SIZE = 20, COMMIT_OFFSET = 20, HEADER_SIZE = 24, DATA_OFFSET = 256 };
static const uint8_t magic[] = {'I', 'M', 'G', '1'};
static const uint8_t committed[] = {0x7E, 0xC3, 0xA6, 0x51};
_Static_assert(W25QXX_WRITE_BASE + IMAGE_SLOTS * W25QXX_SECTOR_SIZE == W25QXX_WRITE_LIMIT,
               "Image partition geometry");
_Static_assert(DATA_OFFSET + IMAGE_BYTES <= W25QXX_SECTOR_SIZE, "Image slot size");

static struct {
    const uint8_t *data;
    uint32_t base;
    uint16_t offset;
    uint8_t meta[META_SIZE], phase;
} save;
enum { IDLE, CHECK_BLANK, DATA, META, COMMIT, ERASE, CHECK_ERASE };

static uint32_t slot_address(uint16_t id)
{
    return W25QXX_WRITE_BASE + (uint32_t)id * W25QXX_SECTOR_SIZE;
}

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t le32(const uint8_t *p)
{
    return le16(p) | ((uint32_t)le16(p + 2) << 16);
}

static uint32_t crc_update(uint32_t crc, const uint8_t *p, unsigned count)
{
    while (count--) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320UL : 0U);
    }
    return crc;
}

static bool erased(const uint8_t *p, unsigned count)
{
    while (count--) if (*p++ != 0xFFU) return false;
    return true;
}

static ImageResult map_result(W25QXX_Result result)
{
    switch (result) {
    case W25QXX_OK: return IMAGE_OK;
    case W25QXX_PENDING: return IMAGE_PENDING;
    case W25QXX_ERROR_DEVICE: return IMAGE_OFFLINE;
    case W25QXX_ERROR_BUSY: return IMAGE_BUSY;
    default: return IMAGE_IO;
    }
}

ImageResult ImageStore_Open(uint16_t id, ImageReader *reader)
{
    if (id >= IMAGE_SLOTS || !reader) return IMAGE_INVALID;
    *reader = (ImageReader){0};
    uint32_t base = slot_address(id);
    uint8_t header[HEADER_SIZE];
    W25QXX_Result result = W25QXX_Read(base, header, sizeof header);
    if (result != W25QXX_OK) return map_result(result);
    if (erased(header, sizeof header)) return IMAGE_EMPTY;
    if (le32(header + COMMIT_OFFSET) != le32(committed) ||
        le32(header) != le32(magic) || le16(header + 4) != VERSION ||
        le16(header + 6) != id || le16(header + 8) != IMAGE_WIDTH ||
        le16(header + 10) != IMAGE_HEIGHT || le32(header + 12) != IMAGE_BYTES)
        return IMAGE_BAD_HEADER;
    *reader = (ImageReader){base + DATA_OFFSET, le32(header + 16), UINT32_MAX, 0};
    return IMAGE_OK;
}

ImageResult ImageStore_LoadPage(ImageReader *reader, uint8_t data[IMAGE_WIDTH])
{
    if (!reader || !data || reader->page >= IMAGE_PAGES ||
        reader->address < W25QXX_WRITE_BASE + DATA_OFFSET ||
        reader->address > W25QXX_WRITE_LIMIT - IMAGE_BYTES ||
        (reader->address - W25QXX_WRITE_BASE) % W25QXX_SECTOR_SIZE != DATA_OFFSET)
        return IMAGE_INVALID;
    W25QXX_Result result = W25QXX_Read(reader->address + (uint32_t)reader->page * IMAGE_WIDTH,
                                      data, IMAGE_WIDTH);
    if (result != W25QXX_OK) return map_result(result);
    reader->crc = crc_update(reader->crc, data, IMAGE_WIDTH);
    if (++reader->page < IMAGE_PAGES) return IMAGE_PENDING;
    return (reader->crc ^ UINT32_MAX) == reader->expected_crc ? IMAGE_OK : IMAGE_BAD_CRC;
}

ImageResult ImageStore_Scan(ImageIndex *index)
{
    if (!index || index->next_slot > IMAGE_SLOTS) return IMAGE_INVALID;
    if (index->next_slot == IMAGE_SLOTS) return IMAGE_OK;
    uint16_t id = index->next_slot;
    ImageReader reader;
    ImageResult result = ImageStore_Open(id, &reader);
    if (result == IMAGE_OK) index->candidates[id / 8] |= (uint8_t)(1U << (id % 8));
    else if (result == IMAGE_BAD_HEADER) index->damaged = true;
    else if (result != IMAGE_EMPTY) return result;
    return ++index->next_slot == IMAGE_SLOTS ? IMAGE_OK : IMAGE_PENDING;
}

static uint16_t find(const ImageIndex *index, uint16_t id, bool forward)
{
    if (!index) return IMAGE_NO_SLOT;
    unsigned cursor = id < IMAGE_SLOTS ? id : (forward ? IMAGE_SLOTS - 1U : 0U);
    for (unsigned i = 0; i < IMAGE_SLOTS; ++i) {
        cursor = (cursor + (forward ? 1U : IMAGE_SLOTS - 1U)) % IMAGE_SLOTS;
        if (index->candidates[cursor / 8] & (1U << (cursor % 8))) return (uint16_t)cursor;
    }
    return IMAGE_NO_SLOT;
}

uint16_t ImageStore_FindNext(const ImageIndex *index, uint16_t current)
{
    return find(index, current, true);
}

uint16_t ImageStore_FindPrevious(const ImageIndex *index, uint16_t current)
{
    return find(index, current, false);
}

ImageResult ImageStore_Save(uint16_t id, const uint8_t data[IMAGE_BYTES])
{
    if (id >= IMAGE_SLOTS || !data) return IMAGE_INVALID;
    if (save.phase != IDLE) return IMAGE_BUSY;
    if (!W25QXX_GetInfo()->recognized) return IMAGE_OFFLINE;
    save.data = data;
    save.base = slot_address(id);
    save.offset = 0;
    uint8_t *m = save.meta;
    for (unsigned i = 0; i < sizeof magic; ++i) m[i] = magic[i];
    m[4] = VERSION; m[5] = 0;
    m[6] = (uint8_t)id; m[7] = (uint8_t)(id >> 8);
    m[8] = IMAGE_WIDTH; m[9] = 0;
    m[10] = IMAGE_HEIGHT; m[11] = 0;
    m[12] = IMAGE_BYTES & 255U; m[13] = IMAGE_BYTES >> 8; m[14] = 0; m[15] = 0;
    uint32_t crc = crc_update(UINT32_MAX, data, IMAGE_BYTES) ^ UINT32_MAX;
    for (unsigned i = 0; i < 4; ++i) m[16 + i] = (uint8_t)(crc >> (8U * i));
    save.phase = CHECK_BLANK;
    return IMAGE_PENDING;
}

ImageResult ImageStore_Delete(uint16_t id)
{
    if (id >= IMAGE_SLOTS) return IMAGE_INVALID;
    if (save.phase != IDLE) return IMAGE_BUSY;
    save.base = slot_address(id);
    W25QXX_Result result = W25QXX_StartErase(save.base);
    if (result == W25QXX_PENDING) save.phase = ERASE;
    return map_result(result);
}

static ImageResult start_program(uint32_t offset, const uint8_t *data, size_t size, uint8_t phase)
{
    W25QXX_Result result = W25QXX_StartProgram(save.base + offset, data, size);
    if (result == W25QXX_PENDING) save.phase = phase;
    return map_result(result);
}

static ImageResult check_blank(void)
{
    uint8_t block[128];
    W25QXX_Result result = W25QXX_Read(save.base + save.offset, block, sizeof block);
    if (result != W25QXX_OK) return map_result(result);
    if (!erased(block, sizeof block)) return save.phase == CHECK_ERASE ? IMAGE_IO : IMAGE_OCCUPIED;
    save.offset += sizeof block;
    if (save.offset < W25QXX_SECTOR_SIZE) return IMAGE_PENDING;
    if (save.phase == CHECK_ERASE) return IMAGE_OK;
    return start_program(DATA_OFFSET, save.data, IMAGE_BYTES, DATA);
}

static ImageResult step_save(void)
{
    if (save.phase == CHECK_BLANK || save.phase == CHECK_ERASE) return check_blank();
    W25QXX_Result result = W25QXX_PollWrite();
    if (result != W25QXX_OK) return map_result(result);
    if (save.phase == DATA) return start_program(0, save.meta, sizeof save.meta, META);
    if (save.phase == META) return start_program(COMMIT_OFFSET, committed, sizeof committed, COMMIT);
    if (save.phase == ERASE) {
        save.offset = 0;
        save.phase = CHECK_ERASE;
        return IMAGE_PENDING;
    }
    return IMAGE_OK;
}

ImageResult ImageStore_Poll(void)
{
    if (save.phase == IDLE) return IMAGE_INVALID;
    ImageResult result = step_save();
    if (result != IMAGE_PENDING) save.phase = IDLE;
    return result;
}
