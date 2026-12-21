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
// -----------------------------------------------------------------------------

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "memory.h"

// -----------------------------------------------------------------------------
///  Debugging
// -----------------------------------------------------------------------------

extern int displayOperators;    // Set true to debug
static int traceGC;


// -----------------------------------------------------------------------------
///  Static memory space -- never recovered
// -----------------------------------------------------------------------------

static struct ledaValue* staticBase;
static struct ledaValue* staticTop;
static struct ledaValue* staticPointer;


// -----------------------------------------------------------------------------
///  Dynamic (managed) memory space
// -----------------------------------------------------------------------------

static struct ledaValue* spaceOne;
static struct ledaValue* spaceTwo;
static int spaceSize;

struct ledaValue* memoryBase;
struct ledaValue* memoryPointer;
struct ledaValue* memoryTop;

static int inSpaceOne;
static struct ledaValue* oldBase;
static struct ledaValue* oldTop;

void dbaddr(uintptr_t addr, int offset)
{
    struct ledaValue* t = (struct ledaValue*) addr;
    printf("DB offset %d in %p is %p\n", offset, t, t->data[offset]);
}


// -----------------------------------------------------------------------------
///  Roots for memory access
// -----------------------------------------------------------------------------

struct ledaValue* rootStack[ROOTSTACKLIMIT];
int rootTop = 0;
struct ledaValue* globalContext;
struct ledaValue* currentContext;
GcStackFrame* gcStackFrames;


// -----------------------------------------------------------------------------
///  gcinit
// -----------------------------------------------------------------------------
//- Initialize the memory management system

void gcinit(int staticsz, int dynamicsz)
{
    if (staticsz <= 0 || dynamicsz <= 0 ||
        (size_t)staticsz > SIZE_MAX / sizeof(struct ledaValue) ||
        (size_t)dynamicsz > SIZE_MAX / sizeof(struct ledaValue))
    {
        yyerror("invalid memory space size");
    }

    const char* trace = getenv("LEDA_GC_TRACE");
    traceGC = trace && strcmp(trace, "1") == 0;

    // Allocate the memory areas
    staticBase = (struct ledaValue*)calloc(staticsz, sizeof(struct ledaValue));
    spaceOne = (struct ledaValue*)calloc(dynamicsz, sizeof(struct ledaValue));
    spaceTwo = (struct ledaValue*)calloc(dynamicsz, sizeof(struct ledaValue));
    if ((staticBase == 0) || (spaceOne == 0) || (spaceTwo == 0))
    {
        fprintf(stderr,"not enough memory for space allocations\n");
        exit(1);
    }

    staticTop = staticBase + staticsz;
    staticPointer = staticTop;

    spaceSize = dynamicsz;
    memoryBase = spaceOne;
    memoryPointer = memoryTop = memoryBase + spaceSize;
    if (displayOperators || traceGC)
    {
        printf
        (
            "space one %p, top %p , space two %p , top %p \n",
            spaceOne,
            spaceOne + spaceSize,
            spaceTwo,
            spaceTwo + spaceSize
        );
    }
    inSpaceOne = 1;
    gcStackFrames = NULL;
}


// -----------------------------------------------------------------------------
///  gc_move
// -----------------------------------------------------------------------------
//- The heart of the garbage collection algorithm.
//  It takes as argument a pointer to a value in the old space,
//  and moves it, and everything it points to, into the new space
//  The returned value is the address in the new space.

static struct ledaValue* gc_move(struct ledaValue* ptr)
{
    register struct ledaValue* old_address = ptr;
    struct ledaValue* previous_object = 0;
    struct ledaValue* new_address = 0;
    struct ledaValue* replacement  = 0;

    while (1)
    {
        // part 1.  Walking down the tree
        // keep stacking objects to be moved until we find
        // one that we can handle
        while (1)
        {
            // if we find a pointer in the current space
            // to the new space (other than indirections) then
            // something is very wrong
            if (((uintptr_t)old_address >= (uintptr_t)memoryBase) &&
                ((uintptr_t)old_address < (uintptr_t)memoryTop))
            {
                yyerror("GC invariant failure -- address in new space");
            }
            // else see if not  in old space
            if (((uintptr_t)old_address < (uintptr_t)oldBase) ||
                ((uintptr_t)old_address >= (uintptr_t)oldTop))
            {
                replacement = old_address;
                old_address = previous_object;
                break;
            }
            // else see if already forwarded
            else if (old_address->size & 01)
            {
                if (old_address->size & 02)
                {
                    replacement = old_address->data[0];
                }
                else
                {
                    int sz = old_address->size >> 2;
                    replacement = old_address->data[sz];
                }
                old_address = previous_object;
                break;
            }
            // else see if binary object
            else if (old_address->size & 02)
            {
                int sz = old_address->size >> 2;
                memoryPointer -= (sz + 2);
                new_address = memoryPointer;
                new_address->size = ((intptr_t)sz << 2) | 02;
                while (sz)
                {
                    memcpy(&new_address->data[sz], &old_address->data[sz],
                           sizeof(new_address->data[sz]));
                    sz--;
                }
                old_address->size |= 01;
                new_address->data[0] = previous_object;
                previous_object = old_address;
                old_address = old_address->data[0];
                previous_object->data[0] = new_address;
                // now go chase down class pointer
            }
            // must be non-binary object
            else
            {
                int sz = old_address->size >> 2;
                memoryPointer -= (sz + 2);
                new_address = memoryPointer;
                new_address->size = ((intptr_t)sz << 2);
                old_address->size |= 01;
                new_address->data[sz] = previous_object;
                previous_object = old_address;
                old_address = old_address->data[sz];
                previous_object->data[sz] = new_address;
            }
        }

        // part 2.  Fix up pointers,
        // move back up tree as long as possible
        // old_address points to an object in the old space,
        // which in turns points to an object in the new space,
        // which holds a pointer that is now to be replaced.
        // the value in replacement is the new value
        while (1)
        {
            if (old_address == 0)  // backed out entirely
            {
                return replacement;
            }
            // case 1, binary or last value
            if ((old_address->size & 02) || ((old_address->size>>2) == 0))
            {
                // fix up class pointer
                new_address = old_address->data[0];
                previous_object = new_address->data[0];
                new_address->data[0] = replacement;
                old_address->data[0] = new_address;
                replacement = new_address;
                old_address = previous_object;
            }
            else
            {
                int sz = old_address->size >> 2;
                new_address = old_address->data[sz];
                previous_object = new_address->data[sz];
                new_address->data[sz] = replacement;
                sz -= 1;
                old_address->size = ((intptr_t)sz << 2) | 01;
                new_address->data[sz] = previous_object;
                previous_object = old_address;
                old_address = old_address->data[sz];
                previous_object->data[sz] = new_address;
                break; // go track down this value
            }
        }
    }
}


// -----------------------------------------------------------------------------
///  gcollect
// -----------------------------------------------------------------------------
//- Garbage collection entry point

struct ledaValue* gcollect(int sz)
{
    if (displayOperators || traceGC)
    {
        printf("doing gc\n");
    }

    // first change spaces
    if (inSpaceOne)
    {
        memoryBase = spaceTwo;
        inSpaceOne = 0;
        oldBase = spaceOne;
    }
    else
    {
        memoryBase = spaceOne;
        inSpaceOne = 1;
        oldBase = spaceTwo;
    }
    memoryPointer = memoryTop = memoryBase + spaceSize;
    {
        char* p = (char*)memoryBase;
        char* q = (char*)memoryTop;
        for(; p < q;) *p++ = 0;
    }
    oldTop = oldBase + spaceSize;

    // Then do the collection
    currentContext = gc_move(currentContext);
    for (int i = globalContext->size >> 2; i >= 0; i--)
    {
        globalContext->data[i] = gc_move(globalContext->data[i]);
    }
    for (int i = 0; i < rootTop; i++)
    {
        rootStack[i] = gc_move(rootStack[i]);
    }
    for (GcStackFrame* f = gcStackFrames; f; f = f->previous)
    {
        for (int i = (int)(f->object->size >> 2); i >= 0; --i)
            f->object->data[i] = gc_move(f->object->data[i]);
    }
    if (displayOperators || traceGC)
    {
        printf("finished gc\n");
    }

    // Then see if there is room for allocation
    if (sz < 0 || (size_t)sz + 2 > (size_t)(memoryPointer - memoryBase))
    {
        yyerror("insufficient memory after garbage collection");
    }
    memoryPointer -= (size_t)sz + 2;
    memoryPointer->size =  (intptr_t)sz << 2;

    return memoryPointer;
}


// -----------------------------------------------------------------------------
///  staticAllocate
// -----------------------------------------------------------------------------
//- Allocates values not be subject to garbage collection

struct ledaValue* staticAllocate(int sz)
{
    if (sz < 0 || sz > (INTPTR_MAX >> 2) ||
        (size_t)sz + 2 > (size_t)(staticPointer - staticBase))
    {
        yyerror("insufficient static memory");
    }
    staticPointer -= (size_t)sz + 2;
    staticPointer->size = (intptr_t)sz << 2;

    return staticPointer;
}


// -----------------------------------------------------------------------------
///  gcalloc
// -----------------------------------------------------------------------------
//- Allocate a managed object, collecting if necessary.

struct ledaValue* gcalloc(int sz)
{
    if (sz < 0 || sz > (INTPTR_MAX >> 2))
    {
        yyerror("invalid object size");
    }
    if ((size_t)sz + 2 > (size_t)(memoryPointer - memoryBase))
    {
        return gcollect(sz);
    }
    memoryPointer -= (size_t)sz + 2;
    memoryPointer->size = (intptr_t)sz << 2;
    return memoryPointer;
}

// Report reserved arena bytes, not process RSS or live-object bytes.
void gc_report(void)
{
    if (traceGC)
        printf("gc reserved bytes %zu\n",
               ((size_t)(staticTop - staticBase) + 2 * (size_t)spaceSize)
               * sizeof(struct ledaValue));
}
