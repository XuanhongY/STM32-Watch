#include "GalleryDemo.h"
#ifdef WATCH_GALLERY_DEMO
#include "ImageStore.h"
#include "W25QXX.h"
#include "gallery_picture.h"

/* Debugger-only interlock. Neither boot nor entering Gallery starts a write. */
volatile uint32_t gallery_demo_request;
volatile ImageResult gallery_demo_result = IMAGE_EMPTY;
static bool attempted, active;

bool GalleryDemo_Step(bool home)
{
    if (!attempted && home && gallery_demo_request == 0x47414C31UL) {
        gallery_demo_request = 0;
        attempted = true;
        gallery_demo_result = W25QXX_Init() == W25QXX_OK
            ? ImageStore_Save(0, gallery_picture) : IMAGE_OFFLINE;
        active = gallery_demo_result == IMAGE_PENDING;
    } else if (active) {
        gallery_demo_result = ImageStore_Poll();
        active = gallery_demo_result == IMAGE_PENDING;
    }
    return active;
}
#else
bool GalleryDemo_Step(bool home)
{
    (void)home;
    return false;
}
#endif
