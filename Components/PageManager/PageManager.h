#ifndef WATCH_PAGE_MANAGER_H
#define WATCH_PAGE_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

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
} PageManager;

/* Event may navigate. Enter and Exit may update page state but must not
 * navigate while the stack is being changed. */
bool PageManager_Init(PageManager *manager, const Page *home);
const Page *PageManager_Current(const PageManager *manager);
bool PageManager_Push(PageManager *manager, const Page *page);
bool PageManager_Pop(PageManager *manager);
bool PageManager_BackToHome(PageManager *manager);
void PageManager_Event(const PageManager *manager, const void *event);
void PageManager_Update(const PageManager *manager);
bool PageManager_Render(const PageManager *manager);

#endif
