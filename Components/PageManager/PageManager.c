#include "PageManager.h"

enum { IDLE, HANDLING, CONSUMED };

static void enter(const Page *page)
{
    if (page && page->enter) page->enter();
}

/* Only a successful navigation consumes the current event. */
static bool leave(PageManager *manager, const Page *page)
{
    if (manager->dispatch == CONSUMED) return false;
    if (manager->dispatch == HANDLING) manager->dispatch = CONSUMED;
    if (page->exit) page->exit();
    return true;
}

bool PageManager_Init(PageManager *manager, const Page *home)
{
    if (!manager || !home) return false;
    *manager = (PageManager){{home}, 1, IDLE};
    enter(home);
    return true;
}

const Page *PageManager_Current(const PageManager *manager)
{
    return manager && manager->depth ? manager->stack[manager->depth - 1U] : NULL;
}

bool PageManager_Push(PageManager *manager, const Page *page)
{
    const Page *current = PageManager_Current(manager);
    if (!current || !page || manager->depth >= sizeof manager->stack / sizeof manager->stack[0])
        return false;
    for (unsigned i = 0; i < manager->depth; ++i)
        if (manager->stack[i] == page) return false;
    if (!leave(manager, current)) return false;
    manager->stack[manager->depth++] = page;
    enter(page);
    return true;
}

bool PageManager_PushById(PageManager *manager, const Page *const *pages, size_t count, size_t id)
{
    return pages && id < count && PageManager_Push(manager, pages[id]);
}

bool PageManager_Pop(PageManager *manager)
{
    const Page *current = PageManager_Current(manager);
    if (!current || manager->depth <= 1) return false;
    if (!leave(manager, current)) return false;
    --manager->depth;
    enter(PageManager_Current(manager));
    return true;
}

bool PageManager_BackToHome(PageManager *manager)
{
    const Page *current = PageManager_Current(manager);
    if (!current || manager->depth <= 1) return false;
    if (!leave(manager, current)) return false;
    manager->depth = 1;
    enter(PageManager_Current(manager));
    return true;
}

void PageManager_Event(PageManager *manager, const void *event)
{
    const Page *page = PageManager_Current(manager);
    if (!page || !page->event || !event || manager->dispatch != IDLE) return;
    manager->dispatch = HANDLING;
    page->event(event);
    manager->dispatch = IDLE;
}

void PageManager_Update(const PageManager *manager)
{
    const Page *page = PageManager_Current(manager);
    if (page && page->update) page->update();
}

bool PageManager_Render(const PageManager *manager)
{
    const Page *page = PageManager_Current(manager);
    return page && page->render && page->render();
}
