#include "PageManager.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static PageManager manager;
static unsigned entered, exited, handled, updated;
static void enter(void) { ++entered; }
static void leave(void) { ++exited; }
static void update(void) { ++updated; }
static bool render(void) { return updated != 0; }
static void event(const void *data);
static const Page root = {enter, leave, event, update, render};
static const Page child = {enter, leave, event, update, render};
static const Page third = {enter, leave, NULL, NULL, NULL};
static const Page fourth = {enter, leave, NULL, NULL, NULL};
static const Page overflow = {enter, leave, NULL, NULL, NULL};

static void event(const void *data)
{
    CHECK(data);
    ++handled;
    CHECK(PageManager_Push(&manager, &child));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2 && PageManager_Init(&manager, &root));
    switch (atoi(argv[1])) {
    case 1:
        CHECK(PageManager_Push(&manager, &child));
        CHECK(PageManager_Push(&manager, &third));
        CHECK(PageManager_Push(&manager, &fourth));
        CHECK(!PageManager_Push(&manager, &overflow) && !PageManager_Push(&manager, &root));
        CHECK(PageManager_Current(&manager) == &fourth && entered == 4 && exited == 3);
        break;
    case 2:
        CHECK(!PageManager_Pop(&manager) && !PageManager_BackToHome(&manager));
        CHECK(PageManager_Current(&manager) == &root && entered == 1 && exited == 0);
        break;
    case 3:
        PageManager_Event(&manager, &handled);
        CHECK(handled == 1 && PageManager_Current(&manager) == &child);
        CHECK(!PageManager_Render(&manager));
        PageManager_Update(&manager);
        CHECK(updated == 1 && PageManager_Render(&manager));
        break;
    case 4:
        CHECK(PageManager_Push(&manager, &child));
        CHECK(PageManager_Push(&manager, &third));
        CHECK(PageManager_Pop(&manager) && PageManager_Current(&manager) == &child);
        CHECK(PageManager_BackToHome(&manager) && PageManager_Current(&manager) == &root);
        CHECK(entered == 5 && exited == 4);
        break;
    default: return 1;
    }
    return 0;
}
