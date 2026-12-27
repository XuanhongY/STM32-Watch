#include "PageManager.h"
#include <stddef.h>

static void enter(const Page *page)
{
    if (page && page->enter) page->enter();
}

static void leave(const Page *page)
{
    if (page->exit) page->exit();
}

bool PageManager_Init(PageManager *manager, const Page *home)
{
    if (!manager || !home) return false;
    *manager = (PageManager){{home}, 1};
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
    leave(current);
    manager->stack[manager->depth++] = page;
    enter(page);
    return true;
}

bool PageManager_Pop(PageManager *manager)
{
    const Page *current = PageManager_Current(manager);
    if (!current || manager->depth <= 1) return false;
    leave(current);
    --manager->depth;
    enter(PageManager_Current(manager));
    return true;
}

bool PageManager_BackToHome(PageManager *manager)
{
    const Page *current = PageManager_Current(manager);
    if (!current || manager->depth <= 1) return false;
    leave(current);
    manager->depth = 1;
    enter(PageManager_Current(manager));
    return true;
}

void PageManager_Event(const PageManager *manager, const void *event)
{
    const Page *page = PageManager_Current(manager);
    if (page && page->event && event) page->event(event);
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
