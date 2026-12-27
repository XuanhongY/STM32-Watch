#include "ImageStore.h"
#include "W25QXX.h"
#include "nor.h"
#include "spi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

GPIO_TypeDef port_b;
static uint32_t tick;
static uint8_t image[IMAGE_BYTES];
uint32_t HAL_GetTick(void) { return tick; }

static W25QXX_Result finish_write(void)
{
    for (unsigned i = 0; i < 200; ++i) {
        W25QXX_Result result = W25QXX_PollWrite();
        if (result != W25QXX_PENDING) return result;
        tick += 10;
    }
    CHECK(false);
    return W25QXX_ERROR_TIMEOUT;
}

static ImageResult finish_save(void)
{
    for (unsigned i = 0; i < 200; ++i) {
        ImageResult result = ImageStore_Poll();
        if (result != IMAGE_PENDING) return result;
        tick += 10;
    }
    CHECK(false);
    return IMAGE_IO;
}

static void store(uint16_t id)
{
    CHECK(ImageStore_Save(id, image) == IMAGE_PENDING);
    CHECK(finish_save() == IMAGE_OK);
}

static ImageResult load(uint16_t id)
{
    ImageReader reader;
    ImageResult result = ImageStore_Open(id, &reader);
    if (result != IMAGE_OK) return result;
    for (unsigned i = 0; i < IMAGE_PAGES; ++i) {
        uint8_t page[IMAGE_WIDTH];
        result = ImageStore_LoadPage(&reader, page);
        if (result != IMAGE_PENDING && result != IMAGE_OK) return result;
        CHECK(memcmp(page, image + i * IMAGE_WIDTH, sizeof page) == 0);
    }
    return result;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    Nor_Reset();
    CHECK(W25QXX_Init() == W25QXX_OK);
    for (unsigned i = 0; i < sizeof image; ++i) image[i] = (uint8_t)(i ^ (i >> 8));
    uint32_t base = W25QXX_WRITE_BASE;
    ImageIndex index = {0};
    switch (atoi(argv[1])) {
    case 1:
        CHECK(W25QXX_StartProgram(base + 255, image, 258) == W25QXX_PENDING);
        CHECK(finish_write() == W25QXX_OK && nor_programs == 3);
        CHECK(!memcmp(nor_bytes + 255, image, 258) && nor_bytes[254] == 0xFF);
        break;
    case 2:
        nor_wel_fail = true;
        CHECK(W25QXX_StartProgram(base, image, 1) == W25QXX_PENDING);
        CHECK(finish_write() == W25QXX_ERROR_WEL && !nor_programs);
        break;
    case 3:
        tick = UINT32_MAX - 10U;
        nor_busy_forever = true;
        CHECK(W25QXX_StartProgram(base, image, 1) == W25QXX_PENDING);
        CHECK(finish_write() == W25QXX_ERROR_TIMEOUT && nor_programs == 1);
        break;
    case 4:
        nor_bytes[0] = 0;
        nor_bytes[4096] = 0;
        CHECK(ImageStore_Delete(0) == IMAGE_PENDING);
        CHECK(finish_save() == IMAGE_OK && nor_erases == 1);
        CHECK(nor_bytes[0] == 0xFF && nor_bytes[4096] == 0);
        break;
    case 5:
        CHECK(W25QXX_StartProgram(base - 1, image, 1) == W25QXX_ERROR_RANGE);
        CHECK(W25QXX_StartProgram(W25QXX_WRITE_LIMIT - 1, image, 2) == W25QXX_ERROR_RANGE);
        CHECK(W25QXX_StartProgram(base, image, SIZE_MAX) == W25QXX_ERROR_RANGE);
        CHECK(W25QXX_StartErase(base + 1) == W25QXX_ERROR_PARAM);
        CHECK(W25QXX_StartErase(W25QXX_WRITE_LIMIT) == W25QXX_ERROR_RANGE);
        CHECK(!nor_programs && !nor_erases);
        break;
    case 6: {
        CHECK(ImageStore_Save(IMAGE_SLOTS, image) == IMAGE_INVALID);
        CHECK(ImageStore_Delete(UINT16_MAX) == IMAGE_INVALID);
        CHECK(load(IMAGE_SLOTS) == IMAGE_INVALID);
        ImageReader invalid = {W25QXX_WRITE_LIMIT, 0, 0, 0};
        CHECK(ImageStore_LoadPage(&invalid, image) == IMAGE_INVALID);
        CHECK(!nor_headers && !nor_erases && !nor_programs);
        break;
    }
    case 7:
        store(IMAGE_SLOTS - 1);
        CHECK(load(IMAGE_SLOTS - 1) == IMAGE_OK && nor_programs == 6 && !nor_erases);
        CHECK(!memcmp(nor_bytes + sizeof nor_bytes - W25QXX_SECTOR_SIZE,
            "\x49\x4D\x47\x31\x01\x00\xFF\x03\x80\x00\x40\x00"
            "\x00\x04\x00\x00\xFB\x1F\x1B\x42\x7E\xC3\xA6\x51", 24));
        break;
    case 8: {
        store(0);
        nor_bytes[256] ^= 1U;
        ImageReader reader;
        uint8_t page[IMAGE_WIDTH];
        CHECK(ImageStore_Open(0, &reader) == IMAGE_OK);
        for (unsigned i = 0; i < 7; ++i) CHECK(ImageStore_LoadPage(&reader, page) == IMAGE_PENDING);
        CHECK(ImageStore_LoadPage(&reader, page) == IMAGE_BAD_CRC);
        break;
    }
    case 9:
        nor_fail_program = 6; /* payload and metadata complete, commit never sent */
        CHECK(ImageStore_Save(0, image) == IMAGE_PENDING);
        CHECK(finish_save() == IMAGE_IO && nor_programs == 5);
        CHECK(load(0) == IMAGE_BAD_HEADER && nor_bytes[20] == 0xFF);
        break;
    case 10:
        store(0);
        nor_bytes[8] = 0;
        CHECK(load(0) == IMAGE_BAD_HEADER);
        nor_bytes[8] = IMAGE_WIDTH;
        nor_bytes[21] = 0xFF;
        CHECK(load(0) == IMAGE_BAD_HEADER);
        break;
    case 11:
    case 12:
        if (atoi(argv[1]) == 12) {
            store(3);
            store(930);
        }
        for (unsigned i = 0; i < IMAGE_SLOTS; ++i)
            CHECK(ImageStore_Scan(&index) == (i + 1 == IMAGE_SLOTS ? IMAGE_OK : IMAGE_PENDING));
        if (atoi(argv[1]) == 11) CHECK(ImageStore_FindNext(&index, IMAGE_NO_SLOT) == IMAGE_NO_SLOT);
        else {
            unsigned before = nor_headers;
            CHECK(ImageStore_FindNext(&index, IMAGE_NO_SLOT) == 3);
            CHECK(ImageStore_FindNext(&index, 3) == 930 && ImageStore_FindNext(&index, 930) == 3);
            CHECK(ImageStore_FindPrevious(&index, 3) == 930 && ImageStore_FindPrevious(&index, 930) == 3);
            CHECK(nor_headers == before);
        }
        break;
    case 13:
        nor_bytes[4095] = 0; /* unknown data outside the image area still occupies the slot */
        CHECK(ImageStore_Save(0, image) == IMAGE_PENDING);
        CHECK(finish_save() == IMAGE_OCCUPIED && !nor_programs && !nor_erases);
        break;
    case 14:
        nor_bytes[0] = 0;
        CHECK(W25QXX_StartProgram(base, image + 1, 1) == W25QXX_PENDING);
        CHECK(finish_write() == W25QXX_ERROR_VERIFY && nor_bytes[0] == 0);
        break;
    case 15:
        nor_fail_program = 2;
        CHECK(ImageStore_Save(0, image) == IMAGE_PENDING);
        CHECK(finish_save() == IMAGE_IO && nor_programs == 1);
        CHECK(load(0) == IMAGE_EMPTY && nor_bytes[20] == 0xFF);
        CHECK(ImageStore_Save(0, image) == IMAGE_PENDING);
        CHECK(finish_save() == IMAGE_OCCUPIED);
        break;
    default: return 1;
    }
    return 0;
}
