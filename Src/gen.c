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
/// Title: Code generation routines for the leda interpreter
// -----------------------------------------------------------------------------

#include "lc.h"
#include "interp.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern int linenumber;
extern char* fileName;


static struct expressionRecord* genOffset
(
    struct expressionRecord* base,
    int i,
    struct symbolRecord* s,
    struct typeRecord* t
);


struct statementRecord* newStatement(enum statements st)
{
    struct statementRecord* s =
        (struct statementRecord*) malloc(sizeof(struct statementRecord));

    if (s == 0)
    {
        yyerror("out of memory");
    }

    s->fileName = fileName;
    s->lineNumber = linenumber;
    s->statementType = st;
    s->next = 0;

    return s;
}


struct statementRecord* genExpressionStatement(struct expressionRecord* e)
{
    if (e->resultType != 0)
    {
        yyerror("expression statement with nonzero return type");
    }

    struct statementRecord* s = newStatement(expressionStatement);
    s->u.r.e = e;

    return s;
}


struct statementRecord* genAssignmentStatement
(
    struct expressionRecord* left,
    struct expressionRecord* right
)
{
    if (left->resultType->ttyp == constantType)
    {
        yyerror("cannot assign to a constant value");
    }

    if (!typeConformable(left->resultType, right->resultType))
    {
        printf("type types %d %d\n",
        left->resultType->ttyp, right->resultType->ttyp);
        yyerror("assignment types are not conformable");
    }

    return genExpressionStatement(genAssignment(left, right));
}


static int canMakeIntoTailCall
(
    struct expressionRecord* e,
    struct typeRecord* t
)
{
    // Expression must be function call
    if (e->operator != doFunctionCall)
    {
        return 0;
    }

    // There must be only one argument
    if (length(e->u.f.args) != 1)
    {
        return 0;
    }

    // There must be only one argument in current context
    if (length(t->u.f.argumentTypes) != 1)
    {
        return 0;
    }

    // The one argument must be the same as current argument
    e = (struct expressionRecord*) e->u.f.args->value;
    if (e->operator != getOffset)
    {
        return 0;
    }

    if (e->u.o.base->operator != getCurrentContext)
    {
        return 0;
    }

    if (e->u.o.location != 4)
    {
        return 0;
    }

    // OK, we can do it!
    return 1;
}


struct statementRecord* genReturnStatement
(
    struct symbolTableRecord* syms,
    struct expressionRecord* e
)
{
    struct statementRecord* s = newStatement(returnStatement);

    // Need to check that type matches declared return type
    if (syms->ttype != functionTable)
    {
        yyerror("return statement not inside of function");
    }

    struct typeRecord* t = syms->definingType->u.f.returnType;
    if (t)
    {
        if (!e) yyerror("return value required");
        if (clpSource() && typeConformable(relationType, t))
            e = clpGoal(syms, e);
        // See if a boolean should convert to a relation
        if
        (
            typeConformable(relationType, t) &&
            typeConformable(booleanType, e->resultType)
        )
        {
            e = relationCheck(syms, e);
        }
        // or vice versa
        else if
        (
            typeConformable(booleanType, t) &&
            typeConformable(relationType, e->resultType)
        )
        {
            e = clpBooleanCheck(syms, e);
        }

        if (!typeConformable(t, e->resultType))
        {
            yyerror("return type does not match function definition");
        }
    }
    else if (e)
    {
        yyerror("return expression from within function with no return type");
    }

    s->u.r.e = e;
    if (e && canMakeIntoTailCall(e, syms->definingType))
    {
        s->statementType = tailCall;
    }

    return s;
}

struct statementRecord* genConditionalStatement
(
    int ln,
    struct expressionRecord* e,
    struct statementRecord* tpf,
    struct statementRecord* tpl,
    struct statementRecord* fpf,
    struct statementRecord* fpl,
    struct statementRecord* nt
)
{
    struct statementRecord* s = newStatement(conditionalStatement);
    s->lineNumber = ln;

    // Check that expression return type is boolean
    // if (e->resultType != booleanType)
    //     yyerror("conditional statement must have boolean type");

    // Fill in the statement fields
    s->u.c.expr = e;
    s->next = tpf;
    tpl->next = nt;
    if (fpf) // If there is a false part
    {
        s->u.c.falsePart = fpf;
        fpl->next = nt;
    }
    else // If there is no false part
    {
        s->u.c.falsePart = nt;
    }

    return s;
}


struct statementRecord* genWhileStatement
(
    int ln,
    struct expressionRecord* e,
    struct statementRecord* stateFirst,
    struct statementRecord* stateLast,
    struct statementRecord* nullState
)
{
    struct statementRecord* s =
        genConditionalStatement(ln, e, stateFirst, stateLast, 0, 0, nullState);
    // Make next on statement go back to first
    stateLast->next = s;

    return s;
}

/* Allocate each dimension in the runtime; no code expansion proportional
   to the number of array elements. All leaves begin undefined. */
static struct expressionRecord* fixedArrayInitializer(struct typeRecord* t)
{
    struct list* sizes = 0;
    for (struct typeRecord* a = t; a->ttyp == fixedArrayType; a = a->u.array.element)
    {
        LedaUInt last = (LedaUInt)a->u.array.upper - (LedaUInt)a->u.array.lower;
        sizes = newList((char*)integerConstant((LedaInt)last), sizes);
    }
    struct expressionRecord* e = newExpression(doSpecialCall);
    e->u.c.index = fixedArrayAllocate;
    e->u.c.args = reverse(sizes);
    e->resultType = t;
    return e;
}

struct expressionRecord* generateFixedArrayReference(struct expressionRecord* base,
                                                      struct expressionRecord* index)
{
    struct typeRecord* t = base->resultType;
    if (t && t->ttyp == constantType) t = t->u.u.baseType;
    if (!t || t->ttyp != fixedArrayType)
        yyerror("subscript on non-fixed-array expression");
    if (!typeConformable(integerType, index->resultType))
        yyerror("array index must be integer");
    struct expressionRecord* ref = newExpression(doSpecialCall);
    ref->u.c.index = fixedArrayReference;
    ref->u.c.args = newList((char*)base, newList((char*)index,
                 newList((char*)integerConstant(t->u.array.lower), 0)));
    struct expressionRecord* e = newExpression(evalReference);
    e->u.o.base = ref;
    e->u.o.symbol = "array element";
    e->resultType = t->u.array.element;
    return e;
}

struct statementRecord* genBody
(
    struct symbolTableRecord* syms,
    struct statementRecord* code
)
{
    // Make base for constants
    struct expressionRecord* base = newExpression(getCurrentContext);
    if (syms->ttype == functionTable)
    {
        base = genOffset(base, 3, 0, 0);
    }

    // Make all the constants into assignment statements
    for (struct list* p = syms->firstSymbol; p; p = p->next)
    {
        struct symbolRecord* sym = (struct symbolRecord*) p->value;
        if (sym->styp == constSymbol && !sym->programScope)
        {
            struct statementRecord* st = genAssignmentStatement
            (
                genOffset(base,
                sym->u.s.location, 0,
                sym->u.s.val->resultType),
                sym->u.s.val
            );
            st->lineNumber = sym->u.s.lineNumber;
            st->next = code;
            code = st;
        }
        else if (sym->styp == varSymbol && sym->u.v.typ->ttyp == fixedArrayType)
        {
            struct statementRecord* st = genAssignmentStatement(
                genOffset(base, sym->u.v.location, sym, sym->u.v.typ),
                fixedArrayInitializer(sym->u.v.typ));
            st->next = code;
            code = st;
        }
    }

    /* Each declaration owns a hidden, traced global binding. Class tables
       contain static references to that binding, including inherited aliases.
       Allocate shared fixed arrays before user constants can read them. */
    if (syms->ttype == globals)
        for (struct list* p = syms->firstSymbol; p; p = p->next)
        {
            struct symbolRecord* cls = (struct symbolRecord*)p->value;
            if (cls->styp != classDefSymbol) continue;
            struct typeRecord* t = checkClass(cls->u.c.typ);
            if (!t || !t->u.c.symbols) continue;
            for (struct list* q = t->u.c.symbols->u.c.methodTable; q; q = q->next)
            {
                struct symbolRecord* member = (struct symbolRecord*)q->value;
                if (member->styp != sharedSymbol ||
                    member->u.shared.ownerLocation != cls->u.c.location ||
                    member->u.shared.typ->ttyp != fixedArrayType) continue;
                struct statementRecord* init = genAssignmentStatement(
                    genOffset(base, member->u.shared.storageLocation, member,
                              member->u.shared.typ),
                    fixedArrayInitializer(member->u.shared.typ));
                init->next = code;
                code = init;
            }
        }

    // Then make the local statement
    struct statementRecord* s = newStatement(makeLocalsStatement);
    s->u.k.size = syms->size;
    s->next = code;

    return s;
}


// -----------------------------------------------------------------------------
/// Expressions
// -----------------------------------------------------------------------------

static struct expressionRecord* getCC = 0;

struct expressionRecord* newExpression(enum instructions opcode)
{
    if ((opcode == getCurrentContext) && (getCC != 0))
    {
        return getCC;
    }

    struct expressionRecord* e =
        (struct expressionRecord*)calloc(1, sizeof(struct expressionRecord));
    if (e == 0)
    {
        yyerror("out of memory\n");
    }
    e->operator = opcode;
    e->resultType = 0;
    if (opcode == getCurrentContext)
    {
        getCC = e;
    }

    return e;
}


struct expressionRecord* integerConstant(LedaInt v)
{
    struct expressionRecord* e = newExpression(genIntegerConstant);
    e->u.i.value = v;
    e->resultType = integerType;

    return e;
}


struct expressionRecord* characterConstant(LedaInt v)
{
    if (!characterType->u.c.symbols) yyerror("character literals require the standard library");
    struct expressionRecord* e = newExpression(genCharacterConstant);
    e->u.i.value = v;
    e->resultType = characterType;
    return e;
}


struct expressionRecord* stringConstant(char* s)
{
    struct expressionRecord* e = newExpression(genStringConstant);
    e->u.s.value = s;
    e->resultType = stringType;

    return e;
}


struct expressionRecord* realConstant(LedaReal v)
{
    struct expressionRecord* e = newExpression(genRealConstant);
    e->u.r.value = v;
    e->resultType = realType;

    return e;
}

static struct expressionRecord* genOffset
(
    struct expressionRecord* base,
    int i,
    struct symbolRecord* s,
    struct typeRecord* t
)
{
    struct expressionRecord* e = newExpression(getOffset);
    e->u.o.base = base;
    e->u.o.location = i;
    if (s)
    {
        e->u.o.symbol = s->name;
    }
    else
    {
        e->u.o.symbol = 0;
    }
    e->resultType = t;

    return e;
}


static struct expressionRecord* genFromSymbol
(
    struct expressionRecord* base,
    struct symbolRecord* s,
    int isFunctionTable,
    int isGlobals
)
{
    struct expressionRecord* e = 0;

    switch(s->styp)
    {
        case varSymbol:
            if (isFunctionTable)
            {
                e = genOffset(genOffset(base, 3, 0, 0),
                s->u.v.location, s, s->u.v.typ);
            }
            else
            {
                e = genOffset(base,
                s->u.v.location, s, s->u.v.typ);
                if (isGlobals)
                {
                    e->operator = getGlobalOffset;
                }
            }
            break;

        case functionSymbol:
            e = newExpression(makeClosure);
            e->u.l.context = base;
            e->u.l.code = s->u.f.code;
            e->resultType = s->u.f.typ;
            break;

        case argumentSymbol:
            e = genOffset(base, s->u.a.location, s, s->u.a.typ);
            if (s->u.a.form == byName)
            {
                struct expressionRecord* f = newExpression(evalThunk);
                f->u.o.base = e;
                f->u.o.symbol = s->name;
                f->resultType = s->u.a.typ;
                e = f;
            }
            else if (s->u.a.form == byReference)
            {
                struct expressionRecord* f = newExpression(evalReference);
                f->u.o.base = e;
                f->u.o.symbol = s->name;
                f->resultType = s->u.a.typ;
                e = f;
            }
            break;

        case classDefSymbol:
            e = genOffset(base, s->u.c.location, 0, 0);
            struct typeRecord* t = s->u.c.typ;

            e->resultType = newTypeRecord(classDefType);

            if (t->ttyp == qualifiedType)
            {
                struct typeRecord* nt;
                if (t->u.q.baseType->ttyp != classType)
                {
                    yyerror("confusing case in class instance building");
                }
                nt = newTypeRecord(qualifiedType);
                nt->u.q.qualifiers = t->u.q.qualifiers;
                nt->u.q.baseType = e->resultType;
                nt->u.q.baseType->u.q.baseType = t->u.q.baseType->u.c.revisedClass
                    ? t->u.q.baseType : t;
                e->resultType = nt;
            }
            else
            {
                // Simple class def type
                e->resultType->u.q.baseType = t;
            }
            break;

        case constSymbol:
            if (isFunctionTable)
            {
                e = genOffset
                (
                    genOffset(base, 3, 0, 0),
                    s->u.s.location,
                    s,
                    s->u.s.typ
                );
            }
            else
            {
                e = genOffset(base,
                s->u.s.location, s, s->u.s.typ);
                //if (isGlobals)
                //  e->operator = getGlobalOffset;
            }
            break;

        default:
            printf("symbol type is %d\n", s->styp);
            yyerror("Compiler error: unimplemented symbol type");
    }

    return e;
}


static int tempCount = 0;

static struct expressionRecord* generateTemporary
(
    struct symbolTableRecord* syms,
    struct typeRecord* t
)
{
    char name[100];
    sprintf(name, "Leda_temporary_%d",  tempCount++);

    int program = syms->ttype == globals;
    return genFromSymbol
    (
        newExpression(getCurrentContext),
        addVariable(syms, newString(name), t),
        !program,
        program
    );
}


struct expressionRecord* lookupFunction
(
    struct symbolTableRecord* syms,
    char* name
)
{
    struct expressionRecord* e = lookupIdentifier(syms, name);
    if (e->resultType->ttyp != functionType)
    {
        yyserror("expecting function for symbol %s", name);
    }

    return e;
}

static struct expressionRecord* makeMethodIntoFunction
(
    struct typeRecord* ct,
    char* fieldName
)
{
    struct typeRecord* bt = checkClass(ct);

    if (bt == 0)    // See if it is a class
    {
        return 0;
    }

    // Now find the method in the table
    for (struct list* p = bt->u.c.symbols->u.c.methodTable; p; p = p->next)
    {
        struct symbolRecord* s = (struct symbolRecord*) p->value;
        if (strcmp(fieldName, s->name) == 0)
        {
            if (s->styp != functionSymbol)
            {
                return 0;
            }
            struct typeRecord* t = s->u.f.typ;
            int i = 4 + length(t->u.f.argumentTypes);
            struct expressionRecord* f = newExpression(getOffset);
            f->u.o.location = i;
            f->u.o.base = newExpression(getCurrentContext);
            f->u.o.symbol = 0;
            struct expressionRecord* e = newExpression(makeClosure);
            e->u.l.context = f;
            e->u.l.code = s->u.f.code;
            f = newExpression(doFunctionCall);
            f->u.f.fun = e;
            f->u.f.symbol = s->name;
            // Make arg list
            struct list* args = 0;
            struct list* p2 = 0;
            struct list* q;
            for (p = t->u.f.argumentTypes; p; p = p->next)
            {
                struct expressionRecord* g = newExpression(getOffset);
                g->u.o.base = newExpression(getCurrentContext);
                g->u.o.location = --i;
                g->u.o.symbol = 0;
                args = newList((char*) g, args);
                if (p2 == 0)
                {
                    p2 = q = newList((char*) p->value, 0);
                }
                else
                {
                    q->next = newList((char*) p->value, 0);
                    q = q->next;
                }
            }
            f->u.f.args = args;
            struct statementRecord* st = newStatement(returnStatement);
            st->u.r.e = f;
            e = newExpression(makeClosure);
            e->u.l.context = newExpression(getCurrentContext);
            e->u.l.code = st;
            // Now fix up the type description
            struct typeRecord* nt = newTypeRecord(functionType);
            nt->u.f.returnType = t->u.f.returnType;
            s = newSymbolRecord(0, argumentSymbol);
            s->u.a.form = byValue;
            s->u.a.typ = bt;
            // Add new argument to argument list
            // of course it has to be at the end!
            if (p2 == 0)
            {
                p2 = newList((char*) s, 0);
            }
            else
            {
                q->next = newList((char*) s, 0);
            }
            nt->u.f.argumentTypes = p2;
            e->resultType = nt;

            return e;
        }
    }
    return 0;
}


/* Both static class-qualified and virtual object-selected method values
   have an explicit first receiver argument. The virtual wrapper looks up
   the slot on that argument, never on the object used for selection. */
static struct expressionRecord* methodFunction(struct typeRecord* receiver,
    struct typeRecord* sig, char* name, int slotNumber,
    struct statementRecord* code, int virtualDispatch)
{
    int constant = sig->ttyp == constantType;
    if (constant) sig = sig->u.u.baseType;
    int generic = isRevisedGenericFunction(sig);
    struct typeRecord* bodySig = generic ? sig->u.q.baseType : sig;
    if (bodySig->ttyp != functionType)
        yyerror("unsupported method function signature");

    int slot = 4 + length(bodySig->u.f.argumentTypes);
    struct expressionRecord* self =
        genOffset(newExpression(getCurrentContext), slot, 0, receiver);
    struct expressionRecord* target;
    if (virtualDispatch)
    {
        target = newExpression(makeMethodContext);
        target->u.o.base = self;
        target->u.o.location = slotNumber;
        target->u.o.symbol = name;
    }
    else
    {
        target = newExpression(makeClosure);
        target->u.l.context = self;
        target->u.l.code = code;
        target->u.l.functionName = name;
    }
    target->resultType = bodySig;

    struct list* args = 0;
    struct list* signature = 0;
    for (struct list* p = bodySig->u.f.argumentTypes; p; p = p->next)
    {
        struct symbolRecord* a = (struct symbolRecord*)p->value;
        struct expressionRecord* arg = genOffset(newExpression(getCurrentContext),
            --slot, 0, a->u.a.form == byValue ? a->u.a.typ : 0);
        args = newList((char*)arg, args);
        signature = newList(p->value, signature);
    }
    struct expressionRecord* call = newExpression(doFunctionCall);
    call->u.f.fun = target;
    call->u.f.symbol = name;
    call->u.f.args = args;
    call->resultType = bodySig->u.f.returnType;
    struct statementRecord* body = newStatement(returnStatement);
    body->u.r.e = call;

    /* The compiler's signature list is in reverse source order. */
    struct typeRecord* result = newFunctionType(
        reverse(newTypelist(receiver, byValue, signature)), bodySig->u.f.returnType);
    result->u.f.revisedSignature = 1;
    if (generic)
    {
        struct typeRecord* q = newTypeRecord(qualifiedType);
        q->u.q = sig->u.q;
        q->u.q.baseType = result;
        result = q;
    }
    struct expressionRecord* wrapper = newExpression(makeClosure);
    wrapper->u.l.context = newExpression(getCurrentContext);
    wrapper->u.l.code = body;
    wrapper->u.l.functionName = name;
    wrapper->resultType = constant ? newConstantType(result) : result;
    return wrapper;
}

/* Class qualification fixes the implementation, including explicit
   parent calls. Keep method quantifiers after specializing class ones. */
static struct expressionRecord* revisedMethodFunction(struct typeRecord* receiver,
    struct symbolRecord* method)
{
    return methodFunction(receiver, fixResolvedType(method->u.f.typ,
        receiver->ttyp == appliedType ? receiver : 0), method->name,
        method->u.f.location, method->u.f.code, 0);
}

/* Only revised-class method selections change meaning. Legacy class
   selections continue to produce their original bound closures.
   Instance fields, including method-valued fields, are already values. */
static struct expressionRecord* coerceSelectedMethod(struct expressionRecord* e)
{
    if (!clpSource() || e->operator != makeMethodContext) return e;
    struct expressionRecord* base = e->u.o.base;
    struct typeRecord* receiver = base->resultType;
    while (receiver && (receiver->ttyp == constantType ||
           receiver->ttyp == genericParameterType || receiver->ttyp == unresolvedType))
        receiver = receiver->u.u.baseType;
    struct typeRecord* cls = receiver ? checkClass(receiver) : 0;
    if (!cls || !cls->u.c.revisedClass) return e;
    if (receiver == cls) receiver = revisedSelfType(cls);

    struct expressionRecord* wrapper = methodFunction(receiver, e->resultType,
        e->u.o.symbol, e->u.o.location, 0, 1);
    /* Preserve evaluation of an explicit selector expression, without
       retaining it or consulting its runtime method table. */
    struct expressionRecord* comma = newExpression(commaOp);
    comma->u.a.left = base;
    comma->u.a.right = wrapper;
    comma->resultType = wrapper->resultType;
    return comma;
}

/* Recover the exact instance type from an applied class expression.
   Unapplied generic class names have no usable receiver signature. */
static struct typeRecord* qualifiedReceiver(struct typeRecord* t)
{
    if (t->ttyp == classDefType)
    {
        struct typeRecord* cls = checkClass(t->u.q.baseType);
        if (cls && cls->u.c.revisedClass && !cls->u.c.genericType) return cls;
    }
    if (t->ttyp == appliedType && t->u.r.baseType->ttyp == classDefType)
    {
        struct typeRecord* result = newTypeRecord(appliedType);
        result->u.r = t->u.r;
        result->u.r.baseType = t->u.r.baseType->u.q.baseType;
        return result;
    }
    return 0;
}

struct expressionRecord* lookupField
(
    struct expressionRecord* base,
    struct typeRecord* t,
    char* fieldName
)
{
    if (base == 0)
    {
        yyerror("Compiler error: looking up field in zero base");
    }

    if (t == 0)
    {
        yyerror("Compiler error: expression with no result type");
    }

    if (t->ttyp == constantType)
    {
        struct expressionRecord* e =
            lookupField(base, t->u.u.baseType, fieldName);
        if (e)
        {
            // e->resultType = newConstantType(e->resultType);
            return e;
        }

        return 0;
    }

    struct typeRecord* receiver = qualifiedReceiver(t);
    if (receiver)
    {
        struct typeRecord* cls = checkClass(receiver);
        struct symbolRecord* m = lookupLocal(cls->u.c.symbols, fieldName);
        if (m && m->styp == functionSymbol)
            return revisedMethodFunction(receiver, m);
        if (m && m->styp == sharedSymbol)
        {
            if (m->u.shared.ownerLocation != cls->u.c.globalLocation)
                yyerror("inherited shared variable requires its declaring class");
            struct expressionRecord* e = newExpression(evalReference);
            e->u.o.base = genOffset(base, m->u.shared.location, m, 0);
            e->u.o.symbol = m->name;
            e->resultType = m->u.shared.typ;
            return e;
        }
        return 0;
    }

    if (t->ttyp == resolvedType || t->ttyp == appliedType)
    {
        struct expressionRecord* e =
            lookupField(base, t->u.r.baseType, fieldName);
        if (e)  // Fix up qualified types
        {
            e->resultType = fixResolvedType(e->resultType, t);
            return e;
        }
    }
    else if (t->ttyp == classType)
    {
        // First search instance table
        for (struct list* p = t->u.c.symbols->firstSymbol; p; p=p->next)
        {
            struct symbolRecord* s = (struct symbolRecord*) p->value;
            if (strcmp(fieldName, s->name) == 0)
            {
                return genFromSymbol(base, s, 0, 0);
            }
        }

        // Next try methods table
        for (struct list* p = t->u.c.symbols->u.c.methodTable; p; p=p->next)
        {
            struct symbolRecord* s = (struct symbolRecord*) p->value;
            if (strcmp(fieldName, s->name) == 0)
            {
                if (s->styp == functionSymbol)
                {
                    struct expressionRecord* e =
                        newExpression(makeMethodContext);
                    e->u.o.base = base;
                    e->u.o.location = s->u.f.location;
                    e->u.o.symbol = s->name;
                    e->resultType = s->u.f.typ;
                    return e;
                }
                else if (s->styp == sharedSymbol)
                {
                    /* Instance selection is virtual but read-only. Slot
                       zero of the receiver is its actual class table. */
                    struct expressionRecord* table = genOffset(base, 0, s, 0);
                    struct expressionRecord* e = newExpression(evalReference);
                    e->u.o.base = genOffset(table, s->u.shared.location, s, 0);
                    e->u.o.symbol = s->name;
                    e->resultType = newConstantType(s->u.shared.typ);
                    return e;
                }
                else
                {
                    struct expressionRecord* e = genFromSymbol(base, s, 0, 0);
                    return e;
                }
            }
        }

        // Not known, return 0
        return 0;
    }
    else if (t->ttyp == unresolvedType || t->ttyp == genericParameterType)
    {
        return lookupField(base, t->u.u.baseType, fieldName);
    }
    else if (t->ttyp == qualifiedType)
    {
        return lookupField(base, t->u.q.baseType, fieldName);
    }
    else if (t->ttyp == classDefType)
    {
        struct typeRecord* cls = checkClass(t->u.q.baseType);
        struct symbolRecord* s = cls && cls->u.c.symbols
            ? lookupLocal(cls->u.c.symbols, fieldName) : 0;
        if (s && s->styp == sharedSymbol)
        {
            if (s->u.shared.ownerLocation != cls->u.c.globalLocation)
                yyerror("inherited shared variable requires its declaring class");
            struct expressionRecord* e = newExpression(evalReference);
            e->u.o.base = genOffset(base, s->u.shared.location, s, 0);
            e->u.o.symbol = s->name;
            e->resultType = s->u.shared.typ;
            return e;
        }
        if (cls && cls->u.c.genericType)
            yyerror("generic class method requires class type arguments");
        return makeMethodIntoFunction(t->u.q.baseType, fieldName);
    }

    return 0;
}

/* The context expression for program scope, seen from table syms. */
static struct expressionRecord* programContext
(
    struct symbolTableRecord* syms,
    struct expressionRecord* base
)
{
    while (syms->ttype != globals)
    {
        base = genOffset(base, 1, 0, 0);
        if (syms->ttype == classTable && syms->definingType->u.c.revisedClass)
            break;  /* the class table refers to program scope directly */
        syms = syms->surroundingContext;
    }
    return base;
}


static struct expressionRecord* lookupAddress
(
    struct symbolTableRecord* syms,
    char* name,
    struct expressionRecord* base
)
{
    switch(syms->ttype)
    {
        case globals:   // See if it is in the global symbol table
            for (struct list* p = syms->firstSymbol; p; p = p->next)
            {
                struct symbolRecord* s = (struct symbolRecord*) p->value;
                if (strcmp(name, s->name) == 0)
                {
                    return genFromSymbol(base, s, 0, 1);
                }
            }
            return 0;   // Not known

        case functionTable:
            for (struct list* p = syms->firstSymbol; p; p=p->next)
            {
                struct symbolRecord* s = (struct symbolRecord*) p->value;
                if (strcmp(name, s->name) == 0)
                {
                    if (s->programScope)
                        return genFromSymbol(programContext(syms, base), s, 0, 1);
                    return genFromSymbol(base, s, 1, 0);
                }
            }
            // Not local, try next level
            return lookupAddress
            (
                syms->surroundingContext,
                name,
                genOffset(base, 1, 0, 0)
            );

        case classTable:
            {
                if (syms->definingType->u.c.revisedClass)
                    base->resultType = revisedSelfType(syms->definingType);
                struct expressionRecord* e =
                    lookupField(base, syms->definingType, name);
                if (e)
                {
                    return e;
                }

                struct symbolTableRecord* outer = syms->surroundingContext;
                if (syms->definingType->u.c.revisedClass)
                {
                    /* A local class is created once for the whole program, so
                       it cannot reach into an activation of the subprogram
                       around it. */
                    for (; outer->ttype != globals;
                         outer = outer->surroundingContext)
                    {
                        struct symbolRecord* s = lookupLocal(outer, name);
                        if (!s) continue;
                        if (s->programScope)
                            return genFromSymbol(genOffset(base, 1, 0, 0),
                                                 s, 0, 1);
                        yyserror("local class cannot use %s from the "
                                 "enclosing subprogram", name);
                    }
                }

                // Not local, try next level
                return lookupAddress
                (
                    outer,
                    name,
                    genOffset(base, 1, 0, 0)
                );
            }
    }

    return 0;
}


struct expressionRecord* lookupIdentifier
(
    struct symbolTableRecord* syms,
    char* name
)
{
    struct expressionRecord* e =
        lookupAddress(syms, name, newExpression(getCurrentContext));
    if (e == 0)
    {
        yyserror("unknown identifier %s", name);
    }

    return e;
}


static int argumentsCanMatch( struct typeRecord* t, struct list* args)
{
    // Just return true or false, if the arguments can be made to match the
    // function type
    struct typeRecord* ft = checkFunction(t);
    if (ft == 0) return 0;

    struct list* q = args;

    if (length(ft->u.f.argumentTypes) != length(q))
    {
        return 0;
    }

    for (int i = 0; q; i++, q = q->next)
    {
        struct symbolRecord* ps = argumentNumber(t, i);
        struct expressionRecord* qe = (struct expressionRecord*) q->value;
        struct typeRecord* pt = ps->u.a.typ;

        if (ps->u.a.form == byValue)
        {
            if (!typeConformable(pt, qe->resultType)) return 0;
        }
        else if (ps->u.a.form == byName)
        {
            if (!typeConformable(pt, qe->resultType)) return 0;
        }
        else if (ps->u.a.form == byReference)
        {
            // Must match both ways
            if (!typeConformable(pt, qe->resultType)) return 0;
            if (!typeConformable(qe->resultType, pt)) return 0;
        }
    }

    return 1;
}


/* Value expressions are already typed and in reverse source order,
   matching the argument signature. Inference never evaluates them. */
static struct typeRecord* inferredCallType(struct typeRecord* t, struct list* args)
{
    if (t->ttyp == constantType && isRevisedGenericFunction(t->u.u.baseType))
        t = t->u.u.baseType;
    if (!isRevisedGenericFunction(t)) return t;
    struct list* types = 0;
    for (; args; args = args->next)
        types = newList((char*)((struct expressionRecord*)args->value)->resultType, types);
    return inferRevisedFunction(t, reverse(types));
}

/* Probing an operator must not diagnose a generic candidate that does
   not match. Retain the specialized type only for an applicable call. */
static int applicableCall(struct expressionRecord* e, struct list* args)
{
    struct typeRecord* t = inferredCallType(e->resultType, args);
    if (!t || !argumentsCanMatch(t, args)) return 0;
    if (t != e->resultType) e->resultType = t;
    return 1;
}

/* Compare only applicable, specialized signatures. A dominates B if
   each argument has the same storage form and a no-wider accepted type,
   with at least one strictly narrower type. Reference slots are invariant.
   The result type and declaration order never break ties. */
static int moreSpecificAlias(struct typeRecord* a, struct typeRecord* b)
{
    struct typeRecord* af = checkFunction(a);
    struct typeRecord* bf = checkFunction(b);
    if (!af || !bf || length(af->u.f.argumentTypes) != length(bf->u.f.argumentTypes))
        return 0;
    int strict = 0;
    for (int i = 0; i < length(af->u.f.argumentTypes); ++i)
    {
        struct symbolRecord* x = argumentNumber(a, i);
        struct symbolRecord* y = argumentNumber(b, i);
        if (x->u.a.form != y->u.a.form ||
            !typeConformable(y->u.a.typ, x->u.a.typ)) return 0;
        if (!typeConformable(x->u.a.typ, y->u.a.typ))
        {
            if (x->u.a.form == byReference) return 0;
            strict = 1;
        }
    }
    return strict;
}

/* Resolve an alias against the statically visible method table. The
   selected expression still uses the original virtual slot at runtime. */
static struct expressionRecord* aliasMethod(struct expressionRecord* base,
    struct typeRecord* t, char* name, struct list* args, int* present,
    struct list* types, int selection)
{
    if (!t) return 0;
    if (t->ttyp == constantType || t->ttyp == genericParameterType ||
        t->ttyp == unresolvedType)
        return aliasMethod(base, t->u.u.baseType, name, args, present, types, selection);
    struct typeRecord* receiver = qualifiedReceiver(t);
    struct typeRecord* instance = receiver ? receiver : t;
    struct typeRecord* applied = instance->ttyp == appliedType ? instance : 0;
    struct typeRecord* cls = applied ? instance->u.r.baseType : instance;
    if (cls->ttyp != classType || !cls->u.c.revisedClass) return 0;
    struct list* candidates = 0;
    for (struct list* p = cls->u.c.symbols->u.c.methodTable; p; p = p->next)
    {
        struct symbolRecord* m = (struct symbolRecord*)p->value;
        if (m->styp != functionSymbol || !m->u.f.alias ||
            strcmp(m->u.f.alias, name)) continue;
        *present = 1;
        struct expressionRecord* candidate = receiver ? revisedMethodFunction(receiver, m) : 0;
        struct typeRecord* sig = candidate ? candidate->resultType : fixResolvedType(m->u.f.typ, applied);
        if (types)
        {
            if (!revisedFunctionAcceptsTypes(sig, types)) continue;
            sig = checkQualifications(sig, types);
        }
        if (!selection && !types)
            sig = inferredCallType(sig, args);
        if (!selection && (!sig || !argumentsCanMatch(sig, args))) continue;
        struct expressionRecord* chosen = candidate ? candidate : newExpression(makeMethodContext);
        if (!candidate)
        {
            chosen->u.o.base = base;
            chosen->u.o.location = m->u.f.location;
            chosen->u.o.symbol = m->name;
        }
        chosen->resultType = sig;
        candidates = newList((char*)chosen, candidates);
    }
    /* Find the unique undominated candidate. Do not reject an early tie:
       a later candidate may be more specific than both. Selection
       without value arguments still requires a unique candidate. */
    struct expressionRecord* chosen = 0;
    for (struct list* p = candidates; p; p = p->next)
    {
        struct expressionRecord* e = (struct expressionRecord*)p->value;
        struct list* q = candidates;
        if (!selection)
            for (; q; q = q->next)
                if (q != p && moreSpecificAlias(
                    ((struct expressionRecord*)q->value)->resultType, e->resultType))
                    break;
        if (!selection && q) continue;
        if (chosen) yyserror("ambiguous method alias: %s", name);
        chosen = e;
    }
    return chosen;
}

/* Resolve an unqualified alias against the nearest enclosing instance.
   Ordinary lexical names (including globals) always have priority. */
static struct expressionRecord* implicitAlias(struct symbolTableRecord* syms,
    char* name, struct list* types, struct list* args, int selection)
{
    if (!clpSource()) return 0;
    struct expressionRecord* base = newExpression(getCurrentContext);
    for (; syms; syms = syms->surroundingContext)
    {
        if (syms->ttype == classTable && syms->definingType->u.c.revisedClass)
        {
            struct typeRecord* receiver = revisedSelfType(syms->definingType);
            base->resultType = receiver;
            int present = 0;
            struct expressionRecord* e = aliasMethod(base, receiver, name, args, &present, types, selection);
            if (!e && present) yyserror("no matching method alias: %s", name);
            if (e) return e;
        }
        if (syms->ttype == globals) break;
        base = genOffset(base, 1, 0, 0);
    }
    return 0;
}

/* A specialized closure view is not a writable polymorphic slot. */
void applyExpressionType(struct expressionRecord* e, struct list* args)
{
    struct typeRecord* t = e->resultType;
    if (t && t->ttyp == constantType && isRevisedGenericFunction(t->u.u.baseType))
        t = t->u.u.baseType;
    /* Once the class type is known, a further application selects
       initializer quantifiers, not class quantifiers. This view may
       only be used as a constructor expression. */
    if (t && clpSource() && qualifiedReceiver(t))
    {
        struct typeRecord* selection = newTypeRecord(constructorSelectionType);
        selection->u.constructor.classExpression = t;
        selection->u.constructor.types = args;
        e->resultType = selection;
        return;
    }
    int generic = isRevisedGenericFunction(t);
    e->resultType = checkQualifications(t, args);
    if (generic) e->resultType = newConstantType(e->resultType);
}

struct expressionRecord* lookupNamedIdentifier(struct symbolTableRecord* syms, char* name)
{
    return lookupAddress(syms, name, newExpression(getCurrentContext));
}

/* Is name, in an object of type t, a method-valued instance member? */
static int isMethodMember(struct typeRecord* t, const char* name)
{
    while (t && (t->ttyp == constantType || t->ttyp == genericParameterType ||
                 t->ttyp == unresolvedType || t->ttyp == resolvedType ||
                 t->ttyp == appliedType))
    {
        t = t->ttyp == resolvedType || t->ttyp == appliedType
            ? t->u.r.baseType : t->u.u.baseType;
    }
    if (!t || t->ttyp != classType || !t->u.c.symbols) return 0;
    for (struct list* p = t->u.c.symbols->firstSymbol; p; p = p->next)
    {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (!strcmp(s->name, name))
            return s->styp == varSymbol && s->methodMember;
    }
    return 0;
}

/* Call e, passing receiver as the first argument (the end of the list). */
static struct expressionRecord* callWithReceiver(struct symbolTableRecord* syms,
    struct expressionRecord* e, struct expressionRecord* receiver,
    struct list* args, int isFun)
{
    struct list* all = newList((char*)receiver, 0);
    for (struct list* p = reverse(args); p; p = p->next)
        all = newList(p->value, all);
    return generateFunctionCall(syms, e, all, isFun);
}

/* An unqualified call of a method member from inside its class refers to
   the member of the current receiver. */
static struct expressionRecord* implicitReceiver(struct symbolTableRecord* syms,
    char* name, struct expressionRecord* e)
{
    if (!clpSource() || e->operator != getOffset) return 0;
    for (; syms && !lookupLocal(syms, name); syms = syms->surroundingContext)
        ;
    if (!syms || syms->ttype != classTable ||
        !isMethodMember(syms->definingType, name))
        return 0;
    struct expressionRecord* self = newExpression(getOffset);
    *self = *e->u.o.base;
    self->resultType = revisedSelfType(syms->definingType);
    return self;
}

struct expressionRecord* generateIdentifierCall(struct symbolTableRecord* syms,
    char* name, struct expressionRecord* e, struct list* types, struct list* args, int isFun)
{
    if (e)
    {
        if (types) applyExpressionType(e, types);
    }
    else
    {
        e = implicitAlias(syms, name, types, args, isFun < 0);
        if (e && types) e->resultType = newConstantType(e->resultType);
    }
    if (!e) yyserror("unknown identifier %s", name);
    if (isFun >= 0)
    {
        struct expressionRecord* self = implicitReceiver(syms, name, e);
        if (self) return callWithReceiver(syms, e, self, args, isFun);
    }
    return isFun < 0 ? coerceSelectedMethod(e) : generateFunctionCall(syms, e, args, isFun);
}

struct expressionRecord* selectMember(struct expressionRecord* receiver, char* name)
{
    struct expressionRecord* e = lookupField(receiver, receiver->resultType, name);
    if (!e && clpSource())
    {
        int present = 0;
        e = aliasMethod(receiver, receiver->resultType, name, 0, &present, 0, 1);
    }
    if (!e) yyserror("unknown field name used: %s", name);
    return coerceSelectedMethod(e);
}

/* Evaluate the receiver once, both to select the stored function and to
   pass it. Specialization changes only the static type of that function. */
static struct expressionRecord* generateInstanceMethodCall(
    struct symbolTableRecord* syms, struct expressionRecord* receiver,
    char* name, struct list* types, struct list* args, int isFun)
{
    struct expressionRecord* temp =
        generateTemporary(syms, receiver->resultType);
    struct expressionRecord* comma = newExpression(commaOp);
    comma->u.a.left = genAssignment(temp, receiver);
    struct expressionRecord* e = lookupField(temp, temp->resultType, name);
    if (types) applyExpressionType(e, types);
    comma->u.a.right = callWithReceiver(syms, e, temp, args, isFun);
    comma->resultType = comma->u.a.right->resultType;
    return comma;
}

struct expressionRecord* generateMemberCall(struct symbolTableRecord* syms,
    struct expressionRecord* receiver, char* name, struct list* args, int isFun)
{
    if (clpSource() && isMethodMember(receiver->resultType, name))
        return generateInstanceMethodCall(syms, receiver, name, 0, args, isFun);
    struct expressionRecord* e = lookupField(receiver, receiver->resultType, name);
    if (!e && clpSource())
    {
        int present = 0;
        e = aliasMethod(receiver, receiver->resultType, name, args, &present, 0, 0);
        if (!e && present) yyserror("no matching method alias: %s", name);
    }
    if (!e) yyserror("unknown field name used: %s", name);
    return generateFunctionCall(syms, e, args, isFun);
}

/* A typed member call selects an overload only after specializing its
   method parameters; the resulting closure still uses the virtual slot.
   Named members retain priority over aliases. */
struct expressionRecord* generateTypedMember(struct symbolTableRecord* syms,
    struct expressionRecord* receiver, char* name, struct list* types,
    struct list* args, int isFun)
{
    if (isFun >= 0 && clpSource() && isMethodMember(receiver->resultType, name))
        return generateInstanceMethodCall(syms, receiver, name, types, args, isFun);
    struct expressionRecord* e = lookupField(receiver, receiver->resultType, name);
    if (e)
        applyExpressionType(e, types);
    else if (clpSource())
    {
        int present = 0;
        e = aliasMethod(receiver, receiver->resultType, name, args, &present,
                        types, isFun < 0);
        if (!e && present) yyserror("no matching method alias: %s", name);
        if (e) e->resultType = newConstantType(e->resultType);
    }
    if (!e) yyserror("unknown field name used: %s", name);
    return isFun < 0 ? coerceSelectedMethod(e) : generateFunctionCall(syms, e, args, isFun);
}

/* Constructor calls use a private activation, not a temporary in the
   caller. The receiver is evaluated exactly once and traced in its
   context slot while arguments and the initializer run. Forward the
   original argument slots (including reference/name representations)
   to the initializer and return the same receiver. */
static struct expressionRecord* callConstructor(struct symbolTableRecord* syms,
    struct expressionRecord* instance, struct expressionRecord* method,
    struct list* args)
{
    struct typeRecord* sig = method->resultType;
    if (sig->ttyp != functionType || sig->u.f.returnType)
        yyerror("constructor method must be a procedure");
    struct expressionRecord* receiver = genOffset(newExpression(getCurrentContext),
                                                   1, 0, instance->resultType);
    method->u.o.base = receiver;
    struct expressionRecord* call = newExpression(doFunctionCall);
    call->u.f.fun = method;
    call->u.f.symbol = method->u.o.symbol;
    int slot = 4;
    struct list* forwarded = 0;
    for (struct list* p = sig->u.f.argumentTypes; p; p = p->next)
    {
        struct symbolRecord* a = (struct symbolRecord*)p->value;
        struct expressionRecord* arg = genOffset(newExpression(getCurrentContext),
            slot++, 0, a->u.a.form == byValue ? a->u.a.typ : 0);
        forwarded = newList((char*)arg, forwarded);
    }
    call->u.f.args = reverse(forwarded);
    struct statementRecord* body = newStatement(expressionStatement);
    body->u.r.e = call;
    body->next = newStatement(returnStatement);
    body->next->u.r.e = receiver;
    struct expressionRecord* wrapper = newExpression(makeClosure);
    wrapper->u.l.context = instance;
    wrapper->u.l.code = body;
    wrapper->u.l.functionName = method->u.o.symbol;
    wrapper->resultType = newFunctionType(sig->u.f.argumentTypes, instance->resultType);
    return generateFunctionCall(syms, wrapper, args, 1);
}

struct expressionRecord* genThunk(struct expressionRecord* e)
{
    struct expressionRecord* ne = newExpression(makeClosure);
    struct statementRecord* st = newStatement(returnStatement);
    st->u.r.e = e;
    ne->u.l.context = newExpression(getCurrentContext);
    ne->u.l.code = st;

    return ne;
}


/* A constructor candidate is represented by a temporary method
   expression whose signature returns the inferred instance type.
   Neither allocation nor argument evaluation happens during probing. */
static struct typeRecord* constructorSignature(struct typeRecord* result,
    struct typeRecord* method, struct list* classFormals, struct list* types,
    struct list* args)
{
    struct typeRecord* sig = method;
    if (classFormals)
    {
        /* Infer class and initializer quantifiers as a single constraint
           set, including bounds that refer to class formals. */
        struct list* formals = classFormals;
        if (isRevisedGenericFunction(sig))
        {
            for (struct list* p = reverse(sig->u.q.qualifiers); p; p = p->next)
                formals = newList(p->value, formals);
            sig = sig->u.q.baseType;
        }
        if (sig->ttyp != functionType || sig->u.f.returnType || types) return 0;
        struct typeRecord* joint = newTypeRecord(qualifiedType);
        joint->u.q.qualifiers = formals;
        joint->u.q.baseType = newFunctionType(sig->u.f.argumentTypes, result);
        sig = inferredCallType(joint, args);
    }
    else
    {
        sig = fixResolvedType(sig, result->ttyp == appliedType ? result : 0);
        if (types)
        {
            if (!revisedFunctionAcceptsTypes(sig, types)) return 0;
            sig = checkQualifications(sig, types);
        }
        else
            sig = inferredCallType(sig, args);
        if (!sig || sig->ttyp != functionType || sig->u.f.returnType) return 0;
        sig = newFunctionType(sig->u.f.argumentTypes, result);
    }
    return sig && argumentsCanMatch(sig, args) ? sig : 0;
}

static struct expressionRecord* constructorCandidate(struct symbolRecord* m,
    struct typeRecord* result, struct list* classFormals, struct list* types,
    struct list* args)
{
    struct typeRecord* sig = constructorSignature(result, m->u.f.typ, classFormals, types, args);
    if (!sig) return 0;
    struct expressionRecord* e = newExpression(makeMethodContext);
    e->u.o.location = m->u.f.location;
    e->u.o.symbol = m->name;
    e->resultType = sig;
    return e;
}

static struct expressionRecord* selectConstructor(struct typeRecord* cls,
    struct typeRecord* result, struct list* classFormals, struct list* types,
    struct list* args, int* present)
{
    struct symbolTableRecord* members = cls->u.c.symbols;
    struct symbolRecord* named = lookupLocal(members, "new");
    if (named && named->styp == functionSymbol)
    {
        *present = 1;
        struct expressionRecord* e = constructorCandidate(named, result, classFormals, types, args);
        if (e) return e; /* preserve named initializer priority */
    }
    struct list* candidates = 0;
    for (struct list* p = members->u.c.methodTable; p; p = p->next)
    {
        struct symbolRecord* m = (struct symbolRecord*)p->value;
        if (m == named || m->styp != functionSymbol || !m->u.f.alias ||
            strcmp(m->u.f.alias, "new")) continue;
        *present = 1;
        struct expressionRecord* e = constructorCandidate(m, result, classFormals, types, args);
        if (e) candidates = newList((char*)e, candidates);
    }
    struct expressionRecord* chosen = 0;
    for (struct list* p = candidates; p; p = p->next)
    {
        struct expressionRecord* e = (struct expressionRecord*)p->value;
        struct list* q = candidates;
        for (; q; q = q->next)
            if (q != p && moreSpecificAlias(
                ((struct expressionRecord*)q->value)->resultType, e->resultType)) break;
        if (q) continue;
        if (chosen) yyerror("ambiguous method alias: new");
        chosen = e;
    }
    return chosen;
}

/* The default constructor has one by-value argument per field in
   declaration order, including inherited storage. It never uses the
   assignment target to infer class arguments. */
static struct typeRecord* inferDefaultConstructor(struct typeRecord* cls,
    struct typeRecord* result, struct list* classFormals, struct list* args)
{
    struct symbolTableRecord* members = cls->u.c.symbols;
    if (!args || length(args) != members->size - 2) return 0;
    struct list* fields = 0;
    for (int i = 2; i < members->size; ++i)
    {
        struct symbolRecord* field = 0;
        for (struct list* p = members->firstSymbol; p; p = p->next)
        {
            struct symbolRecord* s = (struct symbolRecord*)p->value;
            if (s->styp == varSymbol && s->u.v.location == i)
            { field = s; break; }
        }
        if (!field) return 0;
        fields = newTypelist(field->u.v.typ, byValue, fields);
    }
    struct typeRecord* sig = constructorSignature(result, newFunctionType(fields, 0),
                                                   classFormals, 0, args);
    return sig ? sig->u.f.returnType : 0;
}


struct expressionRecord* generateFunctionCall
(
    struct symbolTableRecord* syms,
    struct expressionRecord* base,
    struct list* args,
    int isFun
)
{
    // Make sure base is a function
    struct typeRecord* t = base->resultType;

    if (t->ttyp == constantType)
    {
        t = t->u.u.baseType;
    }

    if (t->ttyp == resolvedType)
    {
        struct typeRecord* ft = t->u.r.baseType;
        if (ft->ttyp == classDefType)
        {
            // Constructor
            // should actually check arguments
            struct expressionRecord* e = newExpression(buildInstance);
            e->u.n.table = base;
            e->u.n.size = ft->u.q.baseType->
            u.q.baseType->u.c.symbols->size;
            e->u.n.args = reverse(args);
            e->resultType = fixResolvedType(ft->u.q.baseType, t);
            if (isFun == 0)
            {
                yyerror("Value generated by constructor must be used");
            }

            return e;
        }
    }

    struct list* initializerTypes = 0;
    if (t->ttyp == constructorSelectionType)
    {
        initializerTypes = t->u.constructor.types;
        t = t->u.constructor.classExpression;
        base->resultType = t;
    }
    struct typeRecord* applied = t->ttyp == appliedType &&
        t->u.r.baseType->ttyp == classDefType ? t : 0;
    int inferClass = t->ttyp == qualifiedType && t->u.q.baseType->ttyp == classDefType &&
        t->u.q.qualifiers &&
        ((struct typeRecord*)t->u.q.qualifiers->value)->ttyp == genericParameterType;
    if (t->ttyp == classDefType || applied || inferClass)
    {
        struct typeRecord* cls = inferClass ? t->u.q.baseType->u.q.baseType :
            applied ? applied->u.r.baseType->u.q.baseType : t->u.q.baseType;
        if (cls->u.c.enumeration)
            yyerror("enumerated values cannot be constructed");
        if (cls == characterType) yyerror("character values must be created with literals");
        struct typeRecord* result = inferClass ? revisedSelfType(cls) : cls;
        if (applied)
        {
            result = newTypeRecord(appliedType);
            result->u.r = applied->u.r;
            result->u.r.baseType = cls;
        }
        struct expressionRecord* initializer = 0;
        struct list* initializerArgs = args;
        if (cls->u.c.revisedClass)
        {
            int present = 0;
            struct list* classFormals = inferClass ? t->u.q.qualifiers : 0;
            initializer = selectConstructor(cls, result, classFormals, initializerTypes, args, &present);
            if ((present || initializerTypes) && !initializer)
                yyerror("no matching constructor method; supply compatible value and type arguments");
            if (initializer)
            {
                if (!isFun) yyerror("Value generated by constructor must be used");
                result = initializer->resultType->u.f.returnType;
                initializer->resultType = newFunctionType(initializer->resultType->u.f.argumentTypes, 0);
                args = 0; /* allocate default fields before executing initializer */
            }
            else if (inferClass)
            {
                result = inferDefaultConstructor(cls, result, classFormals, args);
                if (!result)
                    yyerror("revised generic constructor requires type arguments; cannot infer class arguments");
            }
        }
        if (inferClass)
        {
            applied = newTypeRecord(appliedType);
            applied->u.r = result->u.r;
            applied->u.r.baseType = t->u.q.baseType;
            base->resultType = applied;
        }
        struct expressionRecord* instance = newExpression(buildInstance);
        instance->u.n.table = base;
        instance->u.n.size = cls->u.c.symbols->size;
        instance->resultType = result;
        // Revised constructors accept no arguments, or one for each instance
        // field in declaration order (including inherited fields).
        if (cls->u.c.revisedClass && args)
        {
            struct symbolTableRecord* members = cls->u.c.symbols;
            if (length(args) != members->size - 2)
                yyerror("wrong number of revised constructor arguments");
            struct list* a = reverse(args);
            for (int i = 2; a; ++i, a = a->next)
            {
                struct symbolRecord* field = 0;
                for (struct list* p = members->firstSymbol; p; p = p->next)
                {
                    struct symbolRecord* s = (struct symbolRecord*)p->value;
                    if (s->styp == varSymbol && s->u.v.location == i)
                    { field = s; break; }
                }
                if (!field || !typeConformable(fixResolvedType(field->u.v.typ, applied),
                          ((struct expressionRecord*)a->value)->resultType))
                    yyerror("revised constructor argument type mismatch");
            }
        }
        /* Omitted revised constructor arguments initialize array members
           independently, rather than sharing a default backing object. */
        if (cls->u.c.revisedClass && !args)
        {
            struct symbolTableRecord* members = cls->u.c.symbols;
            int hasArray = 0;
            for (struct list* p = members->firstSymbol; p; p = p->next)
            {
                struct symbolRecord* s = (struct symbolRecord*)p->value;
                if (s->styp == varSymbol && s->u.v.typ->ttyp == fixedArrayType)
                    hasArray = 1;
            }
            if (hasArray)
                for (int i = 2; i < members->size; ++i)
                    for (struct list* p = members->firstSymbol; p; p = p->next)
                    {
                        struct symbolRecord* s = (struct symbolRecord*)p->value;
                        if (s->styp == varSymbol && s->u.v.location == i)
                        {
                            struct expressionRecord* v = s->u.v.typ->ttyp == fixedArrayType
                                ? fixedArrayInitializer(s->u.v.typ)
                                : lookupIdentifier(syms, "NIL");
                            args = newList((char*)v, args);
                            break;
                        }
                    }
        }
        instance->u.n.args = reverse(args);
        if (isFun == 0)
            yyerror("Value generated by constructor must be used");
        if (initializer) return callConstructor(syms, instance, initializer, initializerArgs);
        return instance;
    }

    if (isRevisedGenericFunction(t))
    {
        t = inferredCallType(t, args);
        if (!t) yyerror("cannot infer generic type arguments; supply explicit type arguments");
        base->resultType = newConstantType(t);
    }
    struct typeRecord* ft = checkFunction(t);
    if (ft == 0)
    {
        printf("Type is %p %d\n", t, t->ttyp);
        yyerror("Attempt to evaluate non-function type");
    }

    if (clpSource())
    {
        int n = 0;
        for (struct list* p = args; p && n < length(ft->u.f.argumentTypes);
             p = p->next, ++n)
        {
            struct symbolRecord* a = argumentNumber(t, n);
            struct expressionRecord* v = (struct expressionRecord*)p->value;
            if (a->u.a.form != byReference &&
                typeConformable(booleanType, a->u.a.typ) &&
                !typeConformable(a->u.a.typ, v->resultType) &&
                typeConformable(relationType, v->resultType))
                p->value = (char*)clpBooleanCheck(syms, v);
        }
    }

    // Need to make sure arguments are conformable
    if (!argumentsCanMatch(t, args))
    {
        yyerror("Arguments do not match function declaration");
    }

    struct list* q;
    int i;
    for (q = args, i = 0; q; i++, q = q->next)
    {
        struct symbolRecord* ps = argumentNumber(t, i);
        struct expressionRecord* qe = (struct expressionRecord*) q->value;
        if (ps->u.a.form == byName)
        {
            q->value = (char*) genThunk(qe);
        }
        else if (ps->u.a.form == byReference)
        {
            // Build a reference
            if (qe->operator == getGlobalOffset)
            {
                qe->operator = getOffset;
            }
            if (qe->operator == evalReference)
            {
                q->value = (char*) qe->u.o.base;
            }
            else if (qe->operator != getOffset)
            {
                // Make a temp
                struct expressionRecord* co = newExpression(commaOp);
                struct expressionRecord* ne = newExpression(makeReference);
                struct expressionRecord* temp =
                    generateTemporary(syms, qe->resultType);
                co->u.a.left = genAssignment(temp, qe);
                co->u.a.right = ne;
                ne->u.o.base = temp->u.o.base;
                ne->u.o.location = temp->u.o.location;
                ne->u.o.symbol = 0;
                q->value = (char*) co;
            }
            else
            {
                struct expressionRecord* ne = newExpression(makeReference);
                ne->u.o.base = qe->u.o.base;
                ne->u.o.location = qe->u.o.location;
                ne->u.o.symbol = qe->u.o.symbol;
                q->value = (char*) ne;
            }
        }
    }

    // Finally, make the function call expression
    struct expressionRecord* e = newExpression(doFunctionCall);
    e->u.f.fun = base;
    e->u.f.args = args;
    if (base->operator == getOffset)
    {
        e->u.f.symbol = base->u.o.symbol;
    }
    else if (base->operator == makeClosure)
    {
        e->u.f.symbol = base->u.l.functionName;
    }
    else
    {
        e->u.f.symbol = "the unknown function";
    }

    if (t->ttyp == resolvedType)
    {
        e->resultType = fixResolvedType(ft->u.f.returnType, t);
    }
    else
    {
        e->resultType = ft->u.f.returnType;
    }

    if (isFun)
    {
        if (e->resultType == 0)
        {
            yyerror("Using non-value returning function where value expected");
        }
    }
    else
    {
        if (e->resultType != 0)
        {
            yyerror
            (
                "Using value returning function where no value is expected"
            );
        }
    }

    return e;
}


struct expressionRecord* generateCFunctionCall
(
    char* name,
    struct list* args,
    struct typeRecord* rt
)
{
    struct expressionRecord* e = newExpression(doSpecialCall);

    // See if name is on approved list
    e->u.c.index = -1;
    for (int i = 0; specialFunctionNames[i]; i++)
    {
        if (strcmp(name, specialFunctionNames[i]) == 0)
        {
            e->u.c.index = i;
        }
    }

    if (e->u.c.index == -1)
    {
        yyerror("Unknown cfunction invoked");
    }

    // Reverse args, so that they are in order
    // Makes use of cfunction for allocation easier
    e->u.c.args = reverse(args);
    e->resultType = rt;

    return e;
}


static struct expressionRecord* checkBinarySymbol
(
    struct symbolTableRecord* syms,
    struct symbolRecord* s, char* name,
    struct expressionRecord* base,
    struct list* args
)
{
    if (strcmp(name, s->name) != 0)
    {
        return 0;
    }

    struct expressionRecord* e = genFromSymbol(base, s, 0, 0);

    if (applicableCall(e, args))
    {
        return generateFunctionCall(syms, e, args, 1);
    }

    return 0;
}


static struct expressionRecord* lookupBinaryOperator
(
    struct symbolTableRecord* syms,
    struct expressionRecord* base,
    char* name,
    struct list* args
)
{
    switch(syms->ttype)
    {
        case globals:
            for (struct list* p = syms->firstSymbol; p; p = p->next)
            {
                struct expressionRecord* e = checkBinarySymbol
                (
                    syms,
                    (struct symbolRecord*) p->value,
                    name,
                    base,
                    args
                );
                if (e != 0) return e;
            }
            break;

        case functionTable:
            for (struct list* p = syms->firstSymbol; p; p = p->next)
            {
                struct expressionRecord* e = checkBinarySymbol
                (
                    syms,
                    (struct symbolRecord*) p->value,
                    name,
                    base,
                    args
                );
                if (e != 0) return e;
            }
            return lookupBinaryOperator
            (
                syms->surroundingContext,
                genOffset(base, 1, 0, 0),
                name,
                args
            );

        case classTable:
            return lookupBinaryOperator
            (
                syms->surroundingContext,
                genOffset(base, 1, 0, 0),
                name,
                args
            );
    }

    return 0;
}


static struct expressionRecord* generateBinaryOperatorMode
(
    struct symbolTableRecord* syms,
    char* name,
    struct expressionRecord* left,
    struct expressionRecord* right, int isFun
)
{
    if (!isFun && !clpSource()) yyerror("operator statements require --clp");
    if (clpSource() && (!strcmp(name, "and") || !strcmp(name, "or")) &&
        (typeConformable(booleanType, left->resultType) ||
         typeConformable(relationType, left->resultType)) &&
        (typeConformable(booleanType, right->resultType) ||
         typeConformable(relationType, right->resultType)))
    {
        left = clpGoal(syms, left);
        right = clpGoal(syms, right);
    }
    struct typeRecord* t = left->resultType;
    struct list* args = newList((char*) right, 0);

    if
    (
        (t->ttyp == classType)
     || (t->ttyp == resolvedType)
     || (t->ttyp == appliedType)
     || (t->ttyp == genericParameterType)
     || (t->ttyp == constantType)
     || (t->ttyp == unresolvedType)
    )
    {
        // See if it matches a method
        struct expressionRecord* e = lookupField(left, t, name);
        if (e)
        {
            if (applicableCall(e, args))
            {
                return generateFunctionCall(syms, e, args, isFun);
            }
        }
        if (!e && clpSource())
        {
            int present = 0;
            e = aliasMethod(left, left->resultType, name, args, &present, 0, 0);
            if (e) return generateFunctionCall(syms, e, args, isFun);
        }
    }

    // Didn't work as method, try to find it as a binary function
    struct expressionRecord* e = lookupBinaryOperator
    (
        syms,
        newExpression(getCurrentContext),
        name,
        newList((char*) right, newList((char*) left, 0))
    );

    if (e == 0)
    {
        yyserror("cannot find match for binary operator %s", name);
    }

    if (!isFun) yyerror("Using value returning function where no value is expected");
    return e;
}


struct expressionRecord* generateBinaryOperator(struct symbolTableRecord* syms,
    char* name, struct expressionRecord* left, struct expressionRecord* right)
{
    return generateBinaryOperatorMode(syms, name, left, right, 1);
}

struct expressionRecord* generateBinaryOperatorStatement(struct symbolTableRecord* syms,
    char* name, struct expressionRecord* left, struct expressionRecord* right)
{
    return generateBinaryOperatorMode(syms, name, left, right, 0);
}

struct expressionRecord* generateUnaryOperator
(
    struct symbolTableRecord* syms,
    char* name,
    struct expressionRecord* arg
)
{
    if (clpSource() && !strcmp(name, "not") &&
        (typeConformable(booleanType, arg->resultType) ||
         typeConformable(relationType, arg->resultType)))
        return generateFunctionCall(syms, lookupFunction(syms, "Leda_clpNot"),
                                    newList((char*)clpGoal(syms, arg), 0), 1);

    struct typeRecord* t = arg->resultType;
    struct list* args = newList((char*) arg, 0);

    if
    (
        (t->ttyp == classType)
     || (t->ttyp == resolvedType)
     || (t->ttyp == appliedType)
     || (t->ttyp == constantType)
     || (t->ttyp == genericParameterType)
     || (t->ttyp == unresolvedType)
    )
    {
        // See if it matches a method
        struct expressionRecord* e = lookupField(arg, t, name);
        if (e)
        {
            if (applicableCall(e, 0))
            {
                return generateFunctionCall(syms, e, 0, 1);
            }
        }
        if (!e && clpSource())
        {
            int present = 0;
            e = aliasMethod(arg, arg->resultType, name, 0, &present, 0, 0);
            if (e) return generateFunctionCall(syms, e, 0, 1);
        }
    }

    // Didn't work as method, try to find it as a binary function
    struct expressionRecord* e = lookupBinaryOperator
    (
        syms,
        newExpression(getCurrentContext),
        name,
        args
    );

    if (e == 0)
    {
        yyserror("cannot find match for binary operator %s", name);
    }

    return e;
}


struct expressionRecord* genAssignment
(
    struct expressionRecord* left,
    struct expressionRecord* right
)
{
    // Should check that left is assignable
    // Can only assign an offset or a reference
    if (left->operator == getGlobalOffset)
    {
        left->operator = getOffset;
    }

    struct expressionRecord* a = 0;

    if (left->operator == getOffset)
    {
        // Make a new node for the reference to the left side
        struct expressionRecord* l = newExpression(makeReference);
        l->u.o.location = left->u.o.location;
        l->u.o.symbol = left->u.o.symbol;
        l->u.o.base = left->u.o.base;

        // Make a new node for the assignment
        a = newExpression(assignment);
        a->u.a.left = l;
        a->u.a.symbol = left->u.o.symbol;
        a->u.a.right = right;
    }
    else if (left->operator == evalReference)
    {
        a = newExpression(assignment);
        a->u.a.left = left->u.o.base;
        a->u.a.symbol = left->u.o.symbol;
        a->u.a.right = right;
    }
    else
    {
        yyerror("only references can be assigned");
    }

    return a;
}


static struct expressionRecord* reversibleAssignment
(
    struct symbolTableRecord* syms,
    struct expressionRecord* left,
    struct expressionRecord* right,
    int statement
)
{
    right = clpAssignmentValue(syms, left, right);
    if (!left->resultType || left->resultType->ttyp == constantType)
        yyerror("cannot assign to a constant value");
    if (!typeConformable(left->resultType, right->resultType))
    {
        yyerror("Non conformable types used in <-");
    }

    struct expressionRecord* r = 0;

    if (left->operator == getOffset || left->operator == getGlobalOffset)
    {
        r = newExpression(makeReference);
        r->u.o.base = left->u.o.base;
        r->u.o.location = left->u.o.location;
        r->u.o.symbol = left->u.o.symbol;
    }
    else if (left->operator == evalReference)
    {
        r = left->u.o.base;
    }
    else
    {
        yyerror("Assignment <- of non-reference");
    }

    struct expressionRecord* e = newExpression(doFunctionCall);
    e->u.f.fun = lookupFunction(syms, newString(statement ? "Leda_clpAssign" : "Leda_arrow"));
    e->u.f.args = newList((char*) right, newList((char*) r, 0));
    e->resultType = statement ? 0 : relationType;

    return e;
}

struct expressionRecord* generateLeftArrow(struct symbolTableRecord* syms,
    struct expressionRecord* left, struct expressionRecord* right)
{
    return reversibleAssignment(syms, left, right, 0);
}

struct expressionRecord* generateClpAssignment(struct symbolTableRecord* syms,
    struct expressionRecord* left, struct expressionRecord* right)
{
    if (!clpSource()) yyerror("reversible assignment statements require --clp");
    return reversibleAssignment(syms, left, right, 1);
}

struct expressionRecord* clpGoal(struct symbolTableRecord* syms,
    struct expressionRecord* e)
{
    if (!clpSource()) return e;
    if (!e->resultType || e->resultType == undefinedType)
        yyerror("CLP goal must be Boolean or relation");
    e = relationCheck(syms, e);
    if (!typeConformable(relationType, e->resultType))
        yyerror("CLP goal must be Boolean or relation");
    return generateFunctionCall(syms, lookupFunction(syms, "Leda_clpGoal"),
                                newList((char*)e, 0), 1);
}

struct expressionRecord* clpAssignmentValue(struct symbolTableRecord* syms,
    struct expressionRecord* left, struct expressionRecord* right)
{
    if (clpSource() && typeConformable(booleanType, left->resultType) &&
        !typeConformable(left->resultType, right->resultType) &&
        typeConformable(relationType, right->resultType))
        return clpBooleanCheck(syms, right);
    return right;
}

struct expressionRecord* clpBooleanCheck(struct symbolTableRecord* syms,
    struct expressionRecord* e)
{
    return booleanCheck(syms, clpSource() ? clpGoal(syms, e) : e);
}

struct expressionRecord* generateForRelation
(
    struct symbolTableRecord* syms,
    struct expressionRecord* relExp,
    struct expressionRecord* stopExp,
    struct statementRecord* stateFirst,
    struct statementRecord* stateLast)
{
    if (!typeConformable(relationType, relExp->resultType))
    {
        yyerror("for statement must have relation type");
    }

    // Make stop condition and statements into a thunk
    if (stopExp == 0)
    {
        stopExp = lookupIdentifier(syms, newString("false"));
    }

    if (!typeConformable(booleanType, stopExp->resultType))
    {
        yyerror("stop condition in for statement must be boolean");
    }

    stateLast->next = newStatement(returnStatement);
    stateLast->next->u.r.e = stopExp;
    struct expressionRecord* s = newExpression(makeClosure);
    s->u.l.context = newExpression(getCurrentContext);
    s->u.l.code = stateFirst;

    // Now make function call
    struct expressionRecord* e = newExpression(doFunctionCall);
    e->u.f.fun = lookupFunction(syms, newString("Leda_forRelation"));
    e->u.f.args = newList((char*) s, newList((char*) relExp, 0));
    e->resultType = 0;

    return e;
}


struct expressionRecord* booleanCheck
(
    struct symbolTableRecord* syms,
    struct expressionRecord* e
)
{
    // Convert a relation into a boolean, if necessary
    if (typeConformable(relationType, e->resultType))
    {
        struct expressionRecord* f = newExpression(doFunctionCall);
        f->u.f.fun = lookupFunction(syms, newString("relationAsBoolean"));
        f->u.f.args = newList((char*) e, 0);
        f->resultType = booleanType;
        e = f;
    }

    return e;
}


struct expressionRecord* relationCheck
(
    struct symbolTableRecord* syms,
    struct expressionRecord* e
)
{
    // Convert a relation into a boolean, if necessary
    if (typeConformable(booleanType, e->resultType))
    {
        struct expressionRecord* f = newExpression(doFunctionCall);
        f->u.f.fun = lookupFunction(syms, newString("booleanAsRelation"));
        f->u.f.args = newList((char*) genThunk(e), 0);
        f->resultType = relationType;
        e = f;
    }

    return e;
}


struct symbolTableRecord* generateFunctionExpression
(
    struct symbolTableRecord* syms,
    struct list* va,
    struct typeRecord* rt
)
{
    // Make a symbol table for the function expression
    struct symbolTableRecord* ns = newSymbolTable(functionTable, syms);

    // make a new type for the symbol table
    ns->definingType = newFunctionType(enterFunctionArguments(ns, va), rt);

    return ns;
}


struct statementRecord* genRepeatStatement(int ln, struct expressionRecord* test,
    struct statementRecord* first, struct statementRecord* last,
    struct statementRecord* done)
{
    struct statementRecord* cond = newStatement(conditionalStatement);
    cond->lineNumber = ln;
    cond->u.c.expr = test;
    cond->next = done;
    cond->u.c.falsePart = first;
    last->next = cond;
    return first;
}

struct statementRecord* generateArithmeticForStatement
(
    int ln,
    struct symbolTableRecord* syms,
    struct expressionRecord* target,
    struct expressionRecord* start,
    struct expressionRecord* limit,
    struct statementRecord* stFirst,
    struct statementRecord* stLast,
    struct statementRecord* nullState,
    int descending
)
{
    /* The revised language assigns the initial value first and re-evaluates
       the limit at every iteration. Keep the legacy cached limit unchanged. */
    struct statementRecord* s = 0;
    struct expressionRecord* bound = limit;
    if (!clpSource())
    {
        bound = generateTemporary(syms, target->resultType);
        s = genAssignmentStatement(bound, limit);
    }
    else if (!typeConformable(target->resultType, limit->resultType))
        yyerror("for limit type does not match loop variable");
    struct statementRecord* s2 = genAssignmentStatement(target, start);
    struct expressionRecord* test = generateBinaryOperator
    (
        syms,
        newString(descending ? "greaterEqual" : "lessEqual"),
        target,
        bound
    );
    // Now put all the pieces together
    if (s) s->next = s2;

    struct typeRecord* enumType = target->resultType;
    if (clpSource() && enumType->ttyp == classType &&
        (enumType->u.c.enumeration || enumType == characterType))
    {
        /* succ() and pred() are cyclic. Leave the loop, without advancing,
           when the next value would wrap around. This does not evaluate the
           limit a second time. */
        struct expressionRecord* step = generateFunctionCall(syms,
            lookupField(target, enumType, descending ? "pred" : "succ"), 0, 1);
        struct expressionRecord* wraps = generateBinaryOperator(syms,
            newString(descending ? "greaterEqual" : "lessEqual"), step, target);
        struct statementRecord* advance = genAssignmentStatement(target, step);
        struct statementRecord* leave = newStatement(nullStatement);
        struct statementRecord* check = genConditionalStatement(ln,
            clpBooleanCheck(syms, wraps), leave, leave, 0, 0, nullState);
        check->u.c.falsePart = advance;
        stLast->next = check;
        s2->next = genWhileStatement(ln, clpBooleanCheck(syms, test),
                                     stFirst, advance, nullState);
        return s2;
    }

    struct statementRecord* is = genAssignmentStatement
    (
        target,
        generateBinaryOperator(syms, newString(descending ? "minus" : "plus"),
        target,
        integerConstant(1))
    );

    stLast->next = is;
    s2->next = genWhileStatement(ln, clpSource() ? clpBooleanCheck(syms, test) : test, stFirst, is, nullState);

    return s ? s : s2;
}


struct expressionRecord* generateArrayLiteral
(
    struct symbolTableRecord* syms,
    struct list* exps
)
{
    // There must be at least one expression
    if (length(exps) < 1)
    {
        yyerror("must be at least one expression in array literal");
    }

    // Make sure they are all the same type
    struct typeRecord* baseType = 0;
    for (struct list* p = exps; p; p = p->next)
    {
        struct expressionRecord* e = (struct expressionRecord*) p->value;
        if (baseType == 0)
        {
            baseType = e->resultType;
        }
        else if (!typeConformable(baseType, e->resultType))
        {
            yyerror("all expressions in array literal must be same type");
        }
    }

    // Find symbol for array
    struct expressionRecord* ae = lookupIdentifier(syms, "array");

    // Diddle with the types for array
    struct symbolRecord* s = newSymbolRecord(0, argumentSymbol);
    s->u.a.form = byValue;
    s->u.a.typ = baseType;
    struct typeRecord* rt = checkQualifications
    (
        ae->resultType,
        newList((char*) s, 0)
    );
    if (rt->ttyp != resolvedType)
    {
        yyerror("confusing case in generateArrayLiteral");
    }
    if (rt->u.r.baseType->ttyp != classDefType)
    {
        yyerror("another confusing case in generateArrayLiteral");
    }

    // Make the expression that represents the arguments
    struct expressionRecord* arge = newExpression(doSpecialCall);
    arge->u.c.index = 15;
    arge->u.c.args = newList((char*) integerConstant(length(exps)),
    reverse(exps));

    // Now build the array
    struct expressionRecord* e = newExpression(buildInstance);
    e->u.n.table = ae;
    e->u.n.size = 4;  // length(exps);
    e->u.n.args = newList((char*) integerConstant(1),
    newList((char*) integerConstant(length(exps)),
    newList((char*) arge, 0)));
    e->resultType = fixResolvedType(rt->u.r.baseType->u.q.baseType, rt);

    return e;
}


struct expressionRecord* genPatternMatch
(
    struct symbolTableRecord* syms,
    struct expressionRecord* base,
    struct expressionRecord* theclass,
    struct list* args
)
{
    struct typeRecord* bt = base->resultType;
    if (bt && bt->ttyp == constantType) bt = bt->u.u.baseType;
    if (bt && bt->ttyp == fixedArrayType)
        yyerror("class patterns cannot match fixed arrays");
    /* The existing class-pattern runtime copies slots without checking
       types. Never let a raw fixed-array backing escape via that path. */
    if (clpSource() && theclass->resultType->ttyp == qualifiedType &&
        theclass->resultType->u.q.qualifiers &&
        ((struct typeRecord*)theclass->resultType->u.q.qualifiers->value)->ttyp == genericParameterType)
        yyerror("class patterns on revised generic classes are not supported");
    if (clpSource() && args)
    {
        struct typeRecord* ct = theclass->resultType;
        if (ct->ttyp != classDefType)
            yyerror("class patterns with bindings require a named class");
        struct typeRecord* c = ct->u.q.baseType;
        if (c->ttyp != classType || length(args) > c->u.c.symbols->size - 2)
            yyerror("too many class pattern bindings");
        for (struct list* q = c->u.c.symbols->firstSymbol; q; q = q->next)
        {
            struct symbolRecord* field = (struct symbolRecord*)q->value;
            if (field->styp == varSymbol && field->u.v.location >= 2 &&
                field->u.v.location < length(args) + 2 &&
                field->u.v.typ->ttyp == fixedArrayType)
                yyerror("class patterns cannot bind fixed arrays");
            if (field->styp == varSymbol && field->u.v.location >= 2 &&
                field->u.v.location < length(args) + 2 &&
                (field->u.v.typ->ttyp == appliedType || usesGenericParameter(field->u.v.typ)))
                yyerror("class patterns cannot bind revised generic fields");
        }
    }
    struct expressionRecord* e = newExpression(patternMatch);
    e->u.p.base = base;
    e->u.p.class = theclass;

    // Now make references from all the expressions
    struct list* p = 0;
    for (; args; args = args->next)
    {
        struct expressionRecord* f = lookupIdentifier(syms, args->value);
        if (f == 0)
        {
            yyserror("unknown identifier ", args->value);
        }
        if (f->resultType && f->resultType->ttyp == fixedArrayType)
            yyerror("class patterns cannot bind fixed arrays");
        if (f->resultType && (f->resultType->ttyp == appliedType ||
                             usesGenericParameter(f->resultType)))
            yyerror("class patterns cannot bind revised generic values");
        if (f->operator != getOffset)
        {
            yyerror("variable in pattern must be local\n");
        }
        struct expressionRecord* ne = newExpression(makeReference);
        ne->u.o.base = f->u.o.base;
        ne->u.o.location = f->u.o.location;
        ne->u.o.symbol = f->u.o.symbol;
        p = newList((char*) ne, p);
    }

    e->u.p.args = p;
    e->resultType = booleanType;

    return e;
}


// -----------------------------------------------------------------------------
