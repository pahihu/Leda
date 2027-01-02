/// Copyright 1993-2015 Timothy A. Budd
// -----------------------------------------------------------------------------
//  This file is part of
/// ---     Leda: Multiparadigm Programming Language
// -----------------------------------------------------------------------------
//
//  Leda is free software: you can redistribute it and/or modify it under the
//  terms of the MIT license, see file "COPYING" included in this distribution.
//
// -----------------------------------------------------------------------------
/// Title: Leda interpreter
///  Description:
//    revised to use new garbage collection algorithm
// -----------------------------------------------------------------------------

#include "lc.h"
#include "interp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <math.h>
#include "memory.h"
#include "db.h"
#include "json.h"
#include <inttypes.h>
#include <errno.h>
#include "net.h"
#ifdef LEDA_NATIVE_RUNTIME
#include "native_runtime.h"
#endif

// -----------------------------------------------------------------------------
///  Globals used within the interpreter
// -----------------------------------------------------------------------------

int displayFunctions = 0;
int displayStatements = 0;
int displayOperators = 0;

#ifdef LEDA_NATIVE_RUNTIME
/* Static (non-moving) builtin objects used by the generated C inline
 * scalar fast paths. Keep one canonical copy of each pointer. */
Value* native_integer_class;
Value* native_real_class;
Value* native_true_object;
Value* native_false_object;
#define integerClass native_integer_class
#define realClass native_real_class
#define trueObject native_true_object
#define falseObject native_false_object
#else
static struct ledaValue* integerClass;
static struct ledaValue* realClass;
static struct ledaValue* trueObject;
static struct ledaValue* falseObject;
#endif
static struct ledaValue* stringClass;
static struct ledaValue* trueClass;
static struct ledaValue* falseClass;

extern int      linenumber;
extern char*    fileName;

static int doingInitialization = 1;

// -----------------------------------------------------------------------------
///  Building initial table
// -----------------------------------------------------------------------------

#ifndef LEDA_NATIVE_RUNTIME
void buildClassTable(struct symbolRecord* sym)
{
    if (sym->styp != classDefSymbol)
    {
        yyerror("build table on non class def");
    }

    struct typeRecord* t = sym->u.c.typ;
    if (t->ttyp == qualifiedType)
    {
        t = t->u.q.baseType;
    }

    if (t->ttyp != classType)
    {
        yyerror("build table on non class type");
    }

    struct symbolTableRecord* csyms = t->u.c.symbols;
    if (csyms->ttype != classTable)
    {
        yyerror("build table on non class form");
    }

    struct ledaValue* theTable = staticAllocate(csyms->u.c.methodTableSize);
    if (displayOperators)
    {
        printf("class table for %s is %p\n", sym->name, theTable);
        printf("class type is %p\n", sym->u.c.typ);
    }

    for (struct list* p = csyms->u.c.methodTable; p; p = p->next)
    {
        struct symbolRecord* s = (struct symbolRecord*) p->value;
        switch(s->styp)
        {
            case functionSymbol:
                theTable->data[s->u.f.location] =
                    (struct ledaValue*) s->u.f.code;
                break;
            case sharedSymbol:
                /* Static references are installed at runtime startup,
                   not interpreted as code descriptors by the emitter. */
                break;
            default:
                yyerror("compiler error -- unknown value in class table");
        }
    }

    // All done now, fill in static table
    t->u.c.staticTable = theTable;
}


// -----------------------------------------------------------------------------
///  Evaluate expressions
// -----------------------------------------------------------------------------

char* specialFunctionNames[] =
{
    "Leda_object_equals",   // 0
    "Leda_string_compare",  // 1
    "Leda_string_print",    // 2
    "Leda_string_concat",   // 3
    "Leda_integer_equals",  // 4
    "Leda_integer_plus",    // 5
    "Leda_integer_minus",   // 6
    "Leda_integer_times",   // 7
    "Leda_integer_divide",  // 8
    "Leda_integer_asString",// 9
    "Leda_integer_less",    // 10
    "Leda_integer_or",      // 11
    "Leda_integer_and",     // 12
    "Leda_integer_not",     // 13
    "Leda_integer_asReal",  // 14
    "Leda_object_allocate", // 15
    "Leda_object_at",       // 16
    "Leda_object_atPut",    // 17
    "Leda_object_cast",     // 18
    "Leda_string_length",   // 19
    "Leda_string_substring",// 20
    "Leda_stdin_read",      // 21
    "Leda_object_defined",  // 22
    "Leda_real_asString",   // 23
    "Leda_real_plus",       // 24
    "Leda_real_minus",      // 25
    "Leda_real_times",      // 26
    "Leda_real_divide",     // 27
    "Leda_real_less",       // 28
    "Leda_real_asInteger",  // 29
    "Leda_real_equals",     // 30
    "",                    // 31: internal fixedArrayAllocate
    "",                    // 32: internal fixedArrayReference
    "Leda_character_asInteger",// 33
    "Leda_character_asString", // 34
    "Leda_character_step",     // 35
    "Leda_string_hash",        // 36
    "Leda_db_available", "Leda_db_open", "Leda_db_close", "Leda_db_error",
    "Leda_db_exec", "Leda_db_count", "Leda_db_cell", "Leda_db_release",
    "Leda_db_transaction",
    "Leda_json", "Leda_tcp_open", "Leda_tcp_accept", "Leda_tcp_port",
    "Leda_tcp_close", "Leda_tcp_send", "Leda_tcp_read", "Leda_tcp_error",
    "Leda_http_encode", "Leda_http_read", "Leda_http_part", "Leda_json_integer",
    0
};

#endif

/* Compiler tokens and source literals use an immutable, growable intern
   pool. Runtime string values own their bytes instead; temporary results
   must not extend the lifetime of the compiler pool. */
struct internedString
{
    struct internedString* next;
    size_t hash;
    char text[];
};

static struct internedString** stringBuckets;
static size_t stringBucketCount, stringCount;

static void growStringPool(void)
{
    if (stringBucketCount > SIZE_MAX / 2 / sizeof(*stringBuckets))
        yyerror("out of memory for strings");
    size_t count = stringBucketCount ? stringBucketCount * 2 : 256;
    struct internedString** buckets = calloc(count, sizeof(*buckets));
    if (!buckets) yyerror("out of memory for strings");
    for (size_t i = 0; i < stringBucketCount; ++i)
    {
        struct internedString* p = stringBuckets[i];
        while (p)
        {
            struct internedString* next = p->next;
            size_t slot = p->hash % count;
            p->next = buckets[slot];
            buckets[slot] = p;
            p = next;
        }
    }
    free(stringBuckets);
    stringBuckets = buckets;
    stringBucketCount = count;
}

char* newString(char* text)
{
    size_t hash = 5381, len = 0;
    for (; text[len]; ++len)
        hash = hash * 33 + (unsigned char)text[len];
    if (!stringBucketCount) growStringPool();
    size_t slot = hash % stringBucketCount;
    for (struct internedString* p = stringBuckets[slot]; p; p = p->next)
        if (p->hash == hash && !strcmp(p->text, text)) return p->text;

    if (stringCount >= stringBucketCount)
    {
        growStringPool();
        slot = hash % stringBucketCount;
    }
    if (len > SIZE_MAX - sizeof(struct internedString) - 1)
        yyerror("out of memory for strings");
    struct internedString* p = malloc(sizeof(*p) + len + 1);
    if (!p) yyerror("out of memory for strings");
    p->hash = hash;
    memcpy(p->text, text, len + 1);
    p->next = stringBuckets[slot];
    stringBuckets[slot] = p;
    ++stringCount;
    return p->text;
}

static void undefCheck(int x, struct ledaValue* arg, char* s)
{
    if (arg)    // If non-null, then ok
    {
        return;
    }

    if (displayOperators)
    {
        fprintf(stderr, "undef check number %d\n", x);
    }
    fprintf(stderr, "undefined value used, File %s Line %d",
    fileName, linenumber);
    if (s) fprintf(stderr,": %s\n", s);
    fprintf(stderr,"\n");

    exit(1);
}


static struct ledaValue* binaryValue(LedaInt i)
{
    // Used both for integers and for references
    struct ledaValue* result;
    if (doingInitialization)
    {
        result = staticAllocate(2);
    }
    else
    {
        result = gcalloc_binary(2);
    }
    result->size = 10; // 2 << 2 + 02
    memset(&result->data[2], 0, sizeof(result->data[2]));
    memcpy(&result->data[2], &i, sizeof(i));

    return result;
}


/* Class-table entries must never point into the moving heap directly.
   A static binary reference selects the hidden slot in globalContext,
   whose contents both collectors already trace. */
static void installSharedReference(struct ledaValue* table, int index, int storage)
{
    struct ledaValue* ref = binaryValue(storage);
    ref->data[0] = globalContext;
    table->data[index] = ref;
}

// Integers and reference offsets occupy the first bytes of a pointer slot.
static LedaInt integerValue(const struct ledaValue* d)
{
    LedaInt i;
    memcpy(&i, &d->data[2], sizeof(i));
    return i;
}

/* Each backing object holds exactly last+1 traced element slots. Nested
   fixed arrays are independently allocated; root each parent across all
   child allocations, including collection in a deeper dimension. */
static struct ledaValue* allocateFixedArray(const int* last, int dimensions)
{
    struct ledaValue* a = gcalloc(last[0]);
    if (dimensions > 1)
        for (LedaInt i = 0; i <= last[0]; ++i)
        {
            gc_push_root(a);
            struct ledaValue* child = allocateFixedArray(last + 1, dimensions - 1);
            a = gc_pop_root();
            a->data[i] = child;
        }
    return a;
}

// Integer arithmetic wraps at the native word width without signed C overflow.
static LedaInt wrappedInteger(LedaUInt bits)
{
    LedaInt value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

/* Keep checked arithmetic identical in both execution modes. */
static LedaInt integerDivide(LedaInt x, LedaInt y)
{
    if (!y) yyerror("integer division by zero");
    return x == INTPTR_MIN && y == -1 ? INTPTR_MIN : x / y;
}

static LedaInt realToInteger(LedaReal value)
{
    // INT_MAX rounds up in float/double, so the upper bound is exclusive.
    LedaReal limit = -(LedaReal)INTPTR_MIN;
    if (!(value >= -limit && value < limit))
        yyerror("real to integer conversion out of range");
    return (LedaInt)value;
}

// Keeping common integers in table reduces allocations,
// but depends upon fact that integers are not relocated
// during GC
#ifdef LEDA_NATIVE_RUNTIME
#define integerTable native_integer_table
Value* native_integer_table[20] =
#else
static struct ledaValue* integerTable[20] =
#endif
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

static struct ledaValue* newIntegerConstant(LedaInt i)
{
    // if common number, then just do it
    if ((i >= 0) && (i < 20) && integerTable[i])
    {
        return integerTable[i];
    }

    // otherwise we have to build the value
    struct ledaValue* result = binaryValue(i);
    result->data[0] = integerClass;
    result->data[1] = globalContext;

    return result;
}


/* Characters are byte-valued objects of their own class, not integer boxes.
   The class table and global context are static, so allocation cannot move them. */
static struct ledaValue* newCharacterConstant(struct ledaValue* cls, LedaInt value)
{
    struct ledaValue* result = binaryValue(value);
    result->data[0] = cls;
    result->data[1] = globalContext;
    return result;
}


// Real values occupy one word: single precision on 32-bit, double on 64-bit.
static struct ledaValue* newRealConstant(LedaReal r)
{
    struct ledaValue* result = gcalloc_binary(2);
    result->data[0] = realClass;
    result->data[1] = globalContext;
    memset(&result->data[2], 0, sizeof(result->data[2]));
    memcpy(&result->data[2], &r, sizeof(r));
    return result;
}


static LedaReal realValue(struct ledaValue* d)
{
    LedaReal r;
    memcpy(&r, &d->data[2], sizeof(r));
    return r;
}


/* Store the NUL-terminated text inline in the binary payload. Both
   collectors already support variable-sized binary objects; data[0] is
   the class edge, data[1] the static global context, and data[2..] bytes.
   Never retain an interior text pointer across an allocating call. */
static char* stringText(struct ledaValue* value)
{
    return (char*)&value->data[2];
}

static struct ledaValue* allocateString(size_t length)
{
    /* Include the terminating NUL, rounded up to pointer-sized words. */
    size_t words = length / sizeof(struct ledaValue*) + 1;
    if (words > (size_t)INT_MAX - 1 ||
        words > (size_t)(INTPTR_MAX >> 2) - 1 ||
        words > SIZE_MAX / sizeof(struct ledaValue*) - 3)
        yyerror("string too large");
    int slots = (int)words + 1;
    struct ledaValue* result;
    if (doingInitialization)
    {
        result = staticAllocate(slots);
        result->size |= 2;
    }
    else
        result = gcalloc_binary(slots);
    result->data[0] = stringClass;
    result->data[1] = globalContext;
    memset(stringText(result), 0, words * sizeof(struct ledaValue*));
    return result;
}

/* Source must be nonmoving storage (a compiler token, generated C literal
   or local C buffer). For managed operands use roots and reacquire text. */
static struct ledaValue* newStringConstant(const char* p)
{
    size_t length = strlen(p);
    struct ledaValue* result = allocateString(length);
    memcpy(stringText(result), p, length + 1);
    return result;
}

#ifdef LEDA_NATIVE_RUNTIME
static int native_vector_size(Value* v);
static Value* native_vector_read_slot(Value* v, int index);
static void native_vector_write_boxed(Value* v, int index, Value* value);
#define ARG_LIST NativeExpr const*
#define EVAL_ARG() ((*args)())
#define NEXT_ARG() (++args)
#define HAS_ARG() (*args != NULL)
#else
static struct ledaValue* evaluateStatement(struct statementRecord* s);
static struct ledaValue* evaluateExpression(struct expressionRecord* e);
#define ARG_LIST struct list*
#define EVAL_ARG() evaluateExpression((struct expressionRecord*) args->value)
#define NEXT_ARG() (args = args->next)
#define HAS_ARG() (args != NULL)
#endif

static struct ledaValue* evaluateSpecial
(
    int index,
    ARG_LIST args
)
{
    struct ledaValue* result = 0;
    struct ledaValue* a;
    struct ledaValue* b;
    LedaReal r1;

    switch(index) {
        case 0:     // object equality
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            if (a == b)
                result = trueObject;
            else
                result = falseObject;
            break;

        case 1:     // string compare
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            undefCheck(31, a, "string compare left");
            undefCheck(32, b, "string compare right");
            result = newIntegerConstant
            (
                strcmp(stringText(a), stringText(b))
            );
            break;

        case 2:     // string print
            result = EVAL_ARG();
            undefCheck(33, result, "string print");
            printf("%s", stringText(result));
            result = 0;
            break;

        case 3:     // string concat
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            undefCheck(34, a, "string concat left");
            undefCheck(35, b, "string concat right");
            {
                size_t left = strlen(stringText(a));
                size_t right = strlen(stringText(b));
                if (right > SIZE_MAX - left - 1)
                    yyerror("string too large");
                gc_push_root(a);
                gc_push_root(b);
                result = allocateString(left + right);
                b = gc_pop_root();
                a = gc_pop_root();
                memcpy(stringText(result), stringText(a), left);
                memcpy(stringText(result) + left, stringText(b), right + 1);
            }
            break;

        case 4:     // integer equals
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            if (integerValue(a) == integerValue(b))
            {
                result = trueObject;
            }
            else
            {
                result = falseObject;
            }
            break;

        case 5:     // integer add
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            result = newIntegerConstant
            (
                wrappedInteger((LedaUInt)integerValue(a) + (LedaUInt)integerValue(b))
            );
            break;

        case 6:     // integer minus
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            result = newIntegerConstant
            (
                wrappedInteger((LedaUInt)integerValue(a) - (LedaUInt)integerValue(b))
            );
            break;

        case 7:     // integer times
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            result = newIntegerConstant
            (
                wrappedInteger((LedaUInt)integerValue(a) * (LedaUInt)integerValue(b))
            );
            break;

        case 8:     // integer division
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            result = newIntegerConstant(integerDivide(integerValue(a), integerValue(b)));
            break;

        case 9:     // integer as string
            { char buffer[40];
                result = EVAL_ARG();
                snprintf(buffer, sizeof(buffer), "%" PRIdPTR, integerValue(result));
                result = newStringConstant(buffer);
            }
            break;

        case 10:    // integer less
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            if (integerValue(a) < integerValue(b))
            {
                result = trueObject;
            }
            else
            {
                result = falseObject;
            }
            break;

        case 11:    // integer or
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            result = newIntegerConstant
            (
                integerValue(a) | integerValue(b)
            );
            break;

        case 12:    // integer and
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            b = EVAL_ARG();
            a = gc_pop_root();
            result = newIntegerConstant
            (
                integerValue(a) & integerValue(b)
            );
            break;

        case 13:    // integer invert
            a = EVAL_ARG();
            result = newIntegerConstant(~ integerValue(a));
            break;

        case 14:        // integer as real
            a = EVAL_ARG();
            result = newRealConstant((LedaReal) integerValue(a));
            break;

        case 15:        // allocate new object
            a = EVAL_ARG();
            gc_push_root(a);
            NEXT_ARG();
            if (integerValue(a) < 0 || integerValue(a) > INT_MAX)
                yyerror("object size out of range");
            result = gcalloc((int)integerValue(a));
            a = gc_pop_root();
            // now fill in any argument values
            {
                int i = 0;
                while (HAS_ARG())
                {
                    if (i > (result->size >> 2))
                        yyerror("too many object initializer values");
                    gc_push_root(result);
                    a = EVAL_ARG();
                    result = gc_pop_root();
                    result->data[i++] = a;
                    NEXT_ARG();
                }
            }
            break;

        case 16:        // index at
            a = EVAL_ARG();
            gc_push_root(a);
            undefCheck(1, a, "subscript base");
            NEXT_ARG();
            b = EVAL_ARG();
            undefCheck(2, b, "subscript index");
            a = gc_pop_root();
#ifdef LEDA_NATIVE_RUNTIME
            if (integerValue(b) < 0 || integerValue(b) > native_vector_size(a))
                yyerror("object subscript out of range");
            result = native_vector_read_slot(a, (int)integerValue(b));
#else
            if (integerValue(b) < 0 || integerValue(b) > (a->size >> 2))
                yyerror("object subscript out of range");
            result = a->data[integerValue(b)];
#endif
            break;

        case 17:    // index at put (evaluate base exactly once)
            a = EVAL_ARG();
            gc_push_root(a);
            undefCheck(3, a, "subscript base");
            NEXT_ARG();
            b = EVAL_ARG();
            undefCheck(4, b, "subscript index");
            gc_push_root(b);
            {
                struct ledaValue* c;
                NEXT_ARG();
                c = EVAL_ARG();
                b = gc_pop_root();
                a = gc_pop_root();
#ifdef LEDA_NATIVE_RUNTIME
                if (integerValue(b) < 0 || integerValue(b) > native_vector_size(a))
                    yyerror("object subscript out of range");
                native_vector_write_boxed(a, (int)integerValue(b), c);
#else
                if (integerValue(b) < 0 || integerValue(b) > (a->size >> 2))
                    yyerror("object subscript out of range");
                a->data[integerValue(b)] = c;
#endif
            }
            result = 0;
            break;

        case 18:    // just evaluate value
            result = EVAL_ARG();
            break;

        case 19:    // string length
            a = EVAL_ARG();
            undefCheck(5, a, "string length");
            {
                size_t len = strlen(stringText(a));
                if (len > (size_t)INTPTR_MAX) yyerror("string length out of range");
                result = newIntegerConstant((LedaInt)len);
            }
            break;

        case 20:    // string substring
            a = EVAL_ARG();
            gc_push_root(a);
            undefCheck(6, a, "substring base");
            NEXT_ARG();
            b = EVAL_ARG();
            gc_push_root(b);
            undefCheck(7, b, "substring start");
            {
                NEXT_ARG();
                struct ledaValue* c = EVAL_ARG();
                undefCheck(8, c, "substring length");
                LedaInt count = integerValue(c);
                b = gc_pop_root();
                a = gc_pop_root();
                LedaInt start = integerValue(b);
                size_t len = strlen(stringText(a));
                if (start < 0 || count < 0 || (LedaUInt)start > len ||
                    (LedaUInt)count > len - (size_t)start)
                    yyerror("substring out of range");
                gc_push_root(a);
                result = allocateString((size_t)count);
                a = gc_pop_root();
                memcpy(stringText(result), stringText(a) + start, (size_t)count);
                stringText(result)[count] = '\0';
            }
            break;

        case 21:    // stdin read
            {
                /* Preserve fgets' newline and 255-byte chunk semantics,
                   but count input bytes explicitly so NUL cannot hide data. */
                char buffer[256];
                size_t n = 0;
                while (n < sizeof(buffer) - 1)
                {
                    int c = fgetc(stdin);
                    if (c == EOF)
                    {
                        if (ferror(stdin)) yyerror("error reading input");
                        break;
                    }
                    if (!c) yyerror("NUL byte in input");
                    buffer[n++] = (char)c;
                    if (c == '\n') break;
                }
                buffer[n] = '\0';
                result = n ? newStringConstant(buffer) : 0;
            }
            break;

        case 22:    // is defined
            a = EVAL_ARG();
            if (a)
                result = trueObject;
            else
                result = falseObject;
            break;


        case 23:    // real as string
            {
                char buffer[40];
                result = EVAL_ARG();
                // Retain the historical six significant digits on 32-bit.
                // On 64-bit, increase precision until the value round-trips.
                LedaReal value = realValue(result);
                int precision = 6;
                do {
                    snprintf(buffer, sizeof(buffer), "%.*g", precision, (double)value);
                } while (LEDA_WORD_BYTES == 8 && isfinite(value) &&
                         LEDA_REAL_PARSE(buffer, NULL) != value && ++precision <= 17);
                result = newStringConstant(buffer);
            }
            break;

        case 24:    // real addition
            a = EVAL_ARG();
            r1 = realValue(a);
            NEXT_ARG();
            b = EVAL_ARG();
            result = newRealConstant(r1 + realValue(b));
            break;

        case 25:    // real subtraction
            a = EVAL_ARG();
            r1 = realValue(a);
            NEXT_ARG();
            b = EVAL_ARG();
            result = newRealConstant(r1 - realValue(b));
            break;

        case 26:    // real multiplication
            a = EVAL_ARG();
            r1 = realValue(a);
            NEXT_ARG();
            b = EVAL_ARG();
            result = newRealConstant(r1 * realValue(b));
            break;


        case 27:    // real division
            a = EVAL_ARG();
            r1 = realValue(a);
            NEXT_ARG();
            b = EVAL_ARG();
            result = newRealConstant(r1 / realValue(b));
            break;

        case 28:    // real comparison
            a = EVAL_ARG();
            r1 = realValue(a);
            NEXT_ARG();
            b = EVAL_ARG();
            if (r1 < realValue(b))
            {
                result = trueObject;
            }
            else
            {
                result = falseObject;
            }
            break;

        case 29:    // real as integer
            a = EVAL_ARG();
            result = newIntegerConstant(realToInteger(realValue(a)));
            break;

        case 30:    // real equality
            a = EVAL_ARG();
            r1 = realValue(a);
            NEXT_ARG();
            b = EVAL_ARG();
            if (r1 == realValue(b))
            {
                result = trueObject;
            }
            else
            {
                result = falseObject;
            }
            break;

        case characterAsInteger:
            a = EVAL_ARG();
            undefCheck(1, a, "character");
            result = newIntegerConstant(integerValue(a));
            break;

        case characterAsString:
            a = EVAL_ARG();
            undefCheck(1, a, "character");
            {
                unsigned char c = (unsigned char)integerValue(a);
                if (!c) yyerror("cannot convert NUL character to string");
                char buffer[2] = {(char)c, 0};
                result = newStringConstant(buffer);
            }
            break;

        case characterStep:
            a = EVAL_ARG();
            undefCheck(1, a, "character");
            {
                struct ledaValue* cls = a->data[0];
                LedaUInt value = (LedaUInt)integerValue(a);
                NEXT_ARG();
                b = EVAL_ARG();
                undefCheck(2, b, "character step");
                result = newCharacterConstant(cls,
                    (LedaInt)((value + (LedaUInt)integerValue(b)) & 255));
            }
            break;

        case stringHash:
            a = EVAL_ARG();
            undefCheck(1, a, "string hash");
            {
                /* Hash bytes, not object identity. Unsigned arithmetic
                   has well-defined native-word wraparound. */
                const unsigned char* p = (const unsigned char*)stringText(a);
                LedaUInt hash = 0;
                while (*p) hash = hash * 31 + *p++;
                result = newIntegerConstant(wrappedInteger(hash));
            }
            break;

        case dbAvailable:
            result = leda_db_available() ? trueObject : falseObject;
            break;
        case dbOpen:
        case dbCount:
            a = EVAL_ARG(); gc_push_root(a); NEXT_ARG();
            b = EVAL_ARG(); a = gc_pop_root();
            undefCheck(1, a, "database argument");
            undefCheck(2, b, "database argument");
            result = newIntegerConstant(index == dbOpen ?
                leda_db_open(stringText(a), stringText(b)) :
                leda_db_count(integerValue(a), integerValue(b)));
            break;
        case dbClose:
        case dbRelease:
        case dbError:
        case dbTransaction:
            a = EVAL_ARG(); undefCheck(1, a, "database handle");
            if (index == dbError)
                result = newStringConstant(leda_db_error(integerValue(a)));
            else if (index == dbTransaction) result = newIntegerConstant(leda_db_transaction(integerValue(a)));
            else result = (index == dbClose ? leda_db_close(integerValue(a)) :
                leda_db_release(integerValue(a))) ? trueObject : falseObject;
            break;
        case dbExec:
        case dbCell:
            {
                struct ledaValue *c;
                a = EVAL_ARG(); gc_push_root(a); NEXT_ARG();
                b = EVAL_ARG(); gc_push_root(b); NEXT_ARG();
                c = EVAL_ARG(); b = gc_pop_root(); a = gc_pop_root();
                undefCheck(1, a, "database handle");
                undefCheck(2, b, "database argument");
                undefCheck(3, c, "database argument");
                if (index == dbExec)
                    result = newIntegerConstant(leda_db_exec(integerValue(a),
                        stringText(b), stringText(c)));
                else {
                    const char *s = leda_db_cell(integerValue(a), integerValue(b), integerValue(c));
                    if (s) result = newStringConstant(s);
                }
            }
            break;

        case jsonIntegerValue:
            a = EVAL_ARG();
            if (a) {
                const char *p = stringText(a);
                char *end;
                intmax_t n;
                errno = 0;
                n = strtoimax(p, &end, 10);
                if (p != end && !*end && !errno && n >= INTPTR_MIN && n <= INTPTR_MAX)
                    result = newIntegerConstant((LedaInt)n);
            }
            break;
        case jsonOp:
        case httpEncode:
        case tcpOpen:
            {
                struct ledaValue *c;
                char *s = NULL;
                a = EVAL_ARG(); gc_push_root(a); NEXT_ARG();
                b = EVAL_ARG(); gc_push_root(b); NEXT_ARG();
                c = EVAL_ARG(); b = gc_pop_root(); a = gc_pop_root();
                if (!a || !b || !c) {
                    if (index == tcpOpen) result = newIntegerConstant(0);
                    break;
                }
                if (index == tcpOpen)
                    result = newIntegerConstant(leda_tcp_open(stringText(a),
                        integerValue(b), c == trueObject));
                else {
                    s = index == jsonOp ? leda_json(stringText(a), stringText(b), stringText(c)) :
                        leda_http_encode(stringText(a), stringText(b), stringText(c));
                    if (s) { result = newStringConstant(s); free(s); }
                }
            }
            break;
        case tcpAccept:
        case tcpPort:
        case tcpClose:
            a = EVAL_ARG();
            if (index == tcpClose)
                result = a && leda_tcp_close(integerValue(a)) ? trueObject : falseObject;
            else result = newIntegerConstant(!a ? 0 : index == tcpAccept ?
                leda_tcp_accept(integerValue(a)) : leda_tcp_port(integerValue(a)));
            break;
        case tcpError:
            result = newStringConstant(leda_tcp_error());
            break;
        case tcpSend:
        case tcpRead:
        case httpRead:
        case httpPart:
            {
                char *s = NULL;
                a = EVAL_ARG(); gc_push_root(a); NEXT_ARG();
                b = EVAL_ARG(); a = gc_pop_root();
                if (index == tcpSend) {
                    result = a && b && leda_tcp_send(integerValue(a),stringText(b)) ?
                        trueObject : falseObject;
                } else if (a && b) {
                    if (index == tcpRead) s = leda_tcp_read(integerValue(a),integerValue(b));
                    else if (index == httpRead) s = leda_http_read(integerValue(a),integerValue(b));
                    else s = leda_http_part(stringText(a),stringText(b));
                    if (s) { result = newStringConstant(s); free(s); }
                }
            }
            break;

        case fixedArrayAllocate:
            {
                int sizes[64], dimensions = 0;
                while (HAS_ARG())
                {
                    if (dimensions == 64) yyerror("too many array dimensions");
                    a = EVAL_ARG();
                    undefCheck(1, a, "array size");
                    LedaInt n = integerValue(a);
                    if (n < 0 || n > INT_MAX || n > (INTPTR_MAX >> 2))
                        yyerror("array bounds too large");
                    sizes[dimensions++] = (int)n;
                    NEXT_ARG();
                }
                if (!dimensions) yyerror("missing array dimensions");
                result = allocateFixedArray(sizes, dimensions);
            }
            break;

        case fixedArrayReference:
            {
                a = EVAL_ARG();
                undefCheck(1, a, "array base");
                gc_push_root(a);
                NEXT_ARG();
                b = EVAL_ARG();
                undefCheck(2, b, "array index");
                if (!(b->size & 2) || b->data[0] != integerClass)
                    yyerror("array index must be an integer value");
                LedaInt k = integerValue(b);
                NEXT_ARG();
                b = EVAL_ARG();
                LedaInt lower = integerValue(b);
                a = gc_pop_root();
                /* Unsigned subtraction avoids overflow across signed bounds. */
                LedaUInt slot = (LedaUInt)k - (LedaUInt)lower;
#ifdef LEDA_NATIVE_RUNTIME
                int last = native_vector_size(a);
#else
                int last = (int)(a->size >> 2);
#endif
                if (k < lower || slot > (LedaUInt)last)
                    yyerror("array subscript out of range");
                gc_push_root(a);
                result = binaryValue((LedaInt)slot);
                result->data[0] = gc_pop_root();
            }
            break;

        default:
            printf("unimplemented special %d\n", index);
            exit(1);
            break;
    }

    return result;
}


#ifndef LEDA_NATIVE_RUNTIME
static struct ledaValue* evaluateExpression
(
    struct expressionRecord* e
)
{
    register struct ledaValue* result;
    register struct ledaValue* arg;

    if (e == 0)
    {
        yyerror("internal run-time error: null expression");
    }

    switch(e->operator)
    {

        case getCurrentContext:
            if (displayOperators)
            {
                printf("getCurrentContext yields %p\n", currentContext);
            }
            return currentContext;
            break;

        case getOffset:
            if (e->u.o.base->operator == getCurrentContext)
            {
                arg = currentContext;
            }
            else
            {
                arg = evaluateExpression(e->u.o.base);
                undefCheck(9, arg, e->u.o.symbol);
            }
            result = arg->data[e->u.o.location];
            if (displayOperators)
            {
                printf
                (
                    "getOffset %d from %p yields %p\n",
                    e->u.o.location, arg, result
                );
            }
            break;

        case getGlobalOffset:
            if (displayOperators)
            {
                printf("get global offset %d\n", e->u.o.location);
            }
            result = globalContext->data[e->u.o.location];
            break;

        case makeReference:
            arg = evaluateExpression(e->u.o.base);
            undefCheck(10, arg, e->u.a.symbol);
            gc_push_root(arg);
            result = binaryValue(e->u.o.location);
            arg = gc_pop_root();
            result->data[0] = arg;
            break;

        case assignment:
            if (e->u.a.left->operator == makeReference)
            {
                if
                (
                    e->u.a.left->u.o.base->operator == getCurrentContext
                )
                {
                    arg = currentContext;
                }
                else
                {
                    arg = evaluateExpression(e->u.a.left->u.o.base);
                    undefCheck(11, arg,
                    e->u.a.left->u.a.symbol);
                }
                gc_push_root(arg);
                result = evaluateExpression(e->u.a.right);
                arg = gc_pop_root();
                arg->data[e->u.a.left->u.o.location] = result;
            }
            else
            {
                arg = evaluateExpression(e->u.a.left);
                gc_push_root(arg);
                result = evaluateExpression(e->u.a.right);
                arg = gc_pop_root();
                arg->data[0]->data[integerValue(arg)] = result;
            }
            if (displayOperators)
            {
                printf("assignment gets %p\n", result);
            }
            result = 0;
            break;


        case makeMethodContext:
            // get the context
            arg = evaluateExpression(e->u.o.base);
            gc_push_root(arg);
            result = gcalloc(3);
            arg = gc_pop_root();
            undefCheck(12, arg, e->u.o.symbol);
            undefCheck(13, arg->data[0], "method table");
            if (displayOperators)
            {
                printf
                (
                    "make method %d context %p code\n",
                    e->u.o.location, arg
                    //(arg->data[0])[e->u.o.location]
                );
                printf("method table %p\n", arg->data[0]);
            }
            result->data[1] = arg;
            result->data[2] = (arg->data[0])->data[e->u.o.location];
            break;

        case makeClosure:
            result = gcalloc(2);
            if (e->u.l.context->operator == getCurrentContext)
            {
                arg = currentContext;
            }
            else
            {
                gc_push_root(result);
                arg = evaluateExpression(e->u.l.context);
                result = gc_pop_root();
                undefCheck(14, arg, "<context>");
            }
            if (displayOperators)
            {
                printf
                (
                    "make closure %p, context = %p code = %p\n",
                    result, arg, e->u.l.code
                );
            }
            result->data[1] = arg;
            result->data[2] = (struct ledaValue*) e->u.l.code;
            break;

        case doFunctionCall:
            {
                struct ledaValue* code;
                struct ledaValue* context;
                struct ledaValue* newContext;

                char* functionName = e->u.f.symbol;
                if (displayOperators)
                {
                    printf("beginning function call operator\n");
                }

                if (functionName == 0)
                {
                    functionName = " ? ";
                }

                if (e->u.f.fun->operator == makeClosure)
                {
                    if (e->u.f.fun->u.l.context->operator == getCurrentContext)
                    {
                        context = currentContext;
                    }
                    else
                    {
                        context = evaluateExpression(e->u.f.fun->u.l.context);
                        undefCheck(15, context,"context");
                    }
                    code = (struct ledaValue*)e->u.f.fun->u.l.code;
                }
                else if (e->u.f.fun->operator == makeMethodContext)
                {
                    context = evaluateExpression(e->u.f.fun->u.o.base);
                    undefCheck(16, context,"context");
                    undefCheck(17, context->data[0],"method table");
                    code = (context->data[0])->data
                    [e->u.f.fun->u.o.location];
                }
                else
                {
                    arg = evaluateExpression(e->u.f.fun);
                    undefCheck(18, arg, e->u.f.symbol);
                    context = arg->data[1];
                    code = arg->data[2];
                }

                // create the activation record
                struct list* p = e->u.f.args;

                gc_push_root(context);
                newContext = gcalloc(length(p) + 4);
                context = gc_pop_root();
                if (displayOperators)
                {
                    printf
                    (
                        "do function call (%p) fun context %p, "
                        "new context %p args:\n",
                        currentContext, context, newContext
                    );
                }
                newContext->data[1] = context;
                newContext->data[2] = currentContext;
                for (int i=4 ; p ; i++,p = p->next)
                {
                    // tricky gc insurance
                    gc_push_root(newContext);
                    arg = evaluateExpression
                    (
                        (struct expressionRecord*) p->value
                    );
                    newContext = gc_pop_root();
                    newContext->data[i] = arg;
                    if (displayOperators)
                    {
                        printf
                        (
                            "argument %d in %p is %p\n",
                            i, newContext, newContext->data[i]
                        );
                    }
                }
                if (displayFunctions)
                {
                    printf
                    (
                        "do function (%p) call %s(%p), now do call\n",
                        currentContext, functionName, code
                    );
                }
                currentContext = newContext;
                result = evaluateStatement((struct statementRecord*) code);
                currentContext = currentContext->data[2];
                if (displayFunctions)
                {
                    printf("return from function %s(%p)\n",
                    functionName, code);
                }
            }
            break;

        case evalThunk:
            // get the context
            arg = evaluateExpression(e->u.o.base);
            undefCheck(19, arg, "thunk");
            if (displayOperators)
            {
                printf("evaluate thunk\n");
            }

            // then evaluate the statement
            gc_push_root(currentContext);
            currentContext = arg->data[1];
            result = evaluateStatement((struct statementRecord*) arg->data[2]);
            currentContext = gc_pop_root();
            break;

        case evalReference:
            arg = evaluateExpression(e->u.o.base);
            if (displayOperators)
            {
                printf("evaluate reference\n");
            }
            result = arg->data[0]->data[integerValue(arg)];
            break;

        case genIntegerConstant:
            result = newIntegerConstant(e->u.i.value);
            if (displayOperators)
            {
                printf("make integer constant %" PRIdPTR "\n", e->u.i.value);
            }
            break;

        case genCharacterConstant:
            result = newCharacterConstant(e->resultType->u.c.staticTable, e->u.i.value);
            break;

        case genStringConstant:
            result = newStringConstant(e->u.s.value);
            if (displayOperators)
            {
                printf("make string constant %p %s\n", result, e->u.s.value);
            }
            break;

        case genRealConstant:
            result = newRealConstant(e->u.r.value);
            if (displayOperators)
            {
                printf("make real constant %g\n", e->u.r.value);
            }
            break;

        case doSpecialCall:
            if (displayOperators)
            {
                printf("do special operator %d\n", e->u.c.index);
            }
            result = evaluateSpecial(e->u.c.index, e->u.c.args);
            break;

        case buildInstance:
            arg = evaluateExpression(e->u.n.table);
            gc_push_root(arg);
            result = gcalloc(e->u.n.size);
            arg = gc_pop_root();
            undefCheck(20, arg, "build instance table");
            result->data[0] = arg;
            result->data[1] = globalContext;
            if (displayOperators)
            {
                printf
                (
                    "build an instance %p, size %d table %p\n",
                    result, e->u.n.size, result->data[0]
                );
            }
            {
                int max = e->u.n.size;
                struct list* p = e->u.n.args;
                int i = 2;
                for (; p; i++, p = p->next)
                {
                    // Tricky gc insurance
                    if (i > max)
                    {
                        yyerror("filling instance too big\n");
                    }
                    gc_push_root(result);
                    arg = evaluateExpression
                    (
                        (struct expressionRecord*)p->value
                    );
                    result = gc_pop_root();
                    result->data[i] = arg;
                    if (displayOperators)
                    {
                        printf
                        (
                            "in instance %p location %d is %p\n",
                            result, i, result->data[i]
                        );
                    }
                }
            }
            break;

        case commaOp:
            arg = evaluateExpression(e->u.a.left);
            // toss away arg
            result = evaluateExpression(e->u.a.right);
            break;

        case patternMatch:
            {
                struct ledaValue* b = evaluateExpression(e->u.p.base);
                undefCheck(30, b, "pattern base");
                gc_push_root(b);
                struct ledaValue* a = evaluateExpression(e->u.p.class);
                undefCheck(30, a, "pattern class");
                b = gc_pop_root();
                // get the class of the value
                arg = b->data[0];
                result = falseObject;
                while (1)
                {
                    if (a == arg)
                    {
                        result = trueObject;
                        struct list* p = e->u.p.args;
                        int i = 2;
                        while (p)
                        {
                            gc_push_root(a);
                            gc_push_root(b);
                            arg = evaluateExpression
                            (
                                (struct expressionRecord*) p->value
                            );
                            b = gc_pop_root();
                            a = gc_pop_root();
                            arg->data[0]->data[integerValue(arg)] =
                                b->data[i++];
                            p = p->next;
                        }
                        break;
                    }
                    if (arg == arg->data[4]) break;
                    arg = arg->data[4];
                }
            }
            break;

        default:
            printf("unimplemented expression type %d\n", e->operator);
            exit(1);
    }
    return result;
}


// -----------------------------------------------------------------------------
///  Evaluate statements
// -----------------------------------------------------------------------------

static struct ledaValue* evaluateStatement
(
    struct statementRecord* st
)
{
    register struct statementRecord* s = st;

    if (s == 0)
    {
        yyerror("internal run-time error: empty statement");
    }

    if (rootTop >= ROOTSTACKLIMIT)
    {
        yyerror("root stack overflow\n");
    }

    struct ledaValue* result;

    // Store debugging information in case it is needed
    while (s)
    {
        linenumber = s->lineNumber;
        fileName = s->fileName;

        // Then do the statement
        switch(s->statementType)
        {
            default:
                printf("statement type is %d", s->statementType);
                yyerror("unimplemented statement type");

            case makeLocalsStatement:
                if (s->u.k.size > 0)
                {
                    // Allocation can move currentContext. Reload it afterwards.
                    struct ledaValue* locals = gcalloc(s->u.k.size);
                    currentContext->data[3] = locals;
                }
                else
                {
                    currentContext->data[3] = 0;
                }
                if (displayOperators)
                {
                    printf
                    (
                        "Make locals %p size %d\n",
                        currentContext->data[3], s->u.k.size
                    );
                }
                s = s->next;
                break;

            case expressionStatement:
                if (displayStatements)
                {
                    printf
                    (
                        "File %s Line %d: expression statement\n",
                        s->fileName, s->lineNumber
                    );
                }
                result = evaluateExpression(s->u.r.e);
                // result should be empty
                if (result)
                {
                    yyerror
                    (
                        "internal run-time error: "
                        "expression statement is non-empty"
                    );
                }
                s = s->next;
                break;

            case returnStatement:
                if (displayOperators)
                {
                    printf
                    (
                        "File %s Line %d: (%p,%p) Starting return statement\n",
                        s->fileName, s->lineNumber,
                        currentContext, currentContext->data[2]
                    );
                }
                if (s->u.r.e)
                {
                    result = evaluateExpression(s->u.r.e);
                }
                else
                {
                    result = 0;
                }
                if (displayStatements)
                {
                    printf
                    (
                        "File %s Line %d: return statement, yields %p\n",
                        s->fileName, s->lineNumber, result
                    );
                }
                return result;

            case tailCall:
                {
                    struct ledaValue* code;
                    struct ledaValue* context;
                    struct ledaValue* newContext;

                    struct expressionRecord* e =  s->u.r.e;
                    char* functionName = e->u.f.symbol;

                    if (displayOperators)
                    {
                        printf("beginning function call operator\n");
                    }

                    if (functionName == 0)
                    {
                        functionName = " ? ";
                    }

                    if (e->u.f.fun->operator == makeClosure)
                    {
                        if
                        (
                            e->u.f.fun->u.l.context->operator
                         == getCurrentContext
                        )
                        {
                            context = currentContext;
                        }
                        else
                        {
                            context = evaluateExpression
                            (
                                e->u.f.fun->u.l.context
                            );
                            undefCheck(15, context,"context");
                        }
                        code = (struct ledaValue*)e->u.f.fun->u.l.code;
                    }
                    else if (e->u.f.fun->operator == makeMethodContext)
                    {
                        context = evaluateExpression(e->u.f.fun->u.o.base);
                        undefCheck(16, context,"context");
                        undefCheck(17, context->data[0],"method table");
                        code =
                            (context->data[0])->data[e->u.f.fun->u.o.location];
                    }
                    else
                    {
                        struct ledaValue* arg = evaluateExpression(e->u.f.fun);
                        undefCheck(18, arg, e->u.f.symbol);
                        context = arg->data[1];
                        code = arg->data[2];
                    }

                    // create the activation record
                    struct list* p = e->u.f.args;

                    gc_push_root(context);
                    newContext = gcalloc(length(p) + 4);
                    context = gc_pop_root();
                    if (displayOperators)
                    {
                        printf
                        (
                            "do tail call fun context %p, "
                            "new context %p args:\n",
                            context, newContext
                        );
                    }
                    newContext->data[1] = context;
                    newContext->data[2] = currentContext->data[2];
                    for (int i=4 ; p ; i++,p = p->next)
                    {
                        // tricky gc insurance
                        gc_push_root(newContext);
                        struct ledaValue* arg = evaluateExpression
                        (
                            (struct expressionRecord*)p->value
                        );
                        newContext = gc_pop_root();
                        newContext->data[i] = arg;
                        if (displayOperators)
                        {
                            printf
                            (
                                "argument %d in %p is %p\n",
                                i, newContext, newContext->data[i]
                            );
                        }
                    }
                    if (displayFunctions)
                    {
                        printf
                        (
                            "tail function call %s(%p), now do call\n",
                            functionName, code
                        );
                    }
                    currentContext = newContext;
                    s = (struct statementRecord*) code;
                }
                break;

            case conditionalStatement:
                if (displayStatements)
                {
                    printf
                    (
                        "File %s Line %d: conditional statement\n",
                        s->fileName, s->lineNumber
                    );
                }
                result = evaluateExpression(s->u.c.expr);
                if (result == trueObject)
                {
                    s = s->next;
                }
                else
                {
                    s = s->u.c.falsePart;
                }
                break;

            case nullStatement:
                s = s->next;
                break;
        };
    };

    return 0;
}


// Fix up the metaclass information on class objects
// can only be done once global variables have been defined

static void fixClassTable
(
    struct symbolRecord* sym,
    struct ledaValue* classClass
)
{
    struct typeRecord* t = checkClass(sym->u.c.typ);
    if (t == 0)
    {
        yyerror("trying to fix non-class??");
    }

    struct ledaValue* table = t->u.c.staticTable;
    if (table == 0)
    {
        if (strcmp(sym->name, "Leda_undefined") != 0)
        {
            printf("empty static table for class %s", sym->name);
        }
        return;
    }
    table->data[0] = classClass;
    table->data[1] = globalContext;
    table->data[2] = newStringConstant(printedName(sym->name));
    table->data[3] = newIntegerConstant(t->u.c.symbols->u.c.methodTableSize);
    struct typeRecord* pt = checkClass(t->u.c.parent);
    if (pt == 0)
    {
        yyserror("parent is not class type for table %s", sym->name);
    }
    table->data[4] = pt->u.c.staticTable;
    for (struct list* p = t->u.c.symbols->u.c.methodTable; p; p = p->next)
    {
        struct symbolRecord* member = (struct symbolRecord*)p->value;
        if (member->styp == sharedSymbol)
            installSharedReference(table, member->u.shared.location,
                                   member->u.shared.storageLocation);
    }
    if (table->data[4] == 0)
    {
        printf("parent types %d\n", t->u.c.parent->ttyp);
        yyserror("parent doesn't have table for class type %s",
        sym->name);
    }
}


void beginInterpreter
(
    struct symbolTableRecord* syms,
    struct statementRecord* firstStatement
)
{
    printf("parse ok, starting execution\n");

    globalContext = staticAllocate(syms->size);

    struct ledaValue* a;
    struct typeRecord* t;
    struct ledaValue* classClass = 0;

    // First find all the necessary global symbols
    for (struct list* p = syms->firstSymbol; p; p = p->next)
    {
        struct symbolRecord* s = (struct symbolRecord*) p->value;
        switch (s->styp)
        {
            case varSymbol:
                if (strcmp(s->name, "true") == 0)
                {
                    a = staticAllocate(1);
                    a->data[0] = trueClass;
                    a->data[1] = globalContext;
                    trueObject = a;
                }
                else if (strcmp(s->name, "false") == 0)
                {
                    a = staticAllocate(1);
                    a->data[0] = falseClass;
                    a->data[1] = globalContext;
                    falseObject = a;
                }
                else if (strcmp(s->name, "NIL") == 0)
                {
                    // NIL is simply zero
                    a = 0;
                }
                else {
                    // everything else is undefined
                    a = 0;
                }
                globalContext->data[s->u.v.location] = a;
                break;

            case classDefSymbol:
                t = checkClass(s->u.c.typ);
                if (t == 0)
                    yyserror("error in building table for %s",
                    s->name);
                a = t->u.c.staticTable;
                if ((a == 0) &&
                strcmp(s->name, "Leda_undefined") != 0)
                    printf("null static table for %s\n",
                    s->name);
                globalContext->data[s->u.c.location] = a;
                if (displayOperators)
                    printf("class %s is %p\n", s->name, a);
                if (strcmp(s->name, "integer") == 0)
                    integerClass = a;
                if (strcmp(s->name, "real") == 0)
                    realClass = a;
                if (strcmp(s->name, "string") == 0)
                    stringClass = a;
                if (strcmp(s->name, "True") == 0)
                    trueClass = a;
                if (strcmp(s->name, "False") == 0)
                    falseClass = a;
                if (strcmp(s->name, "Class") == 0)
                    classClass = a;
                break;

            case functionSymbol:
                globalContext->data[s->u.c.location] =
                (struct ledaValue*) s->u.f.code;
                break;

            case typeSymbol:
                // no need to do anything
                break;

            case constSymbol:
                // starts out undefined
                globalContext->data[s->u.s.location] = 0;
                break;

            default:
                yyserror
                (
                    "found unimplemented symbol %s "
                    "in construction of global context\n",
                    s->name
                );
        }
    }

    // Allocate a few of the more common numbers
    for (int i=0; i<20; i++)
    {
        integerTable[i] = newIntegerConstant(i);
    }

    // Finally fix up all the class definitions
    for (struct list* p = syms->firstSymbol; p; p = p->next)
    {
        struct symbolRecord* s = (struct symbolRecord*) p->value;
        if (s->styp == classDefSymbol)
        {
            fixClassTable(s, classClass);
        }
    }

    // now start execution
    doingInitialization = 0;
    currentContext = globalContext;
    a = evaluateStatement(firstStatement);

    printf("\nexecution ended normally\n");
    gc_report();
}


// -----------------------------------------------------------------------------

#endif // LEDA_NATIVE_RUNTIME

#ifdef LEDA_NATIVE_RUNTIME
/* The native runtime shares the boxed values and primitive operations above,
 * but contains no parser, expression tree or statement interpreter. Code slots
 * hold pointers to static descriptors, not casts of C function pointers. */
char* fileName = "<native>";
int linenumber;
/* Each invocation of the trampoline owns its pending transfer state.
 * Two reusable buffers allow evaluation of the next scalar argument list
 * while the previous list is still active. Boxed values live only in the
 * traced Leda frame; these buffers never retain a moving pointer. */
typedef struct {
    const NativeCode* boxed;
    NativeNumberCode numeric;
    NativeNumber* buffer[2];
    int capacity[2], active, next;
} NativeDispatch;
static NativeDispatch* dispatch;
int yyerror(char* message)
{
    fprintf(stderr, "%s:%d: %s\n", fileName, linenumber, message);
    exit(1);
}
void native_init(int statics, int heap, int globals)
{
    const char* trace = getenv("LEDA_GC_TRACE");
    displayOperators = trace && strcmp(trace, "1") == 0;
    gcinit(statics, heap);
    globalContext = staticAllocate(globals);
}
void native_class(int slot, int size)
{
    globalContext->data[slot] = staticAllocate(size);
}
void native_method(int slot, int index, const NativeCode* code)
{
    globalContext->data[slot]->data[index] = (Value*)code;
}
void native_shared(int slot, int index, int storage)
{
    installSharedReference(globalContext->data[slot], index, storage);
}
void native_builtins(int i, int r, int s, int tc, int fc, int t, int f)
{
    integerClass = globalContext->data[i];
    realClass = globalContext->data[r];
    stringClass = globalContext->data[s];
    trueClass = globalContext->data[tc];
    falseClass = globalContext->data[fc];
    trueObject = staticAllocate(1);
    trueObject->data[0] = trueClass;
    trueObject->data[1] = globalContext;
    globalContext->data[t] = trueObject;
    falseObject = staticAllocate(1);
    falseObject->data[0] = falseClass;
    falseObject->data[1] = globalContext;
    globalContext->data[f] = falseObject;
    for (int n = 0; n < 20; n++) integerTable[n] = newIntegerConstant(n);
}
void native_finish_class(int slot, int parent, int metaclass, const char* name)
{
    Value* table = globalContext->data[slot];
    table->data[0] = globalContext->data[metaclass];
    table->data[1] = globalContext;
    table->data[2] = newStringConstant(name);
    table->data[3] = newIntegerConstant((int)(table->size >> 2));
    table->data[4] = globalContext->data[parent];
}
void native_check_roots(void)
{
    if (rootTop >= ROOTSTACKLIMIT) yyerror("root stack overflow");
}
static void push(Value* v)
{
    gc_push_root(v);
}
static Value* pop(void) { return gc_pop_root(); }
static NativeNumber run_number(const NativeCode* boxed, NativeNumberCode numeric,
                               NativeNumber* params)
{
    NativeDispatch state = {0};
    state.active = -1;
    NativeDispatch* saved = dispatch;
    dispatch = &state;
    NativeNumber result;
    do {
        state.boxed = NULL;
        state.numeric = NULL;
        if (numeric) result = numeric(params);
        else {
            if (!boxed) yyerror("empty native function");
            result = native_number_boxed(boxed->run());
        }
        boxed = state.boxed;
        numeric = state.numeric;
        state.active = numeric ? state.next : -1;
        if (numeric) params = state.buffer[state.active];
    } while (boxed || numeric);
    dispatch = saved;
    if (state.buffer[0]) free(state.buffer[0]);
    if (state.buffer[1]) free(state.buffer[1]);
    return result;
}
static Value* run(const NativeCode* code)
{
    return native_box_number(run_number(code, NULL, NULL));
}
void native_start(const NativeCode* entry)
{
    doingInitialization = 0;
    currentContext = globalContext;
    printf("parse ok, starting execution\n");
    run(entry);
    printf("\nexecution ended normally\n");
    gc_report();
}
Value* native_int(LedaInt n) { return newIntegerConstant(n); }
Value* native_character(int slot, LedaInt n)
{ return newCharacterConstant(globalContext->data[slot], n); }
Value* native_real(LedaReal n) { return newRealConstant(n); }
Value* native_real_bits(LedaUInt bits)
{
    LedaReal value;
    memcpy(&value, &bits, sizeof(value));
    return newRealConstant(value);
}
NativeNumber native_number_boxed(Value* v)
{
    return native_fast_boxed(v);
}
NativeNumber native_number_int(LedaInt i)
{
    return native_fast_int(i);
}
NativeNumber native_number_real(LedaReal r)
{
    return native_fast_real(r);
}
NativeNumber native_number_real_bits(LedaUInt bits)
{
    return native_fast_real_bits(bits);
}
Value* native_box_number(NativeNumber n)
{
    if (n.kind == NATIVE_INTEGER) return newIntegerConstant(n.u.i);
    if (n.kind == NATIVE_REAL) return newRealConstant(n.u.r);
    return n.u.box;
}
/* Array backing objects retain their ordinary traced element slots. Two
 * private trailing slots identify the backing and hold an optional binary
 * payload vector: one native word per element followed by byte tags.
 * The existing collector traces boxed elements and relocates the binary
 * payload without treating its bits as pointers. The marker is static and
 * cannot be returned by a bounds-checked primitive. */
static Value vector_marker, field_marker;
/* Detect the private trailer once per access. Ordinary frames and
 * objects take the direct boxed path, without probing a second time for
 * a nonexistent payload. A return value of zero means the original
 * unextended layout (including all binary objects). */
static inline int shadow_trailer(Value* v)
{
    if (!v || (v->size & 2)) return 0;
    int size = (int)(v->size >> 2);
    if (size >= 2) {
        Value* marker = v->data[size];
        if (marker == &vector_marker) return 2;
        if (size >= 5 && marker == &field_marker) return 3;
    }
    return 0;
}
static int is_vector(Value* v) { return shadow_trailer(v) == 2; }
static int is_field_instance(Value* v) { return shadow_trailer(v) == 3; }
static int native_vector_size(Value* v)
{
    return (int)(v->size >> 2) - shadow_trailer(v);
}
/* Resolve a logical slot to a dense payload index and the trailer slot.
 * Only marked objects have hidden bounds or a scalar representation. */
static inline int shadow_index(Value* v, int index, int* count, int* payload_slot)
{
    int trailer = shadow_trailer(v);
    if (!trailer) return -1;
    int physical = (int)(v->size >> 2);
    int logical = physical - trailer;
    if (index < 0 || index > logical) yyerror("object subscript out of range");
    *payload_slot = physical - 1;
    if (trailer == 2) {
        *count = logical + 1;
        return index;
    }
    const NativeFieldLayout* layout = (const NativeFieldLayout*)v->data[physical - 2];
    *count = layout->count;
    return layout->indices[index];
}
static unsigned char* vector_tags(Value* payload, int count)
{
    return (unsigned char*)&payload->data[count + 1];
}
static NativeNumber vector_load(Value* v, int index)
{
    int count, payload_slot;
    int dense = shadow_index(v, index, &count, &payload_slot);
    if (dense >= 0) {
        Value* payload = v->data[payload_slot];
        NativeNumber n;
        if (payload && (n.kind = vector_tags(payload, count)[dense]) != NATIVE_BOXED) {
            if (n.kind == NATIVE_INTEGER) memcpy(&n.u.i, &payload->data[dense + 1], sizeof(n.u.i));
            else memcpy(&n.u.r, &payload->data[dense + 1], sizeof(n.u.r));
            return n;
        }
    }
    return native_fast_boxed(v->data[index]);
}
static void native_vector_write_boxed(Value* v, int index, Value* value)
{
    int count, payload_slot;
    int dense = shadow_index(v, index, &count, &payload_slot);
    if (dense >= 0 && v->data[payload_slot])
        vector_tags(v->data[payload_slot], count)[dense] = NATIVE_BOXED;
    v->data[index] = value;
}
static Value* native_vector_read_slot(Value* v, int index)
{
    NativeNumber n = vector_load(v, index);
    if (n.kind == NATIVE_BOXED) return n.u.box;
    push(v);
    Value* value = native_box_number(n);
    v = pop();
    native_vector_write_boxed(v, index, value);
    return value;
}
static void vector_store(Value* v, int index, NativeNumber n)
{
    if (n.kind == NATIVE_BOXED) {
        native_vector_write_boxed(v, index, n.u.box);
        return;
    }
    int count, payload_slot;
    int dense = shadow_index(v, index, &count, &payload_slot);
    Value* payload = dense >= 0 ? v->data[payload_slot] : NULL;
    if (!payload && dense >= 0) {
        size_t nslots = (size_t)count;
        size_t words = nslots + (nslots + sizeof(Value*) - 1) / sizeof(Value*);
        /* Do not introduce a collection or an out-of-memory failure solely
         * to create a shadow on an already crowded heap. Box in that case. */
        if (words <= INT_MAX && words <= (size_t)(INTPTR_MAX >> 2) &&
            gc_can_allocate(words + 2)) {
            payload = gcalloc_binary((int)words);
            v->data[payload_slot] = payload;
        }
    }
    if (payload) {
        vector_tags(payload, count)[dense] = n.kind;
        if (n.kind == NATIVE_INTEGER) memcpy(&payload->data[dense + 1], &n.u.i, sizeof(n.u.i));
        else memcpy(&payload->data[dense + 1], &n.u.r, sizeof(n.u.r));
        v->data[index] = NULL;
    } else {
        push(v);
        Value* value = native_box_number(n);
        v = pop();
        native_vector_write_boxed(v, index, value);
    }
}
Value* native_vector_allocate(NativeExpr size, NativeNumberExpr const* values)
{
    Value* length = size();
    LedaInt n = integerValue(length);
    if (n < 0 || n > INT_MAX) yyerror("object size out of range");
    Value* v;
    if (n <= INT_MAX - 2 && n <= (INTPTR_MAX >> 2) - 2 &&
        gc_can_allocate((size_t)n + 4)) {
        v = gcalloc((int)n + 2);
        v->data[v->size >> 2] = &vector_marker;
    } else v = gcalloc((int)n);
    for (int i = 0; *values; ++i, ++values) {
        if (i > n) yyerror("too many object initializer values");
        push(v);
        NativeNumber value = (*values)();
        v = pop();
        /* vector_store can collect when boxing on the fallback path. */
        push(v);
        vector_store(v, i, value);
        v = pop();
    }
    return v;
}
Value* native_vector_put(NativeExpr base, NativeExpr index, NativeNumberExpr value)
{
    Value* v = base();
    undefCheck(3, v, "subscript base");
    push(v);
    Value* i = index();
    undefCheck(4, i, "subscript index");
    push(i);
    NativeNumber n = value();
    i = pop();
    v = pop();
    LedaInt k = integerValue(i);
    if (k < 0 || k > native_vector_size(v)) yyerror("object subscript out of range");
    vector_store(v, (int)k, n);
    return NULL;
}
NativeNumber native_vector_peek(NativeExpr base, NativeExpr index,
                                 NativeNumberKind kind, int slot, const NativeCode* expected)
{
    Value* v = base();
    undefCheck(1, v, "subscript base");
    push(v);
    Value* i = index();
    undefCheck(2, i, "subscript index");
    v = pop();
    LedaInt k = integerValue(i);
    if (k < 0 || k > native_vector_size(v)) yyerror("object subscript out of range");
    NativeNumber n = vector_load(v, (int)k);
    if (expected && n.kind != NATIVE_BOXED && !native_number_method(n, kind, slot, expected))
        return native_number_boxed(native_vector_read_slot(v, (int)k));
    return n;
}
/* Computed indices can cross the primitive boundary as a transient
 * number. Preserve an actual boxed index across RHS evaluation (including
 * a collecting or mutating RHS), and retain the original bounds check. */
static LedaInt vector_index(NativeNumber n, int diagnostic)
{
    if (n.kind == NATIVE_BOXED) undefCheck(diagnostic, n.u.box, "subscript index");
    return native_fast_as_int(n);
}
Value* native_vector_get_number(NativeExpr base, NativeNumberExpr index)
{
    Value* v = base();
    undefCheck(1, v, "subscript base");
    push(v);
    NativeNumber i = index();
    LedaInt k = vector_index(i, 2);
    v = pop();
    if (k < 0 || k > native_vector_size(v)) yyerror("object subscript out of range");
    return native_vector_read_slot(v, (int)k);
}
Value* native_vector_put_number(NativeExpr base, NativeNumberExpr index, NativeNumberExpr value)
{
    Value* v = base();
    undefCheck(3, v, "subscript base");
    push(v);
    NativeNumber i = index();
    if (i.kind == NATIVE_BOXED) undefCheck(4, i.u.box, "subscript index");
    native_fast_push(i);
    NativeNumber n = value();
    native_fast_pop(&i);
    v = pop();
    LedaInt k = vector_index(i, 4);
    if (k < 0 || k > native_vector_size(v)) yyerror("object subscript out of range");
    vector_store(v, (int)k, n);
    return NULL;
}
NativeNumber native_vector_peek_number(NativeExpr base, NativeNumberExpr index,
                                       NativeNumberKind kind, int slot, const NativeCode* expected)
{
    Value* v = base();
    undefCheck(1, v, "subscript base");
    push(v);
    NativeNumber i = index();
    LedaInt k = vector_index(i, 2);
    v = pop();
    if (k < 0 || k > native_vector_size(v)) yyerror("object subscript out of range");
    NativeNumber n = vector_load(v, (int)k);
    if (expected && n.kind != NATIVE_BOXED && !native_fast_method(n, kind, slot, expected))
        return native_fast_boxed(native_vector_read_slot(v, (int)k));
    return n;
}
/* Non-escaping locals have a C-stack numeric representation. When a
 * value is observed as an object, materialize it once in the existing
 * GC-traced locals object. Never keep a moving pointer in the C array. */
NativeNumber* native_local_values;
NativeNumber native_local_load(int index, int slot)
{
    return native_fast_local_load(index, slot);
}
Value* native_local_box(int index, int slot)
{
    NativeNumber n = native_local_load(index, slot);
    if (n.kind == NATIVE_BOXED) return n.u.box;
    Value* value = native_box_number(n);
    currentContext->data[3]->data[slot] = value;
    native_local_values[index] = native_number_boxed(NULL);
    return value;
}
Value* native_local_store(int index, int slot, NativeNumber n)
{
    return native_fast_local_store(index, slot, n);
}
/* Numeric parameters are lazily materialized in their original frame slots.
 * A boxed sentinel carries no moving pointer in the C stack array. */
NativeNumber* native_param_values;
NativeNumber native_param_load(int index)
{
    return native_fast_param_load(index);
}
Value* native_param_box(int index)
{
    NativeNumber n = native_param_load(index);
    if (n.kind == NATIVE_BOXED) return n.u.box;
    Value* value = native_box_number(n);
    currentContext->data[index + 4] = value;
    native_param_values[index] = native_number_boxed(NULL);
    return value;
}
LedaInt native_number_as_int(NativeNumber n)
{
    if (n.kind == NATIVE_INTEGER) return n.u.i;
    if (n.kind == NATIVE_REAL) {
        LedaInt i;
        memcpy(&i, &n.u.r, sizeof(i));
        return i;
    }
    undefCheck(9, n.u.box, "numeric operand");
    return integerValue(n.u.box);
}
LedaReal native_number_as_real(NativeNumber n)
{
    if (n.kind == NATIVE_REAL) return n.u.r;
    if (n.kind == NATIVE_INTEGER) {
        LedaReal r;
        memcpy(&r, &n.u.i, sizeof(r));
        return r;
    }
    undefCheck(9, n.u.box, "numeric operand");
    return realValue(n.u.box);
}
void native_number_push(NativeNumber n)
{
    if (n.kind == NATIVE_BOXED) push(n.u.box);
}
void native_number_pop(NativeNumber* n)
{
    if (n->kind == NATIVE_BOXED) n->u.box = pop();
}
int native_number_method(NativeNumber n, NativeNumberKind kind, int slot,
                         const NativeCode* expected)
{
    return native_fast_method(n, kind, slot, expected);
}
NativeNumber native_number_bool(int b)
{
    return native_fast_bool(b);
}
LedaInt native_wrap_integer(LedaUInt bits) { return native_fast_wrap(bits); }
LedaInt native_integer_divide(LedaInt x, LedaInt y) { return integerDivide(x, y); }
LedaInt native_real_to_int(LedaReal value) { return realToInteger(value); }
Value* native_string(char* s) { return newStringConstant(s); }
Value* native_offset(Value* base, int slot, char* symbol)
{
    undefCheck(9, base, symbol);
    return native_vector_read_slot(base, slot);
}
NativeNumber native_field_peek(NativeExpr base, int index, char* symbol,
                               NativeNumberKind kind, int slot, const NativeCode* expected)
{
    Value* v = base();
    undefCheck(9, v, symbol);
    if (is_field_instance(v)) {
        NativeNumber n = vector_load(v, index);
        if (!expected || n.kind == NATIVE_BOXED || native_number_method(n, kind, slot, expected))
            return n;
    }
    return native_number_boxed(native_vector_read_slot(v, index));
}
Value* native_field_assign(NativeExpr base, int slot, NativeNumberExpr rhs, char* symbol)
{
    Value* obj = base();
    undefCheck(11, obj, symbol);
    push(obj);
    NativeNumber n = rhs();
    obj = pop();
    if (is_field_instance(obj)) vector_store(obj, slot, n);
    else {
        push(obj);
        Value* v = native_box_number(n);
        obj = pop();
        native_vector_write_boxed(obj, slot, v);
    }
    return NULL;
}
Value* native_reference(Value* base, int slot, char* symbol)
{
    undefCheck(10, base, symbol);
    push(base);
    Value* ref = binaryValue(slot);
    ref->data[0] = pop();
    return ref;
}
Value* native_assign(NativeExpr base, int slot, NativeExpr rhs, char* symbol)
{
    Value* obj = base();
    undefCheck(11, obj, symbol);
    push(obj);
    Value* value = rhs();
    obj = pop();
    if (slot < 0) native_vector_write_boxed(obj->data[0], (int)integerValue(obj), value);
    else native_vector_write_boxed(obj, slot, value);
    return NULL;
}
Value* native_closure(Value* context, const NativeCode* code)
{
    undefCheck(14, context, "context");
    push(context);
    Value* value = gcalloc(2);
    value->data[1] = pop();
    value->data[2] = (Value*)code;
    return value;
}
/* A non-NULL class slot is already boxed. Only raw backing objects
 * can have a scalar in slot zero. Resolve once before argument evaluation. */
static Value* method_table(Value** receiver, int diagnostic)
{
    Value* context = *receiver;
    Value* table = context->data[0];
    if (!table && is_vector(context)) {
        push(context);
        table = native_vector_read_slot(context, 0);
        *receiver = pop();
    }
    undefCheck(diagnostic, table, "method table");
    return table;
}
/* Only the fully verified standard comparison graph is replaced.
 * All checks are nonallocating: on any mismatch the original condition
 * evaluates exactly once, with its normal dispatch, order and diagnostics. */
int native_array_bounds(Value* array, NativeNumber index, const NativeBoundsPlan* p,
                        NativeExpr fallback)
{
    if (!array || native_vector_size(array) < 3) return native_true(fallback());
    Value* lo = array->data[2], *hi = array->data[3];
    Value* cls = native_integer_class;
    if (!lo || !hi || lo->data[0] != cls || hi->data[0] != cls ||
        (index.kind != NATIVE_INTEGER &&
         (index.kind != NATIVE_BOXED || !index.u.box || index.u.box->data[0] != cls)))
        return native_true(fallback());
    Value* tc = trueObject->data[0], *fc = falseObject->data[0];
    if (tc != trueClass || fc != falseClass ||
        globalContext->data[p->true_slot] != trueObject ||
        globalContext->data[p->false_slot] != falseObject ||
        cls->data[p->between] != (Value*)p->between_code ||
        cls->data[p->less_equal] != (Value*)p->le_code ||
        cls->data[p->less] != (Value*)p->less_code ||
        cls->data[p->equal] != (Value*)p->equal_code ||
        tc->data[p->logical_or] != (Value*)p->true_or ||
        fc->data[p->logical_or] != (Value*)p->false_or ||
        tc->data[p->logical_and] != (Value*)p->true_and ||
        fc->data[p->logical_and] != (Value*)p->false_and)
        return native_true(fallback());
    LedaInt i = native_fast_as_int(index);
    return integerValue(lo) <= i && i <= integerValue(hi);
}
Value* native_method_context(Value* base, int slot, char* symbol)
{
    undefCheck(12, base, symbol);
    Value* table = method_table(&base, 13);
    /* Resolving a raw scalar table may allocate. Such a value is not a
     * valid method table, but keep the receiver rooted on that path. */
    return native_closure(base, (const NativeCode*)table->data[slot]);
}
Value* native_call(NativeExpr fun, int count, NativeExpr const* args, int tail)
{
    Value* closure = fun();
    undefCheck(18, closure, "function");
    return native_direct_call(closure->data[1], (const NativeCode*)closure->data[2],
                              count, args, tail);
}
Value* native_method_call(Value* context, int slot, int count,
                          NativeExpr const* args, int tail)
{
    undefCheck(16, context, "context");
    Value* table = method_table(&context, 17);
    return native_direct_call(context, (const NativeCode*)table->data[slot],
                              count, args, tail);
}
/* A native stack activation's class slot is otherwise unused. Its
 * address must never survive in an escaping heap frame's dynamic link.
 * Non-tail call wrappers restore the actual stack caller explicitly. */
static Value native_stack_marker;
static int stack_activation(Value* frame)
{
    return frame && frame->data[0] == &native_stack_marker;
}
static Value* heap_parent(Value* frame)
{
    while (stack_activation(frame)) frame = frame->data[2];
    return frame;
}
static Value* stack_caller(void)
{
    return stack_activation(currentContext) ? currentContext : NULL;
}
static void retire_stack_activation(void)
{
    if (stack_activation(currentContext)) {
        /* Arguments have already been transferred. Do not retain dead
         * roots for the remainder of an arbitrarily long tail chain. */
        int size = (int)(currentContext->size >> 2);
        memset(currentContext->data + 1, 0, (size_t)size * sizeof(Value*));
    }
}
Value* native_direct_call(Value* context, const NativeCode* code, int count,
                          NativeExpr const* args, int tail)
{
    undefCheck(15, context, "context");
    if (!code) yyerror("empty native function");
    Value* caller = stack_caller();
    push(context);
    Value* frame = gcalloc(count + 4);
    frame->data[1] = pop();
    frame->data[2] = heap_parent(tail ? currentContext->data[2] : currentContext);
    for (int i = 0; i < count; ++i) {
        push(frame);
        Value* v = args[i]();
        frame = pop();
        frame->data[i + 4] = v;
    }
    if (tail) retire_stack_activation();
    currentContext = frame;
    if (tail) { dispatch->boxed = code; return NULL; }
    Value* result = run(code);
    currentContext = caller ? caller : currentContext->data[2];
    return result;
}
/* Maintain the same GC-traced frame and evaluation order as the boxed
 * call. Only numeric payloads travel through the parallel entry point. */
static void number_frame(Value* context, int count,
                         NativeNumberExpr const* args, NativeNumber* params, int tail)
{
    undefCheck(15, context, "context");
    push(context);
    Value* frame = gcalloc(count + 4);
    frame->data[1] = pop();
    frame->data[2] = heap_parent(tail ? currentContext->data[2] : currentContext);
    for (int i = 0; i < count; ++i) {
        push(frame);
        NativeNumber n = args[i]();
        frame = pop();
        frame->data[i + 4] = n.kind == NATIVE_BOXED ? n.u.box : NULL;
        if (n.kind == NATIVE_BOXED) n.u.box = NULL;
        params[i] = n;
    }
    if (tail) retire_stack_activation();
    currentContext = frame;
}
NativeNumber native_direct_number_call(Value* context, NativeNumberCode code, int count,
                                       NativeNumberExpr const* args)
{
    Value* caller = stack_caller();
    NativeNumber params[count + 1];
    number_frame(context, count, args, params, 0);
    NativeNumber result = run_number(NULL, code, params);
    currentContext = caller ? caller : currentContext->data[2];
    return result;
}
/* Only a generated, nonescaping numeric entry may enter this path. alloca
 * occurs once per ordinary C invocation, never in the tail trampoline.
 * Restrict allocation size and keep the portable heap fallback. */
NativeNumber native_direct_stack_number_call(Value* context, NativeNumberCode code, int count,
                                             NativeNumberExpr const* args)
{
#if defined(__GNUC__) || defined(__clang__)
    if (count >= 0 && count <= 32) {
        undefCheck(15, context, "context");
        Value* caller = stack_caller();
        Value* frame = __builtin_alloca(((size_t)count + 6) * sizeof(Value*));
        memset(frame, 0, ((size_t)count + 6) * sizeof(Value*));
        frame->size = (intptr_t)(count + 4) << 2;
        frame->data[0] = &native_stack_marker;
        frame->data[1] = context;
        frame->data[2] = heap_parent(currentContext);
        GcStackFrame root = {frame, gcStackFrames};
        gcStackFrames = &root;
        NativeNumber params[count + 1];
        for (int i = 0; i < count; ++i) {
            NativeNumber n = args[i]();
            frame->data[i + 4] = n.kind == NATIVE_BOXED ? n.u.box : NULL;
            if (n.kind == NATIVE_BOXED) n.u.box = NULL;
            params[i] = n;
        }
        currentContext = frame;
        NativeNumber result = run_number(NULL, code, params);
        currentContext = caller ? caller : currentContext->data[2];
        gcStackFrames = root.previous;
        return result;
    }
#endif
    return native_direct_number_call(context, code, count, args);
}
Value* native_direct_number_tail(Value* context, NativeNumberCode code, int count,
                                 NativeNumberExpr const* args)
{
    int next = dispatch->active == 0 ? 1 : 0;
    if (dispatch->capacity[next] < count + 1) {
        NativeNumber* p = realloc(dispatch->buffer[next], ((size_t)count + 1) * sizeof(*p));
        if (!p) yyerror("out of memory in numeric tail call");
        dispatch->buffer[next] = p;
        dispatch->capacity[next] = count + 1;
    }
    number_frame(context, count, args, dispatch->buffer[next], 1);
    dispatch->numeric = code;
    dispatch->next = next;
    return NULL;
}
/* An override can use its numeric entry exactly when its parameter
 * representation agrees with the statically selected entry. No class
 * pointer or dynamic object is cached, and mismatches evaluate the
 * original boxed callbacks. */
static NativeNumberCode compatible_entry(const NativeCode* actual,
                                          const NativeCode* expected,
                                          NativeNumberCode code)
{
    if (actual == expected) return code;
    if (actual && actual->numeric && actual->signature && expected->signature &&
        (actual->signature == expected->signature ||
         !strcmp(actual->signature, expected->signature)))
        return actual->numeric;
    return NULL;
}
NativeNumber native_method_number_call(Value* context, int slot, const NativeCode* expected,
                                       NativeNumberCode code, int count,
                                       NativeExpr const* boxed, NativeNumberExpr const* args)
{
    undefCheck(16, context, "context");
    const NativeCode* actual = (const NativeCode*)method_table(&context, 17)->data[slot];
    NativeNumberCode entry = is_vector(context) ? NULL : compatible_entry(actual, expected, code);
    if (!entry)
        return native_fast_boxed(native_direct_call(context, actual, count, boxed, 0));
    if (actual->stack_safe)
        return native_direct_stack_number_call(context, entry, count, args);
    return native_direct_number_call(context, entry, count, args);
}
Value* native_method_number_tail(Value* context, int slot, const NativeCode* expected,
                                NativeNumberCode code, int count,
                                NativeExpr const* boxed, NativeNumberExpr const* args,
                                int fallback_tail)
{
    undefCheck(16, context, "context");
    const NativeCode* actual = (const NativeCode*)method_table(&context, 17)->data[slot];
    NativeNumberCode entry = is_vector(context) ? NULL : compatible_entry(actual, expected, code);
    if (!entry)
        return native_direct_call(context, actual, count, boxed, fallback_tail);
    return native_direct_number_tail(context, entry, count, args);
}
NativeNumber native_method_peek_call(Value* context, int slot, const NativeCode* expected,
                                     NativeReadCode code, NativeExpr const* args,
                                     NativeNumberKind kind, int guard_slot, const NativeCode* guard)
{
    undefCheck(16, context, "context");
    const NativeCode* actual = (const NativeCode*)method_table(&context, 17)->data[slot];
    if (actual != expected || is_vector(context))
        return native_fast_boxed(native_direct_call(context, actual, 1, args, 0));
    Value* caller = stack_caller();
#if defined(__GNUC__) || defined(__clang__)
    if (actual->stack_safe) {
        Value* frame = __builtin_alloca(7 * sizeof(Value*));
        memset(frame, 0, 7 * sizeof(Value*));
        frame->size = (intptr_t)5 << 2;
        frame->data[0] = &native_stack_marker;
        frame->data[1] = context;
        frame->data[2] = heap_parent(currentContext);
        GcStackFrame root = {frame, gcStackFrames};
        gcStackFrames = &root;
        frame->data[4] = args[0]();
        currentContext = frame;
        NativeNumber result = code(kind, guard_slot, guard);
        currentContext = caller ? caller : frame->data[2];
        gcStackFrames = root.previous;
        return result;
    }
#endif
    push(context);
    Value* frame = gcalloc(5);
    frame->data[1] = pop();
    frame->data[2] = heap_parent(currentContext);
    push(frame);
    Value* index = args[0]();
    frame = pop();
    frame->data[4] = index;
    currentContext = frame;
    NativeNumber result = code(kind, guard_slot, guard);
    currentContext = caller ? caller : currentContext->data[2];
    return result;
}
Value* native_thunk(Value* closure)
{
    undefCheck(19, closure, "thunk");
    const NativeCode* code = (const NativeCode*)closure->data[2];
    push(currentContext);
    currentContext = closure->data[1];
    Value* result = run(code);
    currentContext = pop();
    return result;
}
Value* native_deref(Value* ref)
{
    undefCheck(10, ref, "reference");
    return native_vector_read_slot(ref->data[0], (int)integerValue(ref));
}
Value* native_special(int index, NativeExpr const* args)
{
    // Shared primitive code has at most two live roots before a nested call.
    if (rootTop > ROOTSTACKLIMIT - 3) yyerror("root stack overflow");
    return evaluateSpecial(index, args);
}
Value* native_instance(NativeExpr table, int size, NativeExpr const* args)
{
    Value* cls = table();
    undefCheck(20, cls, "build instance table");
    push(cls);
    Value* obj = gcalloc(size);
    obj->data[0] = pop();
    obj->data[1] = globalContext;
    for (int i = 2; *args; ++args, ++i) {
        if (i > size) yyerror("filling instance too big");
        push(obj);
        Value* value = (*args)();
        obj = pop();
        obj->data[i] = value;
    }
    return obj;
}
Value* native_field_instance(NativeExpr table, const NativeFieldLayout* layout,
                             NativeNumberExpr const* args)
{
    Value* cls = table();
    undefCheck(20, cls, "build instance table");
    push(cls);
    int size = layout->size;
    Value* obj;
    if (size <= INT_MAX - 3 && size <= (INTPTR_MAX >> 2) - 3 &&
        gc_can_allocate((size_t)size + 5)) {
        obj = gcalloc(size + 3);
        obj->data[size + 3] = &field_marker;
        obj->data[size + 1] = (Value*)layout;
    } else obj = gcalloc(size);
    obj->data[0] = pop();
    obj->data[1] = globalContext;
    for (int i = 2; *args; ++args, ++i) {
        if (i > size) yyerror("filling instance too big");
        push(obj);
        NativeNumber n = (*args)();
        obj = pop();
        push(obj);
        vector_store(obj, i, n);
        obj = pop();
    }
    return obj;
}
Value* native_pattern(NativeExpr base, NativeExpr cls, NativeExpr const* args)
{
    Value* b = base();
    undefCheck(30, b, "pattern base");
    push(b);
    Value* a = cls();
    undefCheck(30, a, "pattern class");
    b = pop();
    for (Value* p = b->data[0]; p; p = p->data[4]) {
        if (p == a) {
            for (int i = 2; *args; ++args, ++i) {
                push(b);
                Value* ref = (*args)();
                b = pop();
                Value* value;
                if (is_vector(b) || is_field_instance(b)) {
                    push(ref);
                    push(b);
                    value = native_vector_read_slot(b, i);
                    b = pop();
                    ref = pop();
                } else value = b->data[i];
                native_vector_write_boxed(ref->data[0], (int)integerValue(ref), value);
            }
            return trueObject;
        }
        if (p == p->data[4]) break;
    }
    return falseObject;
}
int native_true(Value* v) { return v == trueObject; }
void native_locals(int size)
{
    Value* locals = size > 0 ? gcalloc(size) : NULL;
    currentContext->data[3] = locals;
}
void native_check_statement(Value* value)
{
    if (value) yyerror("expression statement is non-empty");
}
#endif
