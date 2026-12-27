// Alternative nonmoving collector for the Leda runtime.
// Licensed under the MIT license; see COPYING.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gc/gc.h>
#include <gc/gc_typed.h>
#include "memory.h"

extern int displayOperators;
struct ledaValue* rootStack[ROOTSTACKLIMIT];
int rootTop;
struct ledaValue* globalContext;
struct ledaValue* currentContext;
GcStackFrame* gcStackFrames;

static struct ledaValue *staticBase, *staticPointer;
static GC_descr binaryDescriptor;
static unsigned stressCount;
static int stress, traceGC;

static void GC_CALLBACK collectionEvent(GC_EventType event)
{
    if (event == GC_EVENT_START) puts("doing gc");
    if (event == GC_EVENT_END) puts("finished gc");
}

static size_t objectBytes(int sz)
{
    if (sz < 0 || sz > (INTPTR_MAX >> 2) ||
        (size_t)sz + 2 > SIZE_MAX / sizeof(struct ledaValue))
        yyerror("invalid object size");
    return ((size_t)sz + 2) * sizeof(struct ledaValue);
}

void gcinit(int staticsz, int dynamicsz)
{
    if (staticsz <= 0 || dynamicsz <= 0 ||
        (size_t)staticsz > SIZE_MAX / sizeof(struct ledaValue) ||
        (size_t)dynamicsz > SIZE_MAX / sizeof(struct ledaValue))
        yyerror("invalid memory space size");

    GC_INIT();
    /* Binary objects contain a class or reference target in data[0].
       Their trailing words (numeric bits, offsets, sidecars and inline string
       bytes) must not be interpreted as managed pointers. */
    GC_word bitmap[1] = {0};
    GC_set_bit(bitmap, 1);
    binaryDescriptor = GC_make_descriptor(bitmap, 2);

    size_t initial = (size_t)dynamicsz * sizeof(struct ledaValue);
    size_t existing = GC_get_heap_size();
    if (initial > existing && !GC_expand_hp(initial - existing))
        yyerror("not enough memory for initial heap");

    /* The original static arena contains roots, including globalContext.
       Uncollectable storage is scanned even if only interior pointers exist. */
    staticBase = GC_malloc_uncollectable((size_t)staticsz * sizeof(*staticBase));
    if (!staticBase) yyerror("not enough static memory");
    staticPointer = staticBase + staticsz;
    gcStackFrames = NULL;

    const char* trace = getenv("LEDA_GC_TRACE");
    traceGC = trace && strcmp(trace, "1") == 0;
    if (displayOperators || traceGC) {
        printf("boehm heap %zu bytes\n", GC_get_heap_size());
        GC_set_on_collection_event(collectionEvent);
    }
    const char* force = getenv("LEDA_GC_STRESS");
    stress = force && strcmp(force, "1") == 0;
    stressCount = 0;
}

struct ledaValue* staticAllocate(int sz)
{
    size_t bytes = objectBytes(sz);
    if (bytes / sizeof(*staticBase) > (size_t)(staticPointer - staticBase))
        yyerror("insufficient static memory");
    staticPointer -= bytes / sizeof(*staticBase);
    staticPointer->size = (intptr_t)sz << 2;
    return staticPointer;
}

/* This is only an estimate: Boehm can collect or grow even if the free
   byte count is sufficient, for example because of fragmentation. */
int gc_can_allocate(size_t words)
{
    return words <= GC_get_free_bytes() / sizeof(struct ledaValue);
}

static struct ledaValue* allocate(int sz, int binary)
{
    size_t bytes = objectBytes(sz);
    if (stress && ++stressCount % 32 == 0) GC_gcollect();
    struct ledaValue* value = binary
        ? GC_malloc_explicitly_typed(bytes, binaryDescriptor)
        : GC_malloc(bytes);
    if (!value) yyerror("insufficient memory after garbage collection");
    value->size = ((intptr_t)sz << 2) | (binary ? 2 : 0);
    return value;
}

struct ledaValue* gcalloc(int sz) { return allocate(sz, 0); }
struct ledaValue* gcalloc_binary(int sz) { return allocate(sz, 1); }
struct ledaValue* gcollect(int sz)
{
    GC_gcollect();
    return gcalloc(sz);
}

void dbaddr(uintptr_t addr, int offset)
{
    struct ledaValue* t = (struct ledaValue*)addr;
    printf("DB offset %d in %p is %p\n", offset, (void*)t, (void*)t->data[offset]);
}

void gc_report(void)
{
    if (traceGC)
        printf("gc reserved bytes %zu\n", GC_get_heap_size());
}
