#ifndef WATCH_PAGE_MANAGER_H
#define WATCH_PAGE_MANAGER_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

typedef struct {
    void (*enter)(void);
    void (*exit)(void);
    void (*event)(const void *event);
    void (*update)(void);
    bool (*render)(void);
} Page;

typedef struct {
    const Page *stack[4];
    uint8_t depth;
    uint8_t dispatch;
} PageManager;

/* Event may navigate once. Enter and Exit may update page state but must not
 * navigate while the stack is being changed. */
bool PageManager_Init(PageManager *manager, const Page *home);
const Page *PageManager_Current(const PageManager *manager);
bool PageManager_Push(PageManager *manager, const Page *page);
/* ID is an index into a caller-owned table of count page pointers. */
bool PageManager_PushById(PageManager *manager, const Page *const *pages, size_t count, size_t id);
bool PageManager_Pop(PageManager *manager);
bool PageManager_BackToHome(PageManager *manager);
void PageManager_Event(PageManager *manager, const void *event);
void PageManager_Update(const PageManager *manager);
bool PageManager_Render(const PageManager *manager);

#endif
