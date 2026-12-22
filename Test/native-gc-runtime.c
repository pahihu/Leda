/* Exercise the collector contract independent of generated code. */
#include <stdio.h>
#include "native_runtime.h"

/* Use the runtime-owned diagnostics and globals, even when a linker
 * loads every member of libleda.a. */
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "GC check: %s\n", #c); return 1; } } while (0)

int main(void)
{
    native_init(512, 512, 3);
    currentContext = globalContext;
    /* A binary object's data[0] may be the only edge to a reference target. */
    globalContext->data[0] = gcalloc_binary(2);
    globalContext->data[0]->data[0] = gcalloc(1);
    globalContext->data[0]->data[0]->data[0] = globalContext;
    globalContext->data[0]->data[2] = (struct ledaValue*)(uintptr_t)123;
#ifdef LEDA_GC_BOEHM
    struct ledaValue* address = globalContext->data[0];
    struct ledaValue* target = address->data[0];
#endif
    for (int i = 0; i < 10; ++i) {
        for (int j = 0; j < 100; ++j) gcalloc(2);
        gcollect(0);
        CHECK(globalContext->data[0]->data[0]->data[0] == globalContext);
        CHECK((uintptr_t)globalContext->data[0]->data[2] == 123);
#ifdef LEDA_GC_BOEHM
        CHECK(globalContext->data[0] == address && address->data[0] == target);
#endif
    }
    rootStack[rootTop++] = globalContext->data[0];
    CHECK(gc_pop_root() == globalContext->data[0] && rootTop == 0);
#ifdef LEDA_GC_BOEHM
    CHECK(rootStack[0] == NULL);
    /* Native local pointers are also roots without registration. */
    struct ledaValue* local = gcalloc(1);
    local->data[0] = globalContext;
    gcollect(0);
    CHECK(local->data[0] == globalContext);
#endif
    puts("Collector binary edges, root lifetime and object identity: PASS");
    return 0;
}
