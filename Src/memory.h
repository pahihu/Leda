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
/// Title: Memory management for the Leda system
///  Description:
//    Uses a variation on the Baker two-space algorithm
//
//    The fundamental data type is the object.
//    The first field in an object is a size, the low order two
//    bits being used to maintain:
//    * binary flag, used if data is binary
//    * indirection flag, used if object has been relocated
//    The first two data fields are always the class
//    and a surrounding context, while remaining
//    data fields are values (either binary or object pointers)
//
//    A few objects (class tables, other items that are guaranteed
//    not to change) are allocated in static memory space -- space
//    which is not ever garbage collected.
//    The only pointer from static memory back to dynamic memory is
//    the global context.
// -----------------------------------------------------------------------------

#ifndef memory_h
#define memory_h

#include <stdint.h>
#include <stddef.h>

// -----------------------------------------------------------------------------
///  ledaValue
// -----------------------------------------------------------------------------

struct ledaValue
{
    // The header occupies one pointer-sized word, followed by sz+1 slots.
    intptr_t size;
    struct ledaValue* data[];
};

// memoryBase holds the pointer to the current space,
// memoryPointer is the pointer into this space.
// To allocate, decrement memoryPointer by the correct amount.
// If the result is less than memoryBase, then garbage collection
// must take place

#ifndef LEDA_GC_BOEHM
extern struct ledaValue* memoryPointer;
extern struct ledaValue* memoryBase;
#endif

// -----------------------------------------------------------------------------
///  Roots for the memory space
// -----------------------------------------------------------------------------
//- These are traced down during memory management

/* Continuation-based CLP goals retain several roots per active choice point. */
# define ROOTSTACKLIMIT 4096
extern struct ledaValue* rootStack[];
extern int rootTop;
int yyerror(char* s);
static inline void gc_push_root(struct ledaValue* value)
{
    if (rootTop >= ROOTSTACKLIMIT) yyerror("root stack overflow");
    rootStack[rootTop++] = value;
}
static inline struct ledaValue* gc_pop_root(void)
{
    struct ledaValue* value = rootStack[--rootTop];
#ifdef LEDA_GC_BOEHM
    /* Inactive global slots would otherwise retain unreachable objects. */
    rootStack[rootTop] = NULL;
#endif
    return value;
}
extern struct ledaValue* globalContext;
extern struct ledaValue* currentContext;
/* Nonmoving native activations are registered for their entire C lifetime.
 * The collector must relocate their slots, not the activations themselves. */
typedef struct GcStackFrame {
    struct ledaValue* object;
    struct GcStackFrame* previous;
} GcStackFrame;
extern GcStackFrame* gcStackFrames;


// -----------------------------------------------------------------------------
///  entry points
// -----------------------------------------------------------------------------

void gcinit(int, int);
void gc_report(void);
struct ledaValue* gcollect(int);
struct ledaValue* staticAllocate(int);

struct ledaValue* gcalloc(int);

#ifdef LEDA_GC_BOEHM
int gc_can_allocate(size_t words);
struct ledaValue* gcalloc_binary(int);
#else
static inline int gc_can_allocate(size_t words)
{
    return words <= (size_t)(memoryPointer - memoryBase);
}
static inline struct ledaValue* gcalloc_binary(int sz)
{
    struct ledaValue* value = gcalloc(sz);
    value->size |= 2;
    return value;
}
#endif

// -----------------------------------------------------------------------------
#endif // memory_h
// -----------------------------------------------------------------------------
