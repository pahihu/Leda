/* The parser-free runtime must keep field payloads unboxed until observed. */
#include "native_runtime.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "numeric field storage check failed at line %d\n", __LINE__); \
    return NULL; \
} } while (0)
static int failed = 1;
static const int indices[] = {-1,-1,0,1,-1};
static const NativeFieldLayout layout = {4,2,indices};
static Value* table(void) { return globalContext->data[11]; }
static Value* base(void) { return globalContext->data[8]; }
static NativeNumber large_int(void) { return native_number_int(INTPTR_MIN); }
static NativeNumber negzero(void)
{
    return native_number_real_bits((LedaUInt)1 << (LEDA_WORD_BYTES * 8 - 1));
}
static NativeNumber nil(void) { return native_number_boxed(NULL); }
static Value* no_op(void) { return NULL; }
static const NativeCode wrong = {no_op};
static NativeNumber peek(int slot)
{
    return native_field_peek(base, slot, "field", NATIVE_BOXED, 0, NULL);
}
static Value* read(int slot) { return native_offset(base(), slot, "field"); }
static Value* ref(void) { return native_reference(base(), 2, "field"); }
static Value* boxed(void) { return globalContext->data[9]; }
static Value* test(void)
{
    globalContext->data[8] = native_field_instance(table, &layout,
        (NativeNumberExpr const[]){large_int,negzero,large_int,NULL});
    NativeNumber n = peek(2);
    CHECK(n.kind == NATIVE_INTEGER && n.u.i == INTPTR_MIN);
    CHECK(peek(4).kind == NATIVE_BOXED);
    globalContext->data[10] = read(4);
    gcollect(0);
    CHECK(base()->data[0] == table());
    CHECK(base()->data[1] == globalContext);
    CHECK(read(4) == globalContext->data[10]);
    n = peek(3);
    CHECK(n.kind == NATIVE_REAL);
    LedaUInt bits;
    memcpy(&bits, &n.u.r, sizeof(bits));
    CHECK(bits == ((LedaUInt)1 << (LEDA_WORD_BYTES * 8 - 1)));

    /* Guard failures and ordinary dereferencing materialize the actual
     * slot once; relocation preserves the exposed identity. */
    n = native_field_peek(base, 2, "field", NATIVE_INTEGER, 5, &wrong);
    CHECK(n.kind == NATIVE_BOXED && n.u.box == read(2));
    globalContext->data[9] = n.u.box;
    gcollect(0);
    CHECK(native_deref(ref()) == boxed());
    native_field_assign(base, 2, large_int, "field");
    CHECK(peek(2).kind == NATIVE_INTEGER);
    CHECK(native_deref(ref()) != boxed());
    native_assign(ref, -1, boxed, "field");
    CHECK(peek(2).kind == NATIVE_BOXED && read(2) == boxed());
    native_field_assign(base, 3, nil, "field");
    CHECK(peek(3).kind == NATIVE_BOXED && read(3) == NULL);

    /* A numeric value written to a nonnumeric field stays boxed. */
    native_field_assign(base, 4, large_int, "field");
    CHECK(peek(4).kind == NATIVE_BOXED);
    /* Heap pressure may force normal boxing, without losing the receiver. */
#ifndef LEDA_GC_BOEHM
    gcollect(0);
    globalContext->data[8] = native_field_instance(table, &layout,
        (NativeNumberExpr const[]){NULL});
    gcalloc((int)(memoryPointer - memoryBase) - 2);
    native_field_assign(base, 2, large_int, "field");
    CHECK(peek(2).kind == NATIVE_BOXED);
    CHECK(native_number_as_int(peek(2)) == INTPTR_MIN);
#endif
    /* Ordinary objects never acquire a sidecar retroactively. */
    globalContext->data[8] = native_instance(table, 4, (NativeExpr const[]){NULL});
    native_field_assign(base, 2, large_int, "field");
    CHECK(peek(2).kind == NATIVE_BOXED);
    failed = 0;
    puts("Native field runtime payload and materialization: PASS");
    return NULL;
}
static const NativeCode entry = {test};
int main(void)
{
    native_init(512, 512, 12);
    for (int i = 1; i <= 5; ++i) native_class(i, 5);
    native_class(11, 5);
    native_builtins(1, 2, 3, 4, 5, 6, 7);
    native_start(&entry);
    return failed;
}
