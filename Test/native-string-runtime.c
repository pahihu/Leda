/* Direct parser-free checks of the shared string primitives and intern pool. */
#include <stdio.h>
#include <string.h>
#include "native_runtime.h"

static const char* mode;
static LedaInt number;
static int failed = 1;

static Value* integerArg(void) { return native_int(number); }
static Value* characterArg(void) { return native_character(8, number); }
static Value* stringArg(void) { return native_string("abc"); }
static Value* nilArg(void) { return NULL; }
static NativeExpr const integerArgs[] = {integerArg, NULL};
static NativeExpr const characterArgs[] = {characterArg, NULL};
static NativeExpr const leftNil[] = {nilArg, stringArg, NULL};
static NativeExpr const rightNil[] = {stringArg, nilArg, NULL};
static NativeExpr const nilArgs[] = {nilArg, NULL};
static NativeExpr const noArgs[] = {NULL};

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
    const char* saved = (const char*)native_special(9, integerArgs)->data[2];
    CHECK(!strcmp(saved, "42"));
    for (number = 1000; number < 5000; ++number)
    {
        char expected[32];
        snprintf(expected, sizeof(expected), "%" PRIdPTR, number);
        const char* value = (const char*)native_special(9, integerArgs)->data[2];
        CHECK(!strcmp(value, expected));
        CHECK((const char*)native_special(9, integerArgs)->data[2] == value);
    }
    gcollect(0);
    number = 42;
    CHECK(!strcmp(saved, "42"));
    CHECK((const char*)native_special(9, integerArgs)->data[2] == saved);
    number = 255;
    const unsigned char* text = (const unsigned char*)native_special(34, characterArgs)->data[2];
    CHECK(text[0] == 255 && text[1] == 0);
    CHECK(rootTop == 0);
    failed = 0;
    puts("Native string primitives and stable interned text: PASS");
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
