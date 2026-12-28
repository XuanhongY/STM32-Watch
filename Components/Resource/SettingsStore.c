#include "SettingsStore.h"
#include "CRC32.h"

enum { SCHEMA = 1, PAYLOAD_SIZE = 2, SEQUENCE_OFFSET = 8, PAYLOAD_OFFSET = 12,
       CRC_OFFSET = 14, BODY_SIZE = 18, COMMIT_OFFSET = 256 };
enum { IDLE, ERASE, BODY, COMMIT };
static const uint8_t magic[] = {'S', 'E', 'T', '1'};
static const uint8_t marker[] = {0x53, 0xC7, 0xA5, 0x19};
const uint8_t settings_timeout_options[SETTINGS_TIMEOUT_COUNT] = {5, 10, 15, 30, 60, 120, 0};

_Static_assert(W25QXX_SETTINGS_SLOTS == 2 && BODY_SIZE <= COMMIT_OFFSET &&
               COMMIT_OFFSET + sizeof marker <= W25QXX_SECTOR_SIZE, "Settings record geometry");

typedef struct {
    WatchSettings values;
    uint32_t sequence;
    uint8_t slot;
    bool valid;
} Record;

static struct {
    uint8_t body[BODY_SIZE];
    uint8_t slot, phase;
} job;
static bool has_record;

bool SettingsStore_HasRecord(void) { return has_record; }

static bool valid(WatchSettings settings)
{
    if (settings.brightness < 5 || settings.brightness > 100 || settings.brightness % 5)
        return false;
    for (unsigned i = 0; i < SETTINGS_TIMEOUT_COUNT; ++i)
        if (settings_timeout_options[i] == settings.screen_off_seconds) return true;
    return false;
}

static uint32_t unpack32(const uint8_t *p)
{
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void pack32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8U * i));
}

static uint32_t body_crc(const uint8_t *body)
{
    return CRC32_Update(UINT32_MAX, body, CRC_OFFSET) ^ UINT32_MAX;
}

static uint32_t slot_address(unsigned slot)
{
    return W25QXX_SETTINGS_BASE + slot * W25QXX_SECTOR_SIZE;
}

static W25QXX_Result read_record(unsigned slot, Record *record)
{
    uint8_t body[BODY_SIZE];
    uint8_t committed[sizeof marker];
    uint32_t address = slot_address(slot);
    W25QXX_Result result = W25QXX_Read(address + COMMIT_OFFSET, committed, sizeof committed);
    if (result != W25QXX_OK) return result;
    if (unpack32(committed) != unpack32(marker)) return W25QXX_OK;
    result = W25QXX_Read(address, body, sizeof body);
    if (result != W25QXX_OK) return result;

    WatchSettings settings = {body[PAYLOAD_OFFSET], body[PAYLOAD_OFFSET + 1]};
    if (unpack32(body) == unpack32(magic) && body[4] == SCHEMA && !body[5] &&
        body[6] == PAYLOAD_SIZE && !body[7] && valid(settings) &&
        unpack32(body + CRC_OFFSET) == body_crc(body)) {
        *record = (Record){settings, unpack32(body + SEQUENCE_OFFSET), (uint8_t)slot, true};
    }
    return W25QXX_OK;
}

static W25QXX_Result latest(Record *record)
{
    /* SR1 remains readable during a write left in progress across MCU reset. */
    uint8_t status;
    W25QXX_Result result = W25QXX_ReadStatus(1, &status);
    if (result != W25QXX_OK) return result;
    if (status == 0xFFU) return W25QXX_ERROR_DEVICE;
    if (status & 1U) return W25QXX_ERROR_BUSY;
    result = W25QXX_Init();
    if (result != W25QXX_OK) return result;
    result = read_record(0, record);
    if (result != W25QXX_OK) return result;
    Record second = {0};
    result = read_record(1, &second);
    if (result != W25QXX_OK) return result;

    uint32_t distance = second.sequence - record->sequence;
    if (second.valid && (!record->valid || (distance && distance < UINT32_C(0x80000000))))
        *record = second;
    return W25QXX_OK;
}

WatchSettings SettingsStore_Defaults(void)
{
    return (WatchSettings){SETTINGS_BRIGHTNESS_DEFAULT, settings_timeout_options[SETTINGS_TIMEOUT_DEFAULT_INDEX]};
}

W25QXX_Result SettingsStore_Load(WatchSettings *settings)
{
    if (!settings) return W25QXX_ERROR_PARAM;
    if (job.phase != IDLE) return W25QXX_ERROR_BUSY;
    Record record = {.values = SettingsStore_Defaults()};
    W25QXX_Result result = latest(&record);
    has_record = result == W25QXX_OK && record.valid;
    if (result == W25QXX_OK) *settings = record.values;
    return result;
}

static W25QXX_Result save_values(WatchSettings settings, bool require_record)
{
    if (!valid(settings)) return W25QXX_ERROR_PARAM;
    if (job.phase != IDLE) return W25QXX_ERROR_BUSY;
    /* Rescan on every new transaction, including after an uncertain commit. */
    Record record = {.values = SettingsStore_Defaults()};
    W25QXX_Result result = latest(&record);
    if (result != W25QXX_OK) return result;
    has_record = record.valid;
    if ((!require_record || record.valid) && settings.brightness == record.values.brightness &&
        settings.screen_off_seconds == record.values.screen_off_seconds) return W25QXX_OK;

    job.slot = record.valid ? (uint8_t)(1U - record.slot) : 0;
    uint8_t *body = job.body;
    pack32(body, unpack32(magic));
    body[4] = SCHEMA; body[5] = 0;
    body[6] = PAYLOAD_SIZE; body[7] = 0;
    pack32(body + SEQUENCE_OFFSET, record.sequence + 1U);
    body[PAYLOAD_OFFSET] = settings.brightness;
    body[PAYLOAD_OFFSET + 1] = settings.screen_off_seconds;
    pack32(body + CRC_OFFSET, body_crc(body));
    result = W25QXX_StartSettingsErase(job.slot);
    if (result == W25QXX_PENDING) job.phase = ERASE;
    return result;
}

W25QXX_Result SettingsStore_Save(WatchSettings settings)
{
    return save_values(settings, false);
}

W25QXX_Result SettingsStore_Reset(void)
{
    return save_values(SettingsStore_Defaults(), true);
}

static W25QXX_Result start_body(void)
{
    uint8_t bytes[BODY_SIZE];
    uint32_t address = slot_address(job.slot);
    W25QXX_Result result = W25QXX_Read(address + COMMIT_OFFSET, bytes, sizeof marker);
    if (result != W25QXX_OK) return result;
    if (unpack32(bytes) != UINT32_MAX) return W25QXX_ERROR_VERIFY;
    result = W25QXX_Read(address, bytes, sizeof bytes);
    if (result != W25QXX_OK) return result;
    for (unsigned i = 0; i < sizeof bytes; ++i)
        if (bytes[i] != 0xFFU) return W25QXX_ERROR_VERIFY;
    return W25QXX_StartSettingsProgram(job.slot, 0, job.body, sizeof job.body);
}

W25QXX_Result SettingsStore_Poll(void)
{
    if (job.phase == IDLE) return W25QXX_ERROR_PARAM;
    W25QXX_Result result = W25QXX_PollWrite();
    if (result == W25QXX_PENDING) return result;
    uint8_t completed = job.phase;
    job.phase = IDLE;
    if (result != W25QXX_OK) return result;
    if (completed == ERASE) {
        result = start_body();
        if (result == W25QXX_PENDING) job.phase = BODY;
    } else if (completed == BODY) {
        result = W25QXX_StartSettingsProgram(job.slot, COMMIT_OFFSET, marker, sizeof marker);
        if (result == W25QXX_PENDING) job.phase = COMMIT;
    } else {
        has_record = true;
    }
    return result;
}
