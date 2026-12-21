/* Exercise the parser-free runtime directly: generated-code checks alone
 * cannot prove that a numeric array element actually remained unboxed. */
#include "native_runtime.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "numeric array storage check failed at line %d\n", __LINE__); \
    return NULL; \
} } while (0)

static int failed = 1;
static Value* base(void) { return globalContext->data[8]; }
static Value* size(void) { return native_int(4); }
static Value* big_size(void) { return native_int(64); }
static NativeNumber boxed_index(void) { return native_fast_boxed(native_int(32)); }
static Value* zero(void) { return native_int(0); }
static Value* one(void) { return native_int(1); }
static Value* two(void) { return native_int(2); }
static NativeNumber scalar_two(void) {
    NativeNumber n = {NATIVE_INTEGER, {.i = 2}};
    return n;
}
static NativeNumber collecting_value(void) {
    gcollect(0);
    return native_number_real(7.5);
}
static NativeNumber large_int(void) { return native_number_int(INTPTR_MIN); }
static NativeNumber fraction(void) { return native_number_real(1.25); }
static NativeNumber nil_value(void) { return native_number_boxed(NULL); }
static NativeNumber negative_zero(void)
{
    return native_number_real_bits((LedaUInt)1 << (LEDA_WORD_BYTES * 8 - 1));
}
static NativeNumber peek(NativeExpr index)
{
    return native_vector_peek(base, index, NATIVE_BOXED, 0, NULL);
}
static Value* read(NativeExpr index)
{
    return native_special(16, (NativeExpr const[]){base,index,NULL});
}
static Value* no_op(void) { return NULL; }
static const NativeCode wrong = {no_op};

static Value* test(void)
{
    globalContext->data[8] = native_vector_allocate(size,
        (NativeNumberExpr const[]){large_int,fraction,NULL});
    NativeNumber n = peek(zero);
    CHECK(n.kind == NATIVE_INTEGER && n.u.i == INTPTR_MIN);
    n = peek(one);
    CHECK(n.kind == NATIVE_REAL && n.u.r == (LedaReal)1.25);
    n = peek(two);
    CHECK(n.kind == NATIVE_BOXED && n.u.box == NULL);

    native_vector_put_number(base, scalar_two, collecting_value);
    n = native_vector_peek_number(base, scalar_two, NATIVE_BOXED, 0, NULL);
    CHECK(n.kind == NATIVE_REAL && n.u.r == (LedaReal)7.5);
    globalContext->data[11] = native_vector_get_number(base, scalar_two);
    gcollect(0);
    CHECK(native_vector_get_number(base, scalar_two) == globalContext->data[11]);
    CHECK(read(two) == globalContext->data[11]);

    /* A real with the sign bit alone is copied bit for bit through GC. */
    native_vector_put(base, two, negative_zero);
    gcollect(0);
    n = peek(zero);
    CHECK(n.kind == NATIVE_INTEGER && n.u.i == INTPTR_MIN);
    n = peek(two);
    CHECK(n.kind == NATIVE_REAL);
    LedaUInt bits;
    memcpy(&bits, &n.u.r, sizeof(bits));
    CHECK(bits == ((LedaUInt)1 << (LEDA_WORD_BYTES * 8 - 1)));

    /* A failed receiver method guard must box the original slot, not a
     * temporary copy of its payload. The identity survives relocation. */
    n = native_vector_peek(base, zero, NATIVE_INTEGER, 5, &wrong);
    CHECK(n.kind == NATIVE_BOXED && n.u.box == read(zero));
    globalContext->data[9] = n.u.box;
    gcollect(0);
    CHECK(read(zero) == globalContext->data[9]);
    CHECK(peek(zero).kind == NATIVE_BOXED);
    globalContext->data[10] = read(one);
    CHECK(read(one) == globalContext->data[10]);
    gcollect(0);
    CHECK(read(one) == globalContext->data[10]);

    /* Overwrite a materialized value without changing the existing alias. */
    native_vector_put(base, zero, large_int);
    CHECK(peek(zero).kind == NATIVE_INTEGER);
    CHECK(read(zero) != globalContext->data[9]);
    CHECK(native_number_as_int(native_number_boxed(globalContext->data[9])) == INTPTR_MIN);
    native_vector_put(base, two, nil_value);
    CHECK(peek(two).kind == NATIVE_BOXED && peek(two).u.box == NULL);

    /* Do not collect just to allocate a sidecar when the heap is crowded:
     * allow the usual scalar boxing path to collect and keep the result. */
#ifndef LEDA_GC_BOEHM
    gcollect(0);
    globalContext->data[8] = native_vector_allocate(size, (NativeNumberExpr const[]){NULL});
    gcalloc((int)(memoryPointer - memoryBase) - 2);
    native_vector_put(base, zero, large_int);
    CHECK(peek(zero).kind == NATIVE_BOXED);
    CHECK(native_number_as_int(peek(zero)) == INTPTR_MIN);
#endif

    /* A noncached boxed index may move during RHS evaluation. */
    gcollect(0);
    globalContext->data[8] = native_vector_allocate(big_size, (NativeNumberExpr const[]){NULL});
    native_vector_put_number(base, boxed_index, collecting_value);
    n = native_vector_peek_number(base, boxed_index, NATIVE_BOXED, 0, NULL);
    CHECK(native_number_as_real(n) == (LedaReal)7.5);

    /* A regular primitive allocation must keep the original boxed layout. */
    globalContext->data[8] = native_special(15, (NativeExpr const[]){size,NULL});
    native_vector_put(base, zero, large_int);
    CHECK(peek(zero).kind == NATIVE_BOXED);
    CHECK(native_number_as_int(peek(zero)) == INTPTR_MIN);
    failed = 0;
    puts("Native array runtime payload and materialization: PASS");
    return NULL;
}
static const NativeCode entry = {test};

int main(void)
{
    native_init(512, 512, 12);
    for (int i = 1; i <= 5; ++i) native_class(i, 5);
    native_builtins(1, 2, 3, 4, 5, 6, 7);
    native_start(&entry);
    return failed;
}
