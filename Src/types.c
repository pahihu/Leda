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
/// Title: Routines having to do with type record
// -----------------------------------------------------------------------------

#include "lc.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

extern int clpSource(void);

struct typeRecord* newConstantType(struct typeRecord* b)
{
    struct typeRecord* t = newTypeRecord(constantType);
    t->u.u.baseType = b;

    return t;
}


struct typeRecord* checkType(struct symbolRecord* s)
{
    switch(s->styp)
    {
        case typeSymbol:
            return s->u.t.typ;

        case classDefSymbol:
            return s->u.c.typ;

        default:
            yyserror
            (
                "non-type identifier %s used where type expected",
                s->name
            );
            return 0;
    }
}


struct typeRecord* checkClass(struct typeRecord* t)
{
    switch(t->ttyp)
    {
        case classType:
            return t;

        case qualifiedType:
            return checkClass(t->u.q.baseType);
        case appliedType:
            return checkClass(t->u.r.baseType);

        default:
            // not a class
            return 0;
    }
}


static struct typeRecord* substitute(struct typeRecord*, struct typeRecord*);

int isRevisedGenericFunction(struct typeRecord* t)
{
    return t && t->ttyp == qualifiedType && t->u.q.baseType->ttyp == functionType &&
        t->u.q.qualifiers && ((struct typeRecord*)t->u.q.qualifiers->value)->ttyp == genericParameterType;
}

/* Probe overloads without issuing a diagnostic for a rejected candidate. */
int revisedFunctionAcceptsTypes(struct typeRecord* qt, struct list* args)
{
    if (!isRevisedGenericFunction(qt) || length(qt->u.q.qualifiers) != length(args))
        return 0;
    struct typeRecord map;
    map.ttyp = appliedType;
    map.u.r.patterns = qt->u.q.qualifiers;
    map.u.r.replacements = args;
    struct list* p = qt->u.q.qualifiers;
    for (; p; p = p->next, args = args->next)
    {
        struct typeRecord* a = (struct typeRecord*)p->value;
        struct symbolRecord* s = (struct symbolRecord*)args->value;
        if (s->u.a.form != byValue ||
            (s->u.a.typ->ttyp != classType && s->u.a.typ->ttyp != appliedType &&
             s->u.a.typ->ttyp != genericParameterType) ||
            !typeConformable(substitute(a->u.u.baseType, &map), s->u.a.typ))
            return 0;
    }
    return 1;
}

/* Infer a revised quantifier from static argument types only. Do not
   guess a common superclass for conflicting evidence, or use NIL as a
   type argument. Ordinary conformance is checked after specialization. */
static int inferTypes(struct typeRecord* pattern, struct typeRecord* actual,
                      struct typeRecord* map, int* changed)
{
    if (!pattern || !actual) return 1;
    while (actual->ttyp == constantType) actual = actual->u.u.baseType;
    if (actual == undefinedType) return 1;
    struct list* p = map->u.r.patterns;
    struct list* q = map->u.r.replacements;
    for (; p; p = p->next, q = q->next)
        if (pattern == (struct typeRecord*)p->value)
        {
            struct symbolRecord* slot = (struct symbolRecord*)q->value;
            if (actual->ttyp != classType && actual->ttyp != appliedType &&
                actual->ttyp != genericParameterType) return 0;
            if (slot->u.a.typ)
                return typeConformable(slot->u.a.typ, actual) &&
                       typeConformable(actual, slot->u.a.typ);
            slot->u.a.typ = actual;
            *changed = 1;
            return 1;
        }

    if (!usesGenericParameter(pattern)) return 1;
    if (pattern->ttyp == fixedArrayType)
    {
        if (actual->ttyp != fixedArrayType ||
            pattern->u.array.lower != actual->u.array.lower ||
            pattern->u.array.upper != actual->u.array.upper) return 0;
        return inferTypes(pattern->u.array.element, actual->u.array.element,
                          map, changed);
    }
    if (pattern->ttyp == appliedType)
    {
        /* Recover the applied ancestor without erasing its invariant
           arguments. A caller's own formal may have an applied bound. */
        while (actual && actual->ttyp == genericParameterType)
            actual = actual->u.u.baseType;
        while (actual)
        {
            struct typeRecord* cls = actual->ttyp == appliedType
                ? actual->u.r.baseType : actual;
            if (actual->ttyp == appliedType && cls == pattern->u.r.baseType)
            {
                p = pattern->u.r.replacements;
                q = actual->u.r.replacements;
                for (; p && q; p = p->next, q = q->next)
                    if (!inferTypes(((struct symbolRecord*)p->value)->u.a.typ,
                                    ((struct symbolRecord*)q->value)->u.a.typ,
                                    map, changed)) return 0;
                return !p && !q;
            }
            if (cls->ttyp != classType || !cls->u.c.parent ||
                cls->u.c.parent == cls) break;
            actual = actual->ttyp == appliedType
                ? substitute(cls->u.c.parent, actual) : cls->u.c.parent;
        }
        /* Other arguments may determine the missing types; final
           conformance will reject an incompatible argument. */
        return 1;
    }
    if (pattern->ttyp == functionType)
    {
        struct typeRecord* fn = checkFunction(actual);
        if (!fn || length(pattern->u.f.argumentTypes) != length(fn->u.f.argumentTypes))
            return 1;
        p = pattern->u.f.argumentTypes;
        for (int i = 0; p; p = p->next, ++i)
        {
            struct symbolRecord* a = (struct symbolRecord*)p->value;
            struct symbolRecord* b = argumentNumber(actual, i);
            if (a->u.a.form != b->u.a.form ||
                !inferTypes(a->u.a.typ, b->u.a.typ, map, changed)) return 0;
        }
        return inferTypes(pattern->u.f.returnType,
                          fixResolvedType(fn->u.f.returnType,
                              actual->ttyp == resolvedType ? actual : 0), map, changed);
    }
    /* Nested polymorphic signatures have their own binders. Never infer
       from them; the ordinary alpha-equivalent type check handles them. */
    return 1;
}

/* Return a specialized function signature, or NULL for an incomplete,
   inconsistent or out-of-bound application. No diagnostic is issued:
   overload resolution can examine another candidate. */
struct typeRecord* inferRevisedFunction(struct typeRecord* qt, struct list* actuals)
{
    if (!isRevisedGenericFunction(qt)) return 0;
    struct typeRecord* fn = qt->u.q.baseType;
    if (length(fn->u.f.argumentTypes) != length(actuals)) return 0;

    struct list* replacements = 0;
    for (struct list* p = qt->u.q.qualifiers; p; p = p->next)
        replacements = newTypelist(0, byValue, replacements);
    struct typeRecord map;
    map.ttyp = appliedType;
    map.u.r.patterns = qt->u.q.qualifiers;
    map.u.r.replacements = reverse(replacements);

    int changed = 0;
    struct list* p = fn->u.f.argumentTypes;
    for (; p; p = p->next, actuals = actuals->next)
        if (!inferTypes(((struct symbolRecord*)p->value)->u.a.typ,
                        (struct typeRecord*)actuals->value, &map, &changed)) return 0;

    /* Applied dependent bounds can supply exact invariant arguments:
       T < Box:(X) plus T=IntBox can determine X from its ancestry.
       A bare upper bound B < A is not evidence that A must equal B. */
    do
    {
        changed = 0;
        p = map.u.r.patterns;
        struct list* q = map.u.r.replacements;
        for (; p; p = p->next, q = q->next)
        {
            struct typeRecord* bound = ((struct typeRecord*)p->value)->u.u.baseType;
            struct typeRecord* actual = ((struct symbolRecord*)q->value)->u.a.typ;
            if (bound->ttyp == appliedType && actual &&
                !inferTypes(bound, actual, &map, &changed)) return 0;
        }
    } while (changed);

    for (p = map.u.r.replacements; p; p = p->next)
        if (!((struct symbolRecord*)p->value)->u.a.typ) return 0;

    if (!revisedFunctionAcceptsTypes(qt, map.u.r.replacements)) return 0;
    return checkQualifications(qt, map.u.r.replacements);
}


/* Member types in a revised type section may name classes whose bounds
   and ancestry are not known until the section is complete. Structural
   application checks remain immediate; validate bounds against the
   completed declarations before any executable code is parsed. */
static int deferTypeBounds;
struct deferredQualification
{
    struct typeRecord* type;
    struct list* args;
    char* file;
    int line;
};
static struct list* deferredQualifications;

void beginTypeQualifications(void)
{
    deferTypeBounds = 1;
}

void finishTypeQualifications(void)
{
    deferTypeBounds = 0;
    char* savedFile = fileName;
    int savedLine = linenumber;
    for (struct list* p = reverse(deferredQualifications); p; p = p->next)
    {
        struct deferredQualification* d = (struct deferredQualification*)p->value;
        fileName = d->file;
        linenumber = d->line;
        checkQualifications(d->type, d->args);
        free(d);
    }
    deferredQualifications = 0;
    fileName = savedFile;
    linenumber = savedLine;
}

struct typeRecord* checkQualifications
(
    struct typeRecord* qt,
    struct list* args
)
{
    // Make sure qt is a qualified type and sizes match
    if (!qt) yyerror("cannot parameterize nonqualified type");
    if (qt->ttyp != qualifiedType)
    {
        printf("typs is %d\n", qt->ttyp);
        yyerror("cannot parameterize nonqualified type");
    }

    if (length(qt->u.q.qualifiers) != length(args))
    {
        yyerror("wrong number of qualifiers");
    }

    struct typeRecord* first = qt->u.q.qualifiers ? (struct typeRecord*)qt->u.q.qualifiers->value : 0;
    int defer = deferTypeBounds && first && first->ttyp == genericParameterType &&
                qt->u.q.baseType->ttyp == classType;
    if (defer)
    {
        struct deferredQualification* d = malloc(sizeof *d);
        if (!d) yyerror("out of memory for compiler");
        d->type = qt;
        d->args = args;
        d->file = fileName;
        d->line = linenumber;
        deferredQualifications = newList((char*)d, deferredQualifications);
    }

    // Check that types are conformable
    struct list* p = qt->u.q.qualifiers;
    struct list* q = args;
    struct typeRecord map;
    map.ttyp = appliedType;
    map.u.r.patterns = p;
    map.u.r.replacements = args;

    for (; p; p = p->next, q = q->next)
    {
        struct typeRecord* a = (struct typeRecord*) p->value;
        if (a->ttyp != unresolvedType && a->ttyp != genericParameterType)
        {
            yyerror("internal compiler error: qualifications");
        }
        struct symbolRecord* s = (struct symbolRecord*) q->value;
        if (s->styp != argumentSymbol)
        {
            yyerror("compiler error in checkQualifications");
        }
        if (s->u.a.form != byValue)
        {
            yyerror("cannot use storage form in this context");
        }
        if (a->ttyp == unresolvedType &&
            (s->u.a.typ->ttyp == appliedType || usesGenericParameter(s->u.a.typ)))
            yyerror("revised type argument requires a revised generic class");
        if (a->ttyp == genericParameterType &&
            (s->u.a.typ->ttyp != classType && s->u.a.typ->ttyp != appliedType &&
             s->u.a.typ->ttyp != genericParameterType))
            yyerror("revised type argument must be a class or type parameter");
        struct typeRecord* bound = a->ttyp == genericParameterType
            ? substitute(a->u.u.baseType, &map) : a->u.u.baseType;
        if (!defer && !typeConformable(bound, s->u.a.typ))
        {
            printf
            (
                "ttyps are %d %d\n",
                a->u.u.baseType->ttyp,
                s->u.a.typ->ttyp
            );
            yyerror("invalid type parameterization");
        }
    }

    struct typeRecord* nt = newTypeRecord(first && first->ttyp == genericParameterType
                                          ? appliedType : resolvedType);
    nt->u.r.baseType = qt->u.q.baseType;
    nt->u.r.patterns = qt->u.q.qualifiers;
    nt->u.r.replacements = args;

    if (isRevisedGenericFunction(qt))
        return substitute(qt->u.q.baseType, nt);
    return nt;
}


/* Revised generics use invariant applications. Substitution is
   structural over signatures and actual arguments, never over a class's
   recursive member table. Legacy resolved types retain their old rules. */
static struct typeRecord* substitute(struct typeRecord* t, struct typeRecord* rt)
{
    if (!t) return 0;
    struct list* p = rt->u.r.patterns;
    struct list* q = rt->u.r.replacements;
    for (; p; p = p->next, q = q->next)
        if (t == (struct typeRecord*)p->value)
            return ((struct symbolRecord*)q->value)->u.a.typ;
    /* In particular, never expand a recursive legacy continuation
       signature that has no revised type parameter to substitute. */
    if (!usesGenericParameter(t)) return t;
    if (t->ttyp == functionType)
    {
        struct list* args = 0;
        for (p = t->u.f.argumentTypes; p; p = p->next)
        {
            struct symbolRecord* a = (struct symbolRecord*)p->value;
            struct symbolRecord* b = newSymbolRecord(a->name, a->styp);
            b->u.a = a->u.a;
            b->u.a.typ = substitute(a->u.a.typ, rt);
            args = newList((char*)b, args);
        }
        struct typeRecord* n = newFunctionType(reverse(args), substitute(t->u.f.returnType, rt));
        n->u.f.revisedSignature = 1;
        n->u.f.methodReceiver = t->u.f.methodReceiver;
        return n;
    }
    if (t->ttyp == qualifiedType && isRevisedGenericFunction(t))
    {
        struct typeRecord* n = newTypeRecord(qualifiedType);
        n->u.q = t->u.q;
        /* Fresh quantifier identities keep this specialization independent
           of the original declaration and of other class applications. */
        struct list* replacements = 0;
        struct list* qualifiers = 0;
        for (p = t->u.q.qualifiers; p; p = p->next)
        {
            struct typeRecord* formal = newTypeRecord(genericParameterType);
            qualifiers = newList((char*)formal, qualifiers);
            replacements = newTypelist(formal, byValue, replacements);
        }
        struct typeRecord alpha;
        alpha.ttyp = appliedType;
        alpha.u.r.patterns = t->u.q.qualifiers;
        alpha.u.r.replacements = reverse(replacements);
        n->u.q.qualifiers = reverse(qualifiers);
        for (p = t->u.q.qualifiers, q = n->u.q.qualifiers; p; p = p->next, q = q->next)
            ((struct typeRecord*)q->value)->u.u.baseType =
                substitute(substitute(((struct typeRecord*)p->value)->u.u.baseType, rt), &alpha);
        n->u.q.baseType = substitute(substitute(t->u.q.baseType, rt), &alpha);
        return n;
    }
    if (t->ttyp == appliedType || t->ttyp == resolvedType)
    {
        struct typeRecord* n = newTypeRecord(t->ttyp);
        n->u.r = t->u.r;
        struct list* args = 0;
        for (p = t->u.r.replacements; p; p = p->next)
        {
            struct symbolRecord* a = (struct symbolRecord*)p->value;
            struct symbolRecord* b = newSymbolRecord(a->name, a->styp);
            b->u.a = a->u.a;
            b->u.a.typ = substitute(a->u.a.typ, rt);
            args = newList((char*)b, args);
        }
        n->u.r.replacements = reverse(args);
        return n;
    }
    if (t->ttyp == fixedArrayType)
        return newFixedArrayType(t->u.array.lower, t->u.array.upper,
                                 substitute(t->u.array.element, rt));
    if (t->ttyp == constantType)
        return newConstantType(substitute(t->u.u.baseType, rt));
    return t;
}

/* Legacy continuation signatures may be cyclic. Walk only the current
   path and stop at a previously visited type. */
struct typeScanPath {
    struct typeRecord* type;
    const struct typeScanPath* previous;
};

static int scanGenericParameter(struct typeRecord* t, const struct typeScanPath* path)
{
    if (!t) return 0;
    for (const struct typeScanPath* p = path; p; p = p->previous)
        if (p->type == t) return 0;
    struct typeScanPath here = {t, path};
    if (t->ttyp == genericParameterType) return 1;
    if (t->ttyp == functionType)
    {
        if (scanGenericParameter(t->u.f.returnType, &here)) return 1;
        for (struct list* p = t->u.f.argumentTypes; p; p = p->next)
            if (scanGenericParameter(((struct symbolRecord*)p->value)->u.a.typ, &here)) return 1;
    }
    if (t->ttyp == appliedType || t->ttyp == resolvedType)
        for (struct list* p = t->u.r.replacements; p; p = p->next)
            if (scanGenericParameter(((struct symbolRecord*)p->value)->u.a.typ, &here)) return 1;
    if (isRevisedGenericFunction(t)) return 1;
    if (t->ttyp == constantType) return scanGenericParameter(t->u.u.baseType, &here);
    if (t->ttyp == fixedArrayType) return scanGenericParameter(t->u.array.element, &here);
    return 0;
}

int usesGenericParameter(struct typeRecord* t)
{
    return scanGenericParameter(t, 0);
}

struct typeRecord* revisedSelfType(struct typeRecord* cls)
{
    if (!cls->u.c.genericType) return cls;
    struct list* args = 0;
    for (struct list* p = cls->u.c.genericType->u.q.qualifiers; p; p = p->next)
        args = newTypelist((struct typeRecord*)p->value, byValue, args);
    return checkQualifications(cls->u.c.genericType, reverse(args));
}


struct typeRecord* fixResolvedType
(
    struct typeRecord* t,
    struct typeRecord* rt
)
{
    if ((t == 0) || (rt == 0))
    {
        return t;
    }
    else if (rt->ttyp == appliedType)
        return substitute(t, rt);
    else
    {
        struct list* p = rt->u.r.patterns;
        struct list* q = rt->u.r.replacements;

        for (; p; p = p->next, q = q->next)
        {
            struct typeRecord* pa = (struct typeRecord*) p->value;
            struct symbolRecord* qa = (struct symbolRecord*) q->value;

            if (t == pa)
            {
                return qa->u.a.typ;
            }
        }

        struct typeRecord* nt = newTypeRecord(resolvedType);
        nt->u.r.patterns = rt->u.r.patterns;
        nt->u.r.replacements = rt->u.r.replacements;
        nt->u.r.baseType = t;

        return nt;
    }
}


struct typeRecord* checkFunction(struct typeRecord* t)
{
    if (t->ttyp == functionType)
    {
        return t;
    }
    if (t->ttyp == resolvedType)
    {
        return checkFunction(t->u.r.baseType);
    }
    return 0;
}


struct symbolRecord* argumentNumber(struct typeRecord* t, int n)
{
    if (t->ttyp == functionType)
    {
        struct list* p;
        for (p = t->u.f.argumentTypes; n > 0; n--, p = p->next);

        return (struct symbolRecord*) p->value;
    }
    else if (t->ttyp == resolvedType)
    {
        struct symbolRecord* s = argumentNumber(t->u.r.baseType, n);
        struct symbolRecord* s2 = newSymbolRecord(s->name, s->styp);
        s2->u.a.location = s->u.a.location;
        s2->u.a.form = s->u.a.form;
        s2->u.a.typ = fixResolvedType(s->u.a.typ, t);

        return s2;
    }
    else
    {
        yyerror("argumentNumber impossible case");
        return 0;
    }
}


struct typeRecord* newTypeRecord(enum typeForms tt)
{
    struct typeRecord* t =
        (struct typeRecord*)malloc(sizeof(struct typeRecord));

    if (t == 0)
    {
        yyerror("out of memory");
    }

    t->ttyp = tt;

    switch(tt)
    {
        case functionType:
            t->u.f.argumentTypes = 0;
            t->u.f.returnType = 0;
            t->u.f.revisedSignature = 0;
            t->u.f.methodReceiver = 0;
            break;
        case classType:
            t->u.c.parent = 0;
            t->u.c.symbols = 0;
            t->u.c.staticTable = 0;
            t->u.c.enumeration = 0;
            t->u.c.revisedClass = 0;
            t->u.c.globalLocation = -1;
            t->u.c.genericType = 0;
            break;
        case qualifiedType:
            t->u.q.qualifiers = 0;
            t->u.q.baseType = 0;
            break;
        case unresolvedType:
            t->u.u.baseType = 0;
            break;
        default:
            break;
    };

    return t;
}


/* Bounds are inclusive and use native Leda integer widths. The storage
   allocator's size is the last zero-based slot, not the element count. */
struct typeRecord* newFixedArrayType(LedaInt low, LedaInt high,
                                     struct typeRecord* element)
{
    if (high < low) yyerror("invalid array bounds");
    LedaUInt last = (LedaUInt)high - (LedaUInt)low;
    if (last > INT_MAX || last > (LedaUInt)(INTPTR_MAX >> 2))
        yyerror("array bounds too large");
    int dimensions = 1;
    struct typeRecord* e = element;
    while (e->ttyp == fixedArrayType)
    {
        if (++dimensions > 64) yyerror("too many array dimensions");
        e = e->u.array.element;
    }
    if (e->ttyp != classType && e->ttyp != genericParameterType &&
        !(e->ttyp == appliedType && checkClass(e)))
        yyerror("fixed array element must be a class, generic parameter or fixed array");
    struct typeRecord* t = newTypeRecord(fixedArrayType);
    t->u.array.lower = low;
    t->u.array.upper = high;
    t->u.array.element = element;
    return t;
}


struct typeRecord* newFunctionType
(
    struct list* args,
    struct typeRecord* result
)
{
    struct typeRecord* t = newTypeRecord(functionType);
    t->u.f.argumentTypes = args;
    t->u.f.returnType = result;

    return t;
}


/* Keep the substitutions on both sides when checking a callback from
   a legacy generic class or function in strict CLEDA mode. */
static struct typeRecord* resolvedFunctionResult(struct typeRecord* t)
{
    if (t->ttyp == resolvedType)
        return fixResolvedType(resolvedFunctionResult(t->u.r.baseType), t);
    return t->u.f.returnType;
}

static int resolvedFunctionConformable(struct typeRecord* a, struct typeRecord* b)
{
    struct typeRecord* expected = checkFunction(a);
    struct typeRecord* actual = checkFunction(b);
    if (!expected || !actual) return 0;
    int n = length(expected->u.f.argumentTypes);
    if (n != length(actual->u.f.argumentTypes) ||
        !typeConformable(resolvedFunctionResult(a), resolvedFunctionResult(b)))
        return 0;
    for (int i = 0; i < n; ++i)
    {
        struct symbolRecord* pa = argumentNumber(a, i);
        struct symbolRecord* qa = argumentNumber(b, i);
        if (pa->u.a.form != qa->u.a.form ||
            !typeConformable(qa->u.a.typ, pa->u.a.typ))
            return 0;
        if ((pa->u.a.form == byReference ||
             (expected->u.f.methodReceiver && i == n-1)) &&
            !typeConformable(pa->u.a.typ, qa->u.a.typ))
            return 0;
        if (expected->u.f.methodReceiver && i == n-1 && pa->u.a.form != byValue)
            return 0;
    }
    return 1;
}

static int functionTypeConformable
(
    struct typeRecord* a,
    struct typeRecord* b
)
{
    if (clpSource() && b->ttyp == resolvedType)
        return resolvedFunctionConformable(a, b);

    // Safety check, make sure both a and b are function types
    if (a->ttyp != functionType)
    {
        yyerror("failure of safety check in functionTypeConformable");
    }

    struct list* p = a->u.f.argumentTypes;

    // Check return types and argument lengths
    if (b->ttyp == functionType)
    {
        if (! typeConformable(a->u.f.returnType, b->u.f.returnType))
        {
            return 0;
        }
        if (length(p) != length(b->u.f.argumentTypes))
        {
            return 0;
        }
    }
    else if (b->ttyp == resolvedType)
    {
        struct typeRecord* rt = checkFunction(b);
        if (rt == 0)
        {
            return 0;
        }
        if (a == rt)    // If they match exactly, don't bother
        {
            return 1;
        }
        if
        (
           !typeConformable
            (
                a->u.f.returnType,
                fixResolvedType(rt->u.f.returnType, b)
            )
        )
        {
            return 0;
        }
        if (length(p) != length(rt->u.f.argumentTypes))
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }

    // Revised signatures are contravariant in value/name arguments and
    // invariant in reference arguments. Preserve legacy library rules.
    struct typeRecord* actual = checkFunction(b);
    int strict = clpSource() || a->u.f.revisedSignature || usesGenericParameter(a) ||
        actual->u.f.revisedSignature || usesGenericParameter(b);
    // Finally make sure argument lists match
    for (int i = 0; p; p = p->next, i++ )
    {
        struct symbolRecord* pa = (struct symbolRecord*)p->value;
        struct symbolRecord* qa = argumentNumber(b, i);
        if (pa->u.a.form != qa->u.a.form)
        {
            return 0;
        }
        if (a->u.f.methodReceiver && !p->next)
        {
            // §6.1.1: the receiver is the declaring class, not merely
            // a compatible parameter. The signature list is reversed.
            if (pa->u.a.form != byValue ||
                !typeConformable(pa->u.a.typ, qa->u.a.typ) ||
                !typeConformable(qa->u.a.typ, pa->u.a.typ))
                return 0;
        }
        else if (strict)
        {
            if (!typeConformable(qa->u.a.typ, pa->u.a.typ) ||
                (pa->u.a.form == byReference && !typeConformable(pa->u.a.typ, qa->u.a.typ)))
                return 0;
        }
        else if (!typeConformable(pa->u.a.typ, qa->u.a.typ))
            return 0;
    }

    // Everything seems to fit, lets go!
    return 1;
}


/* Alpha-rename the candidate's quantifiers to the expected signature.
   Bounds must match; never erase the type parameters when overriding. */
static struct list* alphaArguments(struct list* formals)
{
    struct list* args = 0;
    for (; formals; formals = formals->next)
        args = newTypelist((struct typeRecord*)formals->value, byValue, args);
    return reverse(args);
}

int genericBoundsMatch(struct list* expected, struct list* candidate)
{
    if (length(expected) != length(candidate)) return 0;
    struct typeRecord map;
    map.ttyp = appliedType;
    map.u.r.patterns = candidate;
    map.u.r.replacements = alphaArguments(expected);
    for (; expected; expected = expected->next, candidate = candidate->next)
    {
        struct typeRecord* x = ((struct typeRecord*)expected->value)->u.u.baseType;
        struct typeRecord* y = substitute(((struct typeRecord*)candidate->value)->u.u.baseType, &map);
        if (!typeConformable(x, y) || !typeConformable(y, x)) return 0;
    }
    return 1;
}

static struct typeRecord* alignGenericSignature(struct typeRecord* a, struct typeRecord* b)
{
    if (!isRevisedGenericFunction(a) || !isRevisedGenericFunction(b) ||
        !genericBoundsMatch(a->u.q.qualifiers, b->u.q.qualifiers)) return 0;
    struct typeRecord map;
    map.ttyp = appliedType;
    map.u.r.patterns = b->u.q.qualifiers;
    map.u.r.replacements = alphaArguments(a->u.q.qualifiers);
    return substitute(b->u.q.baseType, &map);
}

/* Check nested callbacks with revised variance, not the legacy
   covariant-argument rule. Identical types also terminate recursive
   standard-library signatures without expanding them. */
static int revisedOverrideType(struct typeRecord* expected, struct typeRecord* replacement)
{
    if (expected == replacement) return 1;
    if (expected && replacement &&
        (expected->ttyp == functionType || isRevisedGenericFunction(expected)) &&
        (replacement->ttyp == functionType || isRevisedGenericFunction(replacement)))
        return revisedMethodOverride(expected, replacement);
    return typeConformable(expected, replacement);
}

/* The inherited slot has the caller's signature. The replacement accepts
   at least those value/name arguments and returns a conformable result.
   Keep the reference ABI and deterministic/relational Boolean ABI exact. */
int revisedMethodOverride(struct typeRecord* expected, struct typeRecord* replacement)
{
    if (isRevisedGenericFunction(expected) || isRevisedGenericFunction(replacement))
    {
        replacement = alignGenericSignature(expected, replacement);
        if (!replacement) return 0;
        expected = expected->u.q.baseType;
    }
    if (expected->ttyp != functionType || replacement->ttyp != functionType) return 0;
    struct typeRecord* a = expected->u.f.returnType;
    struct typeRecord* b = replacement->u.f.returnType;
    if ((a == booleanType) != (b == booleanType) ||
        (a == relationType) != (b == relationType) ||
        !revisedOverrideType(a, b)) return 0;
    struct list* p = expected->u.f.argumentTypes;
    struct list* q = replacement->u.f.argumentTypes;
    for (; p && q; p = p->next, q = q->next)
    {
        struct symbolRecord* x = (struct symbolRecord*)p->value;
        struct symbolRecord* y = (struct symbolRecord*)q->value;
        if (x->u.a.form != y->u.a.form ||
            !revisedOverrideType(y->u.a.typ, x->u.a.typ) ||
            (x->u.a.form == byReference && !revisedOverrideType(x->u.a.typ, y->u.a.typ)))
            return 0;
    }
    return !p && !q;
}

int typeConformable(struct typeRecord* a, struct typeRecord* b)
{
    if (a == b) return 1;
    if ((a == 0) || (b == 0)) return 0;
    if (b == undefinedType) return 1; // NIL is polymorphic

    // If the right is a constant, check base
    if (b->ttyp == constantType)
    {
        return typeConformable(a, b->u.u.baseType);
    }

    /* Polymorphic closure assignments preserve quantifiers and signatures. */
    if (isRevisedGenericFunction(a) || isRevisedGenericFunction(b))
    {
        struct typeRecord* sig = alignGenericSignature(a, b);
        return sig && typeConformable(a->u.q.baseType, sig) &&
               typeConformable(sig, a->u.q.baseType);
    }

    /* A formal is not its bound: the bound may be used for reads, but a
       different value cannot be assigned to an unknown actual type. */
    if (b->ttyp == genericParameterType)
        return typeConformable(a, b->u.u.baseType);
    if (a->ttyp == genericParameterType) return 0;

    if (a->ttyp == appliedType || b->ttyp == appliedType)
    {
        if (a->ttyp == appliedType && b->ttyp == appliedType &&
            a->u.r.baseType == b->u.r.baseType)
        {
            struct list* p = a->u.r.replacements;
            struct list* q = b->u.r.replacements;
            for (; p && q; p = p->next, q = q->next)
            {
                struct typeRecord* x = ((struct symbolRecord*)p->value)->u.a.typ;
                struct typeRecord* y = ((struct symbolRecord*)q->value)->u.a.typ;
                if (!typeConformable(x,y) || !typeConformable(y,x)) return 0;
            }
            return !p && !q;
        }
        struct typeRecord* cls = b->ttyp == appliedType ? b->u.r.baseType : b;
        if (cls->ttyp != classType || !cls->u.c.parent || cls->u.c.parent == cls)
            return 0;
        /* Do not discard actual arguments even while walking inheritance. */
        struct typeRecord* parent = b->ttyp == appliedType
            ? substitute(cls->u.c.parent, b) : cls->u.c.parent;
        return typeConformable(a, parent);
    }

    // With unresolved types can only check the base
    if (a->ttyp == unresolvedType)
    {
        return typeConformable(a->u.u.baseType, b);
    }
    if (b->ttyp == unresolvedType)
    {
        return typeConformable(a, b->u.u.baseType);
    }

    // printf("typeConformable types %d %d\n", a->ttyp, b->ttyp);
    switch(a->ttyp)
    {
        case functionType:
            // if (b->ttyp == resolvedType)
            //    return typeConformable(a, b->u.r.baseType);
            return functionTypeConformable(a, b);

        case classType:
            if (b->ttyp == functionType)
            {
                // Compatible only with object
                if (a == objectType) return 1;
                return 0;
            }
            if (b->ttyp == classDefType)
            {
                if (a == ClassType) return 1;
            }
            if (b->ttyp == classType)
            {
                if (a == b) return 1;
                if (b == b->u.c.parent) return 0;
                return typeConformable(a, b->u.c.parent);
            }
            else if (b->ttyp == qualifiedType)
            {
                return typeConformable(a, b->u.q.baseType);
            }
            else if (b->ttyp == resolvedType)
            {
                return typeConformable(a, b->u.r.baseType);
            }
            break;

        case qualifiedType:
            return typeConformable(a->u.q.baseType, b);

        case resolvedType:
            if (clpSource() && checkFunction(a))
                return resolvedFunctionConformable(a, b);
            // Preserve legacy nominal conformance.
            return typeConformable(a->u.r.baseType, b);

        case fixedArrayType:
            /* Mutable element slots are invariant, and the declared bounds
               are part of the type. Aliases share the same type record. */
            return b->ttyp == fixedArrayType &&
                a->u.array.lower == b->u.array.lower &&
                a->u.array.upper == b->u.array.upper &&
                typeConformable(a->u.array.element, b->u.array.element) &&
                typeConformable(b->u.array.element, a->u.array.element);

        case constantType:
            return 0;

        default:
            return 0;
    }

    return 0;
}


static struct typeRecord* makeQualifiedType
(
    struct symbolTableRecord* syms,
    struct list* qualifiers,
    struct typeRecord* t, int revised
)
{
    struct typeRecord* q = newTypeRecord(qualifiedType);
    q->u.q.baseType = t;

    // Put each type name into symbol table
    // Also make sure there aren't any storage modifiers
    struct list* ql = 0;
    for (struct list* p = qualifiers; p; p = p->next)
    {
        struct argumentRecord* a = (struct argumentRecord*) p->value;
        if (a->stform != byValue)
        {
            yyerror("type parameters cannot have name or reference form");
        }

        // Now make a new type record
        if (revised && lookupLocal(syms, a->name))
            yyerror("duplicate type parameter");
        struct typeRecord* nt = revised ? a->theType : newTypeRecord(unresolvedType);
        if (!revised) nt->u.u.baseType = a->theType;
        struct symbolRecord* ns = newSymbolRecord(a->name, typeSymbol);
        ns->u.t.typ = nt;
        addNewSymbol(syms, ns);
        ql = newList((char*) nt, ql);
    }

    q->u.q.qualifiers = reverse(ql);
    if (t->ttyp == classType && t->u.c.revisedClass)
        t->u.c.genericType = q;
    return q;
}


struct typeRecord* newQualifiedType(struct symbolTableRecord* syms,
                                    struct list* qualifiers, struct typeRecord* t)
{
    return makeQualifiedType(syms, qualifiers, t,
                             t->ttyp == classType && t->u.c.revisedClass);
}

struct typeRecord* newRevisedQualifiedType(struct symbolTableRecord* syms,
                                           struct list* qualifiers, struct typeRecord* t)
{
    t->u.f.revisedSignature = 1;
    return makeQualifiedType(syms, qualifiers, t, 1);
}

struct list* newTypelist
(
    struct typeRecord* t,
    enum forms stform,
    struct list* old
)
{
    struct symbolRecord* s = newSymbolRecord(0, argumentSymbol);
    s->u.a.location = 0;
    s->u.a.typ = t;
    s->u.a.form = stform;

    return newList((char*) s, old);
}


// -----------------------------------------------------------------------------
