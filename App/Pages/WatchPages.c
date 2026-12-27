#include "WatchPages.h"
#include "PageManager.h"
#include "ImageStore.h"
#include "W25QXX.h"
#include "OLED_Text.h"
#include "BSP_Key.h"

static PageManager pages;
static void home_event(const void *event);
static void menu_enter(void);
static void menu_event(const void *event);
static bool menu_render(void);
static void gallery_enter(void);
static void gallery_event(const void *event);
static void gallery_update(void);
static bool gallery_render(void);

static const Page home = {.event = home_event};
static const Page menu = {.enter = menu_enter, .event = menu_event, .render = menu_render};
static const Page gallery = {.enter = gallery_enter, .event = gallery_event,
                             .update = gallery_update, .render = gallery_render};
static uint32_t transition_at;
static uint8_t held_at_transition, menu_choice;
static bool transitioned, dirty;
static ImageIndex index;
static ImageReader reader;
static uint16_t picture;
enum { PROBE, SCAN, OPEN, LOAD, READY, EMPTY, OFFLINE, BAD_CRC, BAD_HEADER };
static uint8_t gallery_state;

static bool short_press(const KeyEvent_t *e)
{
    return (e->events & BUTTON_EVENT_SHORT) && !(e->events & BUTTON_EVENT_LONG);
}

static void home_event(const void *event)
{
    const KeyEvent_t *e = event;
    if (e->key_id == KEY_ID_OK && short_press(e)) PageManager_Push(&pages, &menu);
}

static void menu_enter(void) { dirty = true; }

static void menu_event(const void *event)
{
    const KeyEvent_t *e = event;
    if (e->key_id == KEY_ID_OK && (e->events & BUTTON_EVENT_LONG))
        PageManager_BackToHome(&pages);
    else if (short_press(e)) {
        if (e->key_id == KEY_ID_OK) {
            if (menu_choice == 0) PageManager_Push(&pages, &gallery);
            else PageManager_BackToHome(&pages);
        } else {
            menu_choice ^= 1U;
            dirty = true;
        }
    }
}

static bool menu_render(void)
{
    if (!dirty) return false;
    dirty = false;
    OLED_Clear();
    OLED_DrawString(8, 5, "MENU", OLED_WHITE);
    OLED_DrawString(8, 24, menu_choice == 0 ? "> Gallery" : "  Gallery", OLED_WHITE);
    OLED_DrawString(8, 38, menu_choice == 1 ? "> Home" : "  Home", OLED_WHITE);
    OLED_DrawString(8, 56, "OK: select", OLED_WHITE);
    return true;
}

static void gallery_enter(void)
{
    index = (ImageIndex){0};
    picture = IMAGE_NO_SLOT;
    gallery_state = PROBE;
    dirty = true;
}

static void gallery_event(const void *event)
{
    const KeyEvent_t *e = event;
    if (e->key_id == KEY_ID_OK && (e->events & BUTTON_EVENT_LONG)) {
        PageManager_Pop(&pages);
        return;
    }
    if (e->key_id == KEY_ID_OK || !short_press(e) || picture == IMAGE_NO_SLOT ||
        gallery_state == OFFLINE) return;
    uint16_t next = e->key_id == KEY_ID_UP ? ImageStore_FindPrevious(&index, picture)
                                           : ImageStore_FindNext(&index, picture);
    if (next == picture || next == IMAGE_NO_SLOT) return;
    picture = next;
    gallery_state = OPEN;
    dirty = false;
}

static void gallery_error(ImageResult result)
{
    if (result == IMAGE_BAD_HEADER) gallery_state = BAD_HEADER;
    else if (result == IMAGE_BAD_CRC) gallery_state = BAD_CRC;
    else gallery_state = OFFLINE;
    dirty = true;
}

static void gallery_update(void)
{
    if (gallery_state == PROBE) {
        if (W25QXX_Init() != W25QXX_OK) gallery_error(IMAGE_OFFLINE);
        else gallery_state = SCAN;
    } else if (gallery_state == SCAN) {
        uint32_t started = HAL_GetTick();
        for (unsigned i = 0; i < 8; ++i) {
            ImageResult result = ImageStore_Scan(&index);
            if (result == IMAGE_PENDING) {
                if (HAL_GetTick() - started >= 2U) break;
                continue;
            }
            if (result == IMAGE_OK) {
                picture = ImageStore_FindNext(&index, IMAGE_NO_SLOT);
                if (picture != IMAGE_NO_SLOT) {
                    gallery_state = OPEN;
                    dirty = false;
                } else {
                    gallery_state = index.damaged ? BAD_HEADER : EMPTY;
                    dirty = true;
                }
            } else gallery_error(result);
            break;
        }
    } else if (gallery_state == OPEN) {
        ImageResult result = ImageStore_Open(picture, &reader);
        if (result == IMAGE_OK) gallery_state = LOAD;
        else gallery_error(result);
    } else if (gallery_state == LOAD) {
        uint8_t page[IMAGE_WIDTH];
        uint8_t position = reader.page;
        ImageResult result = ImageStore_LoadPage(&reader, page);
        if (result == IMAGE_OK || result == IMAGE_PENDING) {
            OLED_SetPage(position, page);
            if (result == IMAGE_OK) {
                gallery_state = READY;
                dirty = true;
            }
        } else gallery_error(result);
    }
}

static bool gallery_render(void)
{
    if (!dirty || gallery_state == OPEN || gallery_state == LOAD) return false;
    dirty = false;
    if (gallery_state == READY) return true;
    const char *message = "Scanning...";
    if (gallery_state == EMPTY) message = "No pictures";
    if (gallery_state == OFFLINE) message = "Flash offline";
    if (gallery_state == BAD_CRC) message = "Image CRC error";
    if (gallery_state == BAD_HEADER) message = "Bad image header";
    OLED_Clear();
    OLED_DrawString(8, 5, "GALLERY", OLED_WHITE);
    OLED_DrawString(8, 27, message, OLED_WHITE);
    OLED_DrawString(8, 56, "Hold OK: back", OLED_WHITE);
    return true;
}

void WatchPages_Init(void)
{
    menu_choice = 0;
    held_at_transition = 0;
    transitioned = false;
    PageManager_Init(&pages, &home);
}

bool WatchPages_IsHome(void)
{
    return PageManager_Current(&pages) == &home;
}

bool WatchPages_Event(const KeyEvent_t *event)
{
    uint8_t held_before = held_at_transition;
    held_at_transition &= event->pressed_mask;
    if (event->timestamp_ms != transition_at) transitioned = false;
    if (event->key_id >= KEY_ID_COUNT || !event->events || transitioned ||
        (held_before & (1U << event->key_id))) return false;
    const Page *previous = PageManager_Current(&pages);
    PageManager_Event(&pages, event);
    if (PageManager_Current(&pages) == previous) return false;
    held_at_transition = event->pressed_mask;
    transition_at = event->timestamp_ms;
    transitioned = true;
    return true;
}

void WatchPages_Update(void) { PageManager_Update(&pages); }
bool WatchPages_Render(void) { return PageManager_Render(&pages); }
void WatchPages_RetryRender(void) { dirty = true; }

void WatchPages_DisplayReset(void)
{
    if (PageManager_Current(&pages) == &gallery &&
        (gallery_state == LOAD || gallery_state == READY)) gallery_state = OPEN;
    dirty = true;
}

bool WatchPages_HasWork(void)
{
    return PageManager_Current(&pages) == &gallery && gallery_state <= LOAD;
}
