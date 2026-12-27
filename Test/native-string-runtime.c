/* Direct parser-free checks of the shared string primitives and GC-owned text. */
#include <stdio.h>
#include <string.h>
#include "native_runtime.h"

static const char* mode;
static LedaInt number;
static int failed = 1;

static Value* integerArg(void) { return native_int(number); }
static Value* characterArg(void) { return native_character(8, number); }
static Value* stringArg(void) { return native_string("abc"); }
static Value* savedArg(void) { return rootStack[0]; }
static Value* emptyArg(void) { return native_string(""); }
static Value* collectArg(void) { gcollect(0); return rootStack[0]; }
static Value* zeroArg(void) { return native_int(0); }
static Value* lengthArg(void) { gcollect(0); return native_int(3); }
static Value* nilArg(void) { return NULL; }
static NativeExpr const integerArgs[] = {integerArg, NULL};
static NativeExpr const characterArgs[] = {characterArg, NULL};
static NativeExpr const leftNil[] = {nilArg, stringArg, NULL};
static NativeExpr const rightNil[] = {stringArg, nilArg, NULL};
static NativeExpr const nilArgs[] = {nilArg, NULL};
static NativeExpr const noArgs[] = {NULL};
static NativeExpr const concatArgs[] = {savedArg, collectArg, NULL};
#ifndef LEDA_GC_BOEHM
static NativeExpr const sameArgs[] = {savedArg, savedArg, NULL};
static void fillHeap(void)
{
    size_t words = (size_t)(memoryPointer - memoryBase);
    if (words >= 2) gcalloc((int)(words - 2));
}
#endif
static NativeExpr const emptyConcatArgs[] = {emptyArg, emptyArg, NULL};
static NativeExpr const substringArgs[] = {savedArg, zeroArg, lengthArg, NULL};
static NativeExpr const stressSubstringArgs[] = {savedArg, zeroArg, integerArg, NULL};

static const char* text(Value* value) { return (const char*)&value->data[2]; }
static Value* numberTextArg(void) { return native_special(9, integerArgs); }
static NativeExpr const varyingConcatArgs[] = {savedArg, numberTextArg, NULL};

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "string check: %s\n", #c); return NULL; } } while (0)

static Value* test(void)
{
    if (mode)
    {
        if (!strcmp(mode, "zero")) native_special(34, characterArgs);
        else if (!strcmp(mode, "compare-left")) native_special(1, leftNil);
        else if (!strcmp(mode, "compare-right")) native_special(1, rightNil);
        else if (!strcmp(mode, "concat-left")) native_special(3, leftNil);
        else if (!strcmp(mode, "concat-right")) native_special(3, rightNil);
        else if (!strcmp(mode, "print")) native_special(2, nilArgs);
        else if (!strcmp(mode, "input")) native_special(21, noArgs);
        fprintf(stderr, "unexpected return from string primitive: %s\n", mode);
        return NULL;
    }

    number = 42;
    gc_push_root(native_special(9, integerArgs));
    CHECK(!strcmp(text(rootStack[0]), "42"));
    for (number = 1000; number < 5000; ++number)
    {
        char expected[32];
        snprintf(expected, sizeof(expected), "%" PRIdPTR, number);
        CHECK(!strcmp(text(native_special(9, integerArgs)), expected));
    }
    gcollect(0);
    CHECK(!strcmp(text(gc_pop_root()), "42"));

    /* A live value must survive allocation, relocation and explicit GC
       during argument evaluation. Exercise both word-aligned and odd sizes. */
    gc_push_root(native_string("abcdefghijklmnopqrstuvwxyz012345"));
    CHECK(!strcmp(text(native_special(3, concatArgs)),
        "abcdefghijklmnopqrstuvwxyz012345abcdefghijklmnopqrstuvwxyz012345"));
    CHECK(!strcmp(text(native_special(3, emptyConcatArgs)), ""));
    CHECK(!strcmp(text(native_special(20, substringArgs)), "abc"));

#ifndef LEDA_GC_BOEHM
    /* Force collection specifically in result allocation (all arguments
       are already live or cached, and no free words remain). */
    fillHeap();
    Value* before = rootStack[0];
    CHECK(!strcmp(text(native_special(3, sameArgs)),
        "abcdefghijklmnopqrstuvwxyz012345abcdefghijklmnopqrstuvwxyz012345"));
    CHECK(rootStack[0] != before);
    fillHeap();
    before = rootStack[0];
    number = 3;
    CHECK(!strcmp(text(native_special(20, stressSubstringArgs)), "abc"));
    CHECK(rootStack[0] != before);
#endif
    /* Distinct, short-lived concatenations and substrings on a 512-word
       heap: with the old malloc buffers this leaks megabytes under LSan. */
    for (int i = 0; i < 200000; ++i)
    {
        char expected[64];
        number = i;
        snprintf(expected, sizeof(expected), "abcdefghijklmnopqrstuvwxyz012345%d", i);
        CHECK(!strcmp(text(native_special(3, varyingConcatArgs)), expected));
        number = i % 33;
        Value* part = native_special(20, stressSubstringArgs);
        CHECK(strlen(text(part)) == (size_t)number);
        CHECK(!memcmp(text(part), text(rootStack[0]), (size_t)number));
    }
    gcollect(0);
    CHECK(!strcmp(text(gc_pop_root()), "abcdefghijklmnopqrstuvwxyz012345"));
    number = 255;
    const unsigned char* bytes = (const unsigned char*)text(native_special(34, characterArgs));
    CHECK(bytes[0] == 255 && bytes[1] == 0);
    CHECK(rootTop == 0);
    failed = 0;
    puts("Native string primitives and GC-owned text: PASS");
    return NULL;
}

static const NativeCode entry = {test};

int main(int argc, char** argv)
{
    if (argc > 1) mode = argv[1];
    native_init(512, 512, 10);
    for (int i = 1; i <= 5; ++i) native_class(i, 5);
    native_class(8, 5);
    native_builtins(1, 2, 3, 4, 5, 6, 7);
    native_start(&entry);
    return failed;
}
