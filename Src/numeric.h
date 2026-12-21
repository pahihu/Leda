/* Native-width Leda numeric types, shared by compiler and runtime. */
#ifndef LEDA_NUMERIC_H
#define LEDA_NUMERIC_H
#include <stdint.h>
#include <inttypes.h>
#include <float.h>
#include <stdlib.h>

typedef intptr_t LedaInt;
typedef uintptr_t LedaUInt;

#if INTPTR_MAX == INT32_MAX
typedef float LedaReal;
#define LEDA_REAL_PARSE strtof
#define LEDA_WORD_BYTES 4
#elif INTPTR_MAX == INT64_MAX
typedef double LedaReal;
#define LEDA_REAL_PARSE strtod
#define LEDA_WORD_BYTES 8
#else
#error "Leda requires a 32-bit or 64-bit pointer width"
#endif

/* A boxed payload occupies exactly one pointer-sized word. */
typedef char leda_integer_size_check[sizeof(LedaInt) == sizeof(void*) ? 1 : -1];
typedef char leda_real_size_check[sizeof(LedaReal) == sizeof(void*) ? 1 : -1];

#endif
