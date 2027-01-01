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
/// Title: Revised Leda Grammar
///  Description:
//    Revision August 26, 1993
// -----------------------------------------------------------------------------

%token INCLUDEkw DEFINEDkw
%token CONSTkw VARkw TYPEkw CLASSkw FUNCTIONkw OFkw SHAREDkw METHODkw
%token BYNAME BYREF
%token BEGINkw ENDkw RETURNkw IFkw THENkw ELSEkw WHILEkw DOkw ISkw
%token FORkw TOkw DOWNTOkw REPEATkw UNTILkw
%token BINARYOP PLUSop MINUSop TIMESop
%token ANDop ORop NOT
%token RELATIONALOP LEFTARROW
%token ID CONSTANT CFUNCTIONkw
%token RCONSTANT ICONSTANT SCONSTANT CCONSTANT
%token COLON SEMI ASSIGN  COMMA ARROW PERIOD TYPEAPPLY
%token LEFTPAREN RIGHTPAREN LEFTBRACK RIGHTBRACK RANGEkw INDEX_MODE QUALIFY_MODE
%token BOUND_ID
%nonassoc TYPE_NAME
%nonassoc MEMBER_NAME
%nonassoc TYPEAPPLY
%nonassoc LEFTPAREN

%{

#define VERSION "beta leda version 0.71 (23 Sep 2015)\n"

#include "lc.h"
#include "interp.h"
#include "memory.h"
#include <string.h>
#include <stdio.h>

struct symbolTableRecord* syms = 0;
struct symbolTableRecord* globalSyms = 0;

int justParse = 0;
int clpMode = 0;
/* A bracket prefix is reduced before its contents are scanned. The parser
   tells the lexer which grammar to use based on the already typed receiver. */
int bracketModeToken = 0;
int scanArrayBoundName = 0;

int isArrayBoundName(char* name)
{
    for (struct symbolTableRecord* table = syms; table; table = table->surroundingContext)
    {
        struct symbolRecord* s = lookupLocal(table, name);
        if (s) return s->styp == constSymbol;
    }
    return 0;
}

static LedaInt arrayBoundName(char* name)
{
    struct symbolRecord* s = lookupSymbol(syms, name);
    if (s->styp != constSymbol || s->u.s.val->operator != genIntegerConstant ||
        s->u.s.val->u.i.value < 0)
        yyerror("array bound must be a nonnegative literal integer constant");
    return s->u.s.val->u.i.value;
}

/* The standard library implement the ordinary boxed Boolean and
   continuation ABI. Its source is compiled in the original dialect. */
int standardLibrarySource(void)
{
    const char* name = fileName;
    for (const char* p = fileName; *p; ++p)
        if (*p == '/' || *p == '\\') name = p + 1;
    return !strcmp(name, "std.led");
}

int clpSource(void)
{
    return clpMode && !standardLibrarySource();
}

int legacyCharacterShadowing(void)
{
    return !clpMode && !standardLibrarySource();
}

static struct typeRecord* predicateType(struct typeRecord* t)
{
    return clpSource() && t == booleanType ? relationType : t;
}
/* Method table entries keep a stable code anchor, even when a subclass
   is declared before the inherited method's separately written body. */
static struct list* pendingMethods;

static void declareMethodType(struct list* names, struct typeRecord* declared, char* alias)
{
    for (names = reverse(names); names; names = names->next)
    {
        struct symbolRecord* prior = lookupLocal(syms, names->value);
        char* inheritedAlias = prior && prior->styp == functionSymbol ? prior->u.f.alias : 0;
        if (inheritedAlias && alias && strcmp(inheritedAlias, alias))
            yyerror("cannot change inherited method alias");
        char* effectiveAlias = alias ? alias : inheritedAlias;
        struct typeRecord* body = isRevisedGenericFunction(declared) ? declared->u.q.baseType : declared;
        if ((!strcmp(names->value, "new") || (effectiveAlias && !strcmp(effectiveAlias, "new"))) &&
            (body->ttyp != functionType || body->u.f.returnType))
            yyerror("constructor method must be a procedure");
        struct symbolTableRecord* m = addFunctionSymbol(syms, names->value, 0);
        m->u.f.theFunctionSymbol->u.f.alias = effectiveAlias;
        if (m->u.f.inheritedFunctionType &&
            !revisedMethodOverride(m->u.f.inheritedFunctionType, declared))
            yyerror("incompatible revised method override");
        m->u.f.theFunctionSymbol->u.f.typ = declared;
        m->u.f.theFunctionSymbol->u.f.genericDependent = usesGenericParameter(declared);
        pendingMethods = newList((char*)m->u.f.theFunctionSymbol, pendingMethods);
    }
}

/* Instance members with a method type. Following the coercion rules of the
   revised definition, the stored value is a function which takes the
   receiver first. Parameter lists are in reverse source order. */
static void declareMethodMembers(struct list* names, struct typeRecord* declared)
{
    struct typeRecord* self = revisedSelfType(syms->definingType);
    struct typeRecord* signature = isRevisedGenericFunction(declared)
        ? declared->u.q.baseType : declared;
    signature->u.f.argumentTypes = reverse(newTypelist(self, byValue,
        reverse(signature->u.f.argumentTypes)));
    signature->u.f.revisedSignature = 1;
    signature->u.f.methodReceiver = 1;
    for (names = reverse(names); names; names = names->next)
        addVariable(syms, names->value, declared)->methodMember = 1;
}

/* Unknown class names in revised member types introduce nominal forward
   declarations in the enclosing program type section. No layout or
   executable code may use an incomplete class. Generic applications
   retain the same qualifier-list nodes when its real header is parsed. */
static struct list* forwardClasses;

static struct typeRecord* memberTypeName(char* name, struct list* args, int applied)
{
    int member = 0;
    for (struct symbolTableRecord* table = syms; table; table = table->surroundingContext)
    {
        struct symbolRecord* s = lookupLocal(table, name);
        if (s) return checkType(s);
        if (table->ttype == classTable && table->definingType->u.c.revisedClass &&
            table->definingType->u.c.parent)
            member = 1;
    }
    if (!clpSource() || !member) return checkType(lookupSymbol(syms, name));

    struct typeRecord* t = newTypeRecord(classType);
    t->u.c.revisedClass = 1;
    struct symbolRecord* s = newSymbolRecord(name, classDefSymbol);
    s->u.c.location = globalSyms->size++;
    t->u.c.globalLocation = s->u.c.location;
    s->u.c.typ = t;
    if (applied)
    {
        struct typeRecord* q = newTypeRecord(qualifiedType);
        q->u.q.baseType = t;
        for (; args; args = args->next)
        {
            struct typeRecord* formal = newTypeRecord(genericParameterType);
            formal->u.u.baseType = objectType;
            q->u.q.qualifiers = newList((char*)formal, q->u.q.qualifiers);
        }
        t->u.c.genericType = s->u.c.typ = q;
    }
    addNewSymbol(globalSyms, s);
    forwardClasses = newList((char*)s, forwardClasses);
    return s->u.c.typ;
}

static char* hiddenName(const char* name, const char* suffix)
{
    char buffer[256];
    if (snprintf(buffer, sizeof buffer, "%s%s", name, suffix) >= (int)sizeof buffer)
        yyerror("identifier too long");
    return newString(buffer);
}

/* The local class being declared, and its name in the source. */
static struct symbolRecord* localClass;
static char* localClassName;

static struct symbolRecord* startLocalClass(char* name)
{
    for (struct symbolTableRecord* t = syms; t != globalSyms;
         t = t->surroundingContext)
        for (struct list* p = t->firstSymbol; p; p = p->next)
        {
            struct symbolRecord* s = (struct symbolRecord*)p->value;
            if (s->styp == typeSymbol &&
                s->u.t.typ->ttyp == genericParameterType)
                yyerror("classes local to a generic subprogram are not supported");
        }
    uniqueName(syms, name);
    static unsigned serial;
    char suffix[32];
    snprintf(suffix, sizeof suffix, " %u", serial++);
    localClass = newClassSymbol(globalSyms, globalSyms,
                                hiddenName(name, suffix));
    localClassName = name;
    checkClass(localClass->u.c.typ)->u.c.symbols->surroundingContext = syms;
    return localClass;
}

static struct symbolRecord* startRevisedClass(char* name)
{
    if (syms != globalSyms) return startLocalClass(name);
    struct symbolRecord* s = lookupLocal(syms, name);
    for (struct list* p = forwardClasses; p; p = p->next)
        if (p->value == (char*)s)
        {
            struct typeRecord* t = checkClass(s->u.c.typ);
            if (t->u.c.symbols) break;
            t->u.c.symbols = newSymbolTable(classTable, syms);
            t->u.c.symbols->definingType = t;
            return s;
        }
    return newClassSymbol(syms, globalSyms, name);
}

static void finishRevisedClassParameters(struct symbolRecord* s, struct list* args)
{
    struct typeRecord* t = syms->definingType;
    int forward = 0;
    for (struct list* p = forwardClasses; p; p = p->next)
        if (p->value == (char*)s) { forward = 1; break; }
    struct typeRecord* prior = s->u.c.typ;
    if (forward && ((prior->ttyp == qualifiedType) != (args != 0) ||
        (args && length(prior->u.q.qualifiers) != length(args))))
        yyserror("forward class type parameters do not match declaration: %s", s->name);
    if (!args) return;
    struct typeRecord* q = newQualifiedType(syms, args, t);
    if (forward)
    {
        struct list* p = prior->u.q.qualifiers;
        struct list* r = q->u.q.qualifiers;
        for (; p; p = p->next, r = r->next) p->value = r->value;
        t->u.c.genericType = s->u.c.typ = prior;
    }
    else s->u.c.typ = q;
}

/* Done after the type parameters, which change the type of the symbol. */
static void nameLocalClass(struct symbolRecord* s)
{
    if (s != localClass) return;
    addProgramAlias(syms->surroundingContext, localClassName, s);
    localClass = 0;
}

static void finishTypeSection(void)
{
    for (struct list* p = forwardClasses; p; p = p->next)
    {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (!checkClass(s->u.c.typ)->u.c.staticTable)
            yyserror("forward class not defined in type section: %s", s->name);
    }
    forwardClasses = 0;
    finishTypeQualifications();
}

static void beginMethod(char* cls, char* name)
{
    struct symbolRecord* c = lookupLocal(syms, cls);
    struct typeRecord* clsType = c && c->styp == classDefSymbol ? checkClass(c->u.c.typ) : 0;
    if (!clsType || !clsType->u.c.revisedClass)
        yyerror("method definition requires a local revised class");
    struct symbolTableRecord* members = clsType->u.c.symbols;
    struct symbolRecord* m = lookupLocal(members, name);
    struct list* p;
    for (p = pendingMethods; p; p = p->next)
        if (p->value == (char*)m) break;
    if (!p || m->u.f.code->next)
        yyerror("method not declared here or already defined");
    /* Reuse the ordinary method frame setup, but retain the declaration's
       code and signature for all earlier references and inherited tables. */
    struct statementRecord* code = m->u.f.code;
    struct typeRecord* sig = m->u.f.typ;
    m->u.f.inherited = 1;
    syms = addFunctionSymbol(members, name, 0);
    m->u.f.code = code;
    syms->u.f.inheritedFunctionType = isRevisedGenericFunction(sig) ? sig->u.q.baseType : sig;
    if (isRevisedGenericFunction(sig)) syms->definingType->u.f.revisedSignature = 1;
    m->u.f.typ = sig;
}

/* Parse each bound with earlier formals in scope, then move the
   already-created formal identities into the real declaration scope. */
static struct list* parsedRevisedParameter(char* name, struct typeRecord* bound)
{
    if (lookupLocal(syms, name)) yyerror("duplicate type parameter");
    struct typeRecord* formal = newTypeRecord(genericParameterType);
    formal->u.u.baseType = bound;
    struct symbolRecord* sym = newSymbolRecord(name, typeSymbol);
    sym->u.t.typ = formal;
    addNewSymbol(syms, sym);
    return newList((char*)newArgument(name, formal, byValue), 0);
}

static void bindMethodParameters(struct list* args)
{
    struct typeRecord* sig = syms->u.f.theFunctionSymbol->u.f.typ;
    if (!isRevisedGenericFunction(sig) || length(sig->u.q.qualifiers) != length(args))
        yyerror("method type parameters do not match declaration");
    struct list* formals = 0;
    for (struct list* p = args; p; p = p->next)
        formals = newList((char*)((struct argumentRecord*)p->value)->theType, formals);
    if (!genericBoundsMatch(sig->u.q.qualifiers, reverse(formals)))
        yyerror("method type parameter bound does not match declaration");
    struct list* p = sig->u.q.qualifiers;
    for (; p; p = p->next, args = args->next)
    {
        struct argumentRecord* a = (struct argumentRecord*)args->value;
        if (lookupLocal(syms, a->name)) yyerror("duplicate type parameter");
        struct symbolRecord* sym = newSymbolRecord(a->name, typeSymbol);
        sym->u.t.typ = (struct typeRecord*)p->value;
        addNewSymbol(syms, sym);
    }
}

static struct typeRecord* genericSignature(struct list* args)
{
    if (!clpSource()) yyerror("revised type parameters require --clp");
    syms = newSymbolTable(functionTable, syms);
    return newRevisedQualifiedType(syms, args, newTypeRecord(functionType));
}

static struct typeRecord* finishGenericSignature(struct typeRecord* q,
                    struct list* args, struct typeRecord* result)
{
    q->u.q.baseType->u.f.argumentTypes = args;
    q->u.q.baseType->u.f.returnType = predicateType(result);
    syms = syms->surroundingContext;
    return q;
}

static void finishMethodHeader(struct list* args, struct typeRecord* result)
{
    struct typeRecord* decl = syms->u.f.inheritedFunctionType;
    addFunctionArguments(syms, args, result);
    if (!typeConformable(decl, syms->definingType) ||
        !typeConformable(syms->definingType, decl))
        yyerror("method definition does not match declaration");
}

/* Enum constants are ordinary GC-traced instances, not integers with
   interchangeable types. Build all members before linking the cyclic ring. */
/* names are the symbols to define and printed what print() shows for each;
   both are in reverse declaration order. */
static void declareProgramEnumeration(char* name, struct list* names,
                                      struct list* printed)
{
    struct symbolRecord* cls = newClassSymbol(syms, globalSyms, name);
    struct typeRecord* t = cls->u.c.typ;
    struct typeRecord* parent = checkType(lookupSymbol(syms, "Leda_enum"));
    fillInParent(t, parent, newTypelist(t, byValue, 0));
    buildClassTable(cls);
    names = reverse(names);
    printed = reverse(printed);
    int ordinal = 0;
    for (struct list* p = names; p; p = p->next)
    {
        struct list* a = newList((char*)integerConstant(ordinal++), 0);
        a = newList((char*)stringConstant(printed->value), a);
        printed = printed->next;
        addConstant(syms, p->value, generateFunctionCall(syms,
                    lookupIdentifier(syms, name), a, 1));
    }

    t->u.c.enumeration = 1;
    struct expressionRecord* init = lookupIdentifier(syms, "NIL");
    struct list* last = names;
    while (last->next) last = last->next;
    struct list* prev = last;
    for (struct list* p = names; p; prev = p, p = p->next)
    {
        struct expressionRecord* value = lookupIdentifier(syms, p->value);
        struct expressionRecord* next = lookupIdentifier(syms,
                                      (p->next ? p->next : names)->value);
        struct expressionRecord* previous = lookupIdentifier(syms, prev->value);
        struct expressionRecord* a = newExpression(commaOp);
        a->u.a.left = genAssignment(lookupField(value, t, "Leda_enumNext"), next);
        struct expressionRecord* b = newExpression(commaOp);
        b->u.a.left = genAssignment(lookupField(value, t, "Leda_enumPrevious"), previous);
        b->u.a.right = init;
        a->u.a.right = b;
        a->resultType = init->resultType;
        b->resultType = init->resultType;
        init = a;
    }
    char hidden[64];
    static unsigned serial;
    snprintf(hidden, sizeof hidden, " Leda enum initializer %u", serial++);
    addConstant(syms, newString(hidden), init);
}


/* A local enumeration has one type and one set of constant objects for the
   whole program, so that equality (object identity) holds between different
   activations. They are declared at program scope under names that no source
   program can spell; the enclosing function gets local names for them. */
static void declareEnumeration(char* name, struct list* names)
{
    if (!clpSource()) yyerror("enumeration requires --clp");
    if (syms == globalSyms)
    {
        struct list* printed = 0;
        for (struct list* p = names; p; p = p->next)
            printed = newList(p->value, printed);
        declareProgramEnumeration(name, names, reverse(printed));
        return;
    }
    if (syms->ttype != functionTable)
        yyerror("enumerations cannot be declared in a class");

    static unsigned serial;
    char hidden[64];
    snprintf(hidden, sizeof hidden, " %u", serial++);

    struct list* local = 0;      /* source names, in declaration order */
    struct list* program = 0;    /* hidden names, in reverse, like idlist */
    for (struct list* p = names; p; p = p->next)
    {
        for (struct list* q = local; q; q = q->next)
            if (!strcmp(p->value, q->value))
                yyerror("enumeration constant names must be unique");
        local = newList(p->value, local);
    }
    for (struct list* p = local; p; p = p->next)
        program = newList(hiddenName(p->value, hidden), program);

    struct symbolTableRecord* enclosing = syms;
    char* typeName = hiddenName(name, hidden);
    syms = globalSyms;
    /* reversing local again gives the order of names */
    struct list* printed = 0;
    for (struct list* p = local; p; p = p->next)
        printed = newList(p->value, printed);
    declareProgramEnumeration(typeName, program, printed);
    syms = enclosing;

    addTypeDeclaration(syms, name, checkType(lookupSymbol(globalSyms, typeName)));
    for (struct list* p = local; p; p = p->next)
        addProgramAlias(syms, p->value,
                        lookupSymbol(globalSyms, hiddenName(p->value, hidden)));
}

static const char* cOutput;
static int initialMemorySize = 200000;
/* The expanded std.led class tables no longer fit some book programs
   in the original 800-slot default. Explicit -s limits remain exact. */
static int initialStaticMemorySize = 1600;

void doInclude(char*);

int yylex (void);

%}

%union
{
    char*                       c;
    struct expressionRecord*    e;
    enum forms                  f;
    int                         i;
    struct list*                l;
    LedaReal                    r;
    LedaInt                     integer;
    struct statementRecord*     s;
    struct typeRecord*          t;
    struct symbolRecord*        y;
    struct
    {
        struct statementRecord* first;
        struct statementRecord* last;
    } sp;
    struct
    {
        char* name;
        struct expressionRecord* named;
    } identifier;
}

%type <c> ID SCONSTANT RELATIONALOP BINARYOP BOUND_ID arrayTypePrefix
%type <c> ANDop ORop PLUSop MINUSop TIMESop
%type <e> expression relationalExpression basicExpression
%type <e> andExpression notExpression
%type <e> binaryExpression functionCall procedureCall
%type <e> reference plusExpression timesExpression bracketPrefix
%type <identifier> identifierHead
%type <f> storageForm
%type <i> IFkw RETURNkw WHILEkw FORkw REPEATkw
%type <integer> ICONSTANT CCONSTANT arrayBound
%type <l> idlist typelist opttypelist
%type <l> argumentList optexpressionList expressionList
%type <l> typeArguments valueArguments revisedTypeParameters revisedTypeParameter revisedParameters
%type <r> RCONSTANT
%type <s> body
%type <t> type optReturnType returnType genericMethodPrefix genericFunctionTypePrefix functionExpressionHead
%type <y> classStart classQualifications classheading revisedClassStart revisedClassHeading revisedClassQualifications
%type <sp> statement statements nonReturnStatement nonReturnStatements

%start program

%%
program:
    declarations BEGINkw statements ENDkw SEMI
        {
            for (struct list* p = pendingMethods; p; p = p->next)
                if (!((struct symbolRecord*)p->value)->u.f.code->next)
                    yyserror("method declared but not defined: %s", ((struct symbolRecord*)p->value)->name);
            if (cOutput)
                emitNative(syms, genBody(syms, $3.first), cOutput,
                           initialStaticMemorySize, initialMemorySize);
            else if (justParse == 0)
                beginInterpreter(syms, genBody(syms, $3.first));
        }
    ;

declarations:
    // Nothing
    | declarations declaration
    ;

declaration:
    constdeclarations
    | vardeclarations
    | typedeclarations
    | functiondeclaration
    | classdeclaration
    | methoddeclaration
    | INCLUDEkw SCONSTANT SEMI
        { doInclude($2); }
    ;

constdeclarations:
    CONSTkw constdefinitions
    ;

constdefinitions:
    constdefinition
    | constdefinitions constdefinition
    ;

constdefinition:
    ID ASSIGN expression SEMI
        { addConstant(syms, $1, $3); }
    ;

vardeclarations:
    VARkw vardefinitions
    ;

vardefinitions:
    vardefinition
    | vardefinitions vardefinition
    ;

vardefinition:
    idlist COLON type SEMI
        {
            struct list* p;
            for (p = $1; p; p = p->next)
            {
                addVariable(syms, p->value, $3);
            }
        }
    ;

idlist:
    ID
        { $$ = newList($1, 0); }
    | idlist COMMA ID
        { $$ = newList($3, $1); }
    ;

typedeclarations:
    TYPEkw { if (clpSource()) beginTypeQualifications(); } typedefinitions
        { finishTypeSection(); }
    ;

typedefinitions:
    typedefinition
    | typedefinitions typedefinition
    ;

typedefinition:
    ID COLON type SEMI
        { addTypeDeclaration(syms, $1, $3); }
    | ID ASSIGN type SEMI
        { if (!clpSource()) yyerror("type := requires --clp"); addTypeDeclaration(syms, $1, $3); }
    | ID ASSIGN LEFTPAREN idlist RIGHTPAREN SEMI
        { declareEnumeration($1, $4); }
    | revisedClassHeading revisedMembers revisedShared ENDkw SEMI
        {
            buildClassTable($1);
            syms = syms->surroundingContext;
        }
    ;

revisedClassStart:
    ID ASSIGN CLASSkw
        {
            if (!clpSource()) yyerror("revised class requires --clp");
            if (syms != globalSyms && syms->ttype != functionTable)
                yyerror("classes cannot be declared in a class");
            $$ = startRevisedClass($1);
            struct typeRecord* t = checkClass($$->u.c.typ);
            t->u.c.revisedClass = 1;
            syms = t->u.c.symbols;
        }
    ;

revisedClassQualifications:
    revisedClassStart
        { $$ = $1; finishRevisedClassParameters($$, 0); nameLocalClass($$); }
    | revisedClassStart revisedParameters
        {
            $$ = $1;
            finishRevisedClassParameters($$, $2);
            nameLocalClass($$);
        }
    ;

revisedParameterStart:
    TYPEAPPLY
        {
            if (!clpSource()) yyerror("revised type parameters require --clp");
            syms = newSymbolTable(functionTable, syms);
        }
    ;

revisedParameters:
    revisedParameterStart revisedTypeParameters RIGHTPAREN
        { $$ = $2; syms = syms->surroundingContext; }
    ;

revisedTypeParameters:
    revisedTypeParameter
        { $$ = $1; }
    | revisedTypeParameters COMMA revisedTypeParameter
        { $$ = newList($3->value, $1); }
    ;

revisedTypeParameter:
    ID
        { $$ = parsedRevisedParameter($1, objectType); }
    | ID RELATIONALOP type
        {
            if (strcmp($2, "less") || ($3->ttyp != classType && $3->ttyp != appliedType &&
                                      $3->ttyp != genericParameterType))
                yyerror("type parameter requires a class bound with <");
            $$ = parsedRevisedParameter($1, $3);
        }
    ;

revisedClassHeading:
    revisedClassQualifications
        {
            $$ = $1;
            fillInParent(syms->definingType, checkType(lookupSymbol(syms, "object")), 0);
        }
    | revisedClassQualifications OFkw type
        {
            $$ = $1;
            fillInParent(syms->definingType, $3, 0);
        }
    ;

revisedMembers:
    // empty
    | revisedMembers idlist COLON type SEMI
        {
            for (struct list* p = reverse($2); p; p = p->next)
                addVariable(syms, p->value, $4);
        }
    | revisedMembers idlist COLON METHODkw opttypelist optReturnType SEMI
        { declareMethodMembers($2, newFunctionType($5, predicateType($6))); }
    | revisedMembers idlist COLON genericMethodPrefix opttypelist optReturnType SEMI
        { declareMethodMembers($2, finishGenericSignature($4, $5, $6)); }
    ;

revisedShared:
    // empty
    | SHAREDkw revisedSharedMembers
    ;

revisedSharedMembers:
    revisedSharedMember
    | revisedSharedMembers revisedSharedMember
    ;

revisedSharedMember:
    idlist COLON METHODkw opttypelist optReturnType SEMI
        { declareMethodType($1, newFunctionType($4, predicateType($5)), 0); }
    | idlist COLON METHODkw ID opttypelist optReturnType SEMI
        { declareMethodType($1, newFunctionType($5, predicateType($6)), $4); }
    | idlist COLON genericMethodPrefix opttypelist optReturnType SEMI
        { declareMethodType($1, finishGenericSignature($3, $4, $5), 0); }
    | idlist COLON METHODkw ID revisedParameters
        { $<t>$ = genericSignature($5); }
      opttypelist optReturnType SEMI
        { declareMethodType($1, finishGenericSignature($<t>6, $7, $8), $4); }
    | idlist COLON type SEMI
        {
            for (struct list* p = reverse($1); p; p = p->next)
                addSharedVariable(syms, p->value, $3);
        }
    ;

genericMethodPrefix:
    METHODkw revisedParameters
        { $$ = genericSignature($2); }
    ;

methoddeclaration:
    methodHead declarations body SEMI
        {
            syms->u.f.theFunctionSymbol->u.f.code->next = genBody(syms, $3);
            syms = syms->surroundingContext->surroundingContext;
        }
    ;

methodHead:
    methodDefinitionName valueArguments optReturnType SEMI
        { finishMethodHeader($2, $3); }
    ;

methodDefinitionName:
    methodName
        { if (isRevisedGenericFunction(syms->u.f.theFunctionSymbol->u.f.typ))
              yyerror("method definition requires type parameters"); }
    | methodName revisedParameters
        { bindMethodParameters($2); }
    ;

methodName:
    METHODkw ID PERIOD ID
        { beginMethod($2, $4); }
    ;

type:
    ID %prec TYPE_NAME
        {
            $$ = memberTypeName($1, 0, 0);
            if ($$->ttyp == qualifiedType && !isRevisedGenericFunction($$) && $$->u.q.qualifiers &&
                ((struct typeRecord*)$$->u.q.qualifiers->value)->ttyp == genericParameterType)
                yyerror("revised generic class requires type arguments");
        }
    | ID TYPEAPPLY typelist RIGHTPAREN
        {
            $$ = checkQualifications(memberTypeName($1, $3, 1), $3);
        }
    | arrayTypePrefix typelist RIGHTBRACK
        { $$ = checkQualifications(checkType(lookupSymbol(syms, $1)), $2); }
    | arrayTypePrefix arrayBound RIGHTBRACK OFkw type
        {
            if (!clpSource() || strcmp($1, "array")) yyerror("fixed array declaration requires --clp");
            if ($2 <= 0) yyerror("invalid array size");
            $$ = newFixedArrayType(1, $2, $5);
        }
    | arrayTypePrefix arrayBound RANGEkw arrayBound RIGHTBRACK OFkw type
        {
            if (!clpSource() || strcmp($1, "array")) yyerror("fixed array declaration requires --clp");
            $$ = newFixedArrayType($2, $4, $7);
        }
    | FUNCTIONkw opttypelist
        { $$ = newFunctionType($2, 0); }
    | FUNCTIONkw opttypelist ARROW type
        { $$ = newFunctionType($2, predicateType($4)); }
    | genericFunctionTypePrefix opttypelist optReturnType
        { $$ = finishGenericSignature($1, $2, $3); }
    ;

genericFunctionTypePrefix:
    FUNCTIONkw revisedParameters
        { $$ = genericSignature($2); }
    ;

arrayTypePrefix:
    ID LEFTBRACK
        {
            $$ = $1;
            scanArrayBoundName = clpSource() && !strcmp($1, "array");
        }
    ;

arrayBound:
    ICONSTANT
        {
            if ($1 < 0) yyerror("array bound out of range");
            $$ = $1;
        }
    | MINUSop ICONSTANT
        {
            if ($2 < 0 && $2 != INTPTR_MIN) yyerror("array bound out of range");
            $$ = $2 == INTPTR_MIN ? $2 : -$2;
        }
    | PLUSop ICONSTANT
        {
            if ($2 < 0) yyerror("array bound out of range");
            $$ = $2;
        }
    | BOUND_ID
        { $$ = arrayBoundName($1); }
    | MINUSop BOUND_ID
        { $$ = -arrayBoundName($2); }
    | PLUSop BOUND_ID
        { $$ = arrayBoundName($2); }
    ;

opttypelist:
    LEFTPAREN RIGHTPAREN
        { $$ = 0; }
    | LEFTPAREN typelist RIGHTPAREN
        { $$ = $2; }
    ;

typelist:
    storageForm type
        { $$ = newTypelist($2, $1, 0); }
    | typelist COMMA storageForm type
        { $$ = newTypelist($4, $3, $1); }
    ;

functiondeclaration:
    functionHead declarations body SEMI
        {
            (syms->u.f.theFunctionSymbol)->u.f.code->next = genBody(syms, $3);
            syms = syms->surroundingContext;
        }
    ;

functionHead:
    functionname valueArguments optReturnType SEMI
        { addFunctionArguments(syms, $2, $3); }
    ;

functionname:
    FUNCTIONkw ID typeArguments
        { syms = addFunctionSymbol(syms, $2, $3); }
    | FUNCTIONkw ID revisedParameters
        {
            if (!clpSource()) yyerror("revised type parameters require --clp");
            if (syms->ttype == classTable)
                yyerror("revised parameterized methods require separate definitions");
            syms = addFunctionSymbol(syms, $2, 0);
            syms->u.f.theFunctionSymbol->u.f.typ =
                newRevisedQualifiedType(syms, $3, syms->definingType);
        }
    ;

typeArguments:
    // nothing
        { $$ = 0; }
    | LEFTBRACK argumentList RIGHTBRACK
        { $$ = $2; }
    ;

argumentList:
    storageForm idlist COLON type
        { $$ = buildArgumentList($2, $1, $4, 0); }
    | argumentList COMMA storageForm idlist COLON type
        { $$ = buildArgumentList($4, $3, $6, $1); }
    | argumentList SEMI storageForm idlist COLON type
        {
            if (!clpSource()) yyerror("semicolon-separated parameters require --clp");
            $$ = buildArgumentList($4, $3, $6, $1);
        }
    ;

storageForm:
    // Nothing
        {$$ = byValue; }
    | BYNAME
        {$$ = byName; }
    | BYREF
        {$$ = byReference; }
    | VARkw
        { if (!clpSource()) yyerror("var parameters require --clp"); $$ = byReference; }
    ;

valueArguments:
    LEFTPAREN RIGHTPAREN
        { $$ = 0; }
    | LEFTPAREN argumentList RIGHTPAREN
        { $$ = $2; }
    ;

optReturnType:
    // Nothing
        { $$ = 0; }
    | returnType
        { $$ = $1; }
    ;

returnType:
    ARROW type
        { $$ = $2; }
    ;

classdeclaration:
    classheading declarations ENDkw SEMI
        {
            buildClassTable($1);
            syms = syms->surroundingContext;
        }
    ;

classheading:
    classQualifications SEMI
        {
            struct typeRecord* t = checkType(lookupSymbol(syms, "object"));
            if (checkClass(t) == 0)
            {
                yyerror("unable to find class `object'");
            }
            $$ = $1;
            fillInParent(syms->definingType, t, 0);
        }
    | classQualifications OFkw ID SEMI
        {
            struct typeRecord* t = checkType(lookupSymbol(syms, $3));
            if (checkClass(t) == 0)
            {
                yyserror
                (
                    "non class identifier %s used where class expected",
                    $3
                );
            }
            $$ = $1;
            fillInParent(syms->definingType, t, 0);
        }
    | classQualifications OFkw ID LEFTBRACK typelist RIGHTBRACK SEMI
        {
            struct typeRecord* t = checkType(lookupSymbol(syms, $3));
            if (checkClass(t) == 0)
            {
                yyserror
                (
                    "non class identifier %s used where class expected",
                    $3
                );
            }
            $$ = $1;
            fillInParent(syms->definingType, t, $5);
        }
    ;

classQualifications:
    classStart typeArguments
        {
            $$ = $1;
            if ($2 != 0)
            {
                $$->u.c.typ = newQualifiedType(syms, $2, $1->u.c.typ);
            }
        }
    ;

classStart:
    CLASSkw ID
        {
            $$ = newClassSymbol(syms, globalSyms, $2);
            syms = $$->u.c.typ->u.c.symbols;
        }
    ;

body:
    BEGINkw statements ENDkw
        { $$ = $2.first; }
    | BEGINkw ENDkw
        { $$ = newStatement(nullStatement); }
    ;

statements:
    statement SEMI
        {$$ = $1;}
    | statements statement SEMI
        {
            $$.first = $1.first; $$.last = $2.last;
            $1.last->next = $2.first;
        }
    ;

nonReturnStatements:
    nonReturnStatement SEMI
        {$$ = $1;}
    | nonReturnStatements nonReturnStatement SEMI
        {
            $$.first = $1.first; $$.last = $2.last;
            $1.last->next = $2.first;
        }
    ;

statement:
    reference ASSIGN expression
        { $$.first = $$.last = genAssignmentStatement($1, clpAssignmentValue(syms, $1, $3)); }
    | RETURNkw
        { $$.first = $$.last = genReturnStatement(syms, 0); }
    | RETURNkw expression
        { $$.first = $$.last = genReturnStatement(syms, $2); }
    | reference LEFTARROW expression
        { $$.first = $$.last = genExpressionStatement(generateClpAssignment(syms, $1, $3)); }
    | BEGINkw statements ENDkw
        {
            $$.first = $2.first;
            $$.last = $2.last;
        }
    | BEGINkw ENDkw
        { $$.first = $$.last = newStatement(nullStatement);}
    | IFkw expression THENkw statement
        {
            $$.last = newStatement(nullStatement);
            $$.first = genConditionalStatement
            (
                $1,
                clpBooleanCheck(syms, $2),
                $4.first, $4.last,
                0, 0,
                $$.last
            );
        }
    | IFkw expression THENkw statement ELSEkw statement
        {
            $$.last = newStatement(nullStatement);
            $$.first = genConditionalStatement
            (
                $1,
                clpBooleanCheck(syms, $2),
                $4.first,
                $4.last,
                $6.first,
                $6.last,
                $$.last
            );
        }
    | REPEATkw statement UNTILkw expression
        {
            $$.last = newStatement(nullStatement);
            $$.first = genRepeatStatement($1, clpBooleanCheck(syms, $4),
                                          $2.first, $2.last, $$.last);
        }
    | WHILEkw expression DOkw statement
        {
            $$.last = newStatement(nullStatement);
            $$.first = genWhileStatement
            (
                $1,
                clpBooleanCheck(syms, $2),
                $4.first,
                $4.last,
                $$.last
            );
        }
    | FORkw expression DOkw nonReturnStatement
        {
            $$.first = $$.last = genExpressionStatement
            (
                generateForRelation(syms, clpGoal(syms, $2), 0, $4.first, $4.last)
            );
        }
    | FORkw expression TOkw expression DOkw nonReturnStatement
        {
            $$.first = $$.last = genExpressionStatement
            (
                generateForRelation(syms, clpGoal(syms, $2), clpBooleanCheck(syms, $4), $6.first, $6.last)
            );
        }
    | FORkw reference ASSIGN expression TOkw expression DOkw statement
        {
            $$.last = newStatement(nullStatement);
            $$.first = generateArithmeticForStatement
            (
                $1,
                syms,
                $2,
                $4,
                $6,
                $8.first,
                $8.last,
                $$.last, 0
            );
        }
    | FORkw reference ASSIGN expression DOWNTOkw expression DOkw statement
        {
            $$.last = newStatement(nullStatement);
            $$.first = generateArithmeticForStatement
            (
                $1,
                syms,
                $2,
                $4,
                $6,
                $8.first,
                $8.last,
                $$.last, 1
            );
        }
    | procedureCall
        { $$.first = $$.last = genExpressionStatement($1);}
    | // Empty statement
        { $$.first = $$.last = newStatement(nullStatement); }
    ;

nonReturnStatement:
    reference ASSIGN expression
        { $$.first = $$.last = genAssignmentStatement($1, clpAssignmentValue(syms, $1, $3)); }
    | reference LEFTARROW expression
        { $$.first = $$.last = genExpressionStatement(generateClpAssignment(syms, $1, $3)); }
    | BEGINkw nonReturnStatements ENDkw
        {
            $$.first = $2.first;
            $$.last = $2.last;
        }
    | BEGINkw ENDkw
        { $$.first = $$.last = newStatement(nullStatement);}
    | IFkw expression THENkw nonReturnStatement
        {
            $$.last = newStatement(nullStatement);
            $$.first = genConditionalStatement
            (
                $1,
                clpBooleanCheck(syms, $2),
                $4.first, $4.last, 0, 0, $$.last
            );
        }
    | IFkw expression THENkw nonReturnStatement ELSEkw nonReturnStatement
        {
            $$.last = newStatement(nullStatement);
            $$.first = genConditionalStatement
            (
                $1,
                clpBooleanCheck(syms, $2),
                $4.first, $4.last,
                $6.first, $6.last, $$.last
            );
        }
    | REPEATkw nonReturnStatement UNTILkw expression
        {
            $$.last = newStatement(nullStatement);
            $$.first = genRepeatStatement($1, clpBooleanCheck(syms, $4),
                                          $2.first, $2.last, $$.last);
        }
    | WHILEkw expression DOkw nonReturnStatement
        {
            $$.last = newStatement(nullStatement);
            $$.first = genWhileStatement
            (
                $1,
                clpBooleanCheck(syms, $2), $4.first, $4.last,
                    $$.last
            );
        }
    | FORkw expression DOkw nonReturnStatement
        {
            $$.first = $$.last = genExpressionStatement
            (
                generateForRelation(syms, clpGoal(syms, $2), 0, $4.first, $4.last)
            );
        }
    | FORkw expression TOkw expression DOkw nonReturnStatement
        {
            $$.first = $$.last = genExpressionStatement
            (
                generateForRelation(syms, clpGoal(syms, $2), clpBooleanCheck(syms, $4), $6.first, $6.last)
            );
        }
    | FORkw reference ASSIGN expression TOkw expression DOkw nonReturnStatement
        {
            $$.last = newStatement(nullStatement);
            $$.first = generateArithmeticForStatement
            (
                $1,
                syms,
                $2, $4, $6, $8.first, $8.last, $$.last, 0
            );
        }
    | FORkw reference ASSIGN expression DOWNTOkw expression DOkw nonReturnStatement
        {
            $$.last = newStatement(nullStatement);
            $$.first = generateArithmeticForStatement
            (
                $1,
                syms,
                $2, $4, $6, $8.first, $8.last, $$.last, 1
            );
        }
    | procedureCall
        { $$.first = $$.last = genExpressionStatement($1);}
    | // Empty statement
        { $$.first = $$.last = newStatement(nullStatement); }
    ;

optexpressionList:
    // Nothing
        { $$ = 0; }
    | expressionList
        { $$ = $1; }
    ;

expressionList:
    expression
        { $$ = newList((char*) $1, 0); }
    | expressionList COMMA expression
        { $$ = newList((char*) $3, $1); }
    ;

expression:
    andExpression
        { $$ = $1; }
    | expression ORop andExpression
        {$$ = generateBinaryOperator(syms, $2, $1, $3);}
    ;

andExpression:
    notExpression
        { $$ = $1; }
    | andExpression ANDop notExpression
        {$$ = generateBinaryOperator(syms, $2, $1, $3);}
    ;

notExpression:
    relationalExpression
        { $$ = $1; }
    | NOT notExpression
        { $$ = generateUnaryOperator(syms, "not", $2); }
    | reference ISkw ID LEFTPAREN idlist RIGHTPAREN
        {
            $$ = genPatternMatch(syms, $1,
            lookupIdentifier(syms, $3), $5);
        }
    | reference ISkw ID
        {
            $$ = genPatternMatch(syms, $1,
            lookupIdentifier(syms, $3), 0);
        }
    ;

relationalExpression:
    binaryExpression
        {$$ = $1;}
    | binaryExpression RELATIONALOP binaryExpression
        {$$ = generateBinaryOperator(syms, $2, $1, $3);}
    | reference LEFTARROW binaryExpression
        {$$ = generateLeftArrow(syms, $1, $3); }
    ;

binaryExpression:
    plusExpression
        {$$ = $1;}
    | binaryExpression BINARYOP plusExpression
        {$$ = generateBinaryOperator(syms, $2, $1, $3);}
    ;

plusExpression:
    timesExpression
        {$$ = $1;}
    | plusExpression PLUSop timesExpression
        {$$ = generateBinaryOperator(syms, $2, $1, $3);}
    | plusExpression MINUSop timesExpression
        {$$ = generateBinaryOperator(syms, $2, $1, $3);}
    ;

timesExpression:
    functionCall
        {$$ = $1;}
    | timesExpression TIMESop functionCall
        {$$ = generateBinaryOperator(syms, $2, $1, $3);}
    | MINUSop functionCall
        { $$ = generateUnaryOperator(syms, "negation", $2); }
    ;

procedureCall:
    binaryExpression RELATIONALOP binaryExpression
        { $$ = generateBinaryOperatorStatement(syms, $2, $1, $3); }
    | binaryExpression BINARYOP plusExpression
        { $$ = generateBinaryOperatorStatement(syms, $2, $1, $3); }
    | plusExpression PLUSop timesExpression
        { $$ = generateBinaryOperatorStatement(syms, $2, $1, $3); }
    | plusExpression MINUSop timesExpression
        { $$ = generateBinaryOperatorStatement(syms, $2, $1, $3); }
    | timesExpression TIMESop functionCall
        { $$ = generateBinaryOperatorStatement(syms, $2, $1, $3); }
    | identifierHead LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateIdentifierCall(syms, $1.name, $1.named, 0, $3, 0); }
    | identifierHead TYPEAPPLY typelist RIGHTPAREN LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateIdentifierCall(syms, $1.name, $1.named, $3, $6, 0); }
    | functionCall LEFTPAREN optexpressionList RIGHTPAREN
        {$$ = generateFunctionCall(syms, $1, $3, 0); }
    | functionCall PERIOD ID LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateMemberCall(syms, $1, $3, $5, 0); }
    | functionCall PERIOD ID TYPEAPPLY typelist RIGHTPAREN LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateTypedMember(syms, $1, $3, $5, $8, 0); }
    | CFUNCTIONkw ID LEFTPAREN optexpressionList RIGHTPAREN
        {$$ = generateCFunctionCall($2, $4, 0);}
    ;

functionCall:
    basicExpression
        {$$ = $1; }
    | DEFINEDkw LEFTPAREN expression RIGHTPAREN
        {
            $$ = newExpression(doSpecialCall);
            $$->u.c.index = 22;
            $$->u.c.args = newList((char*) $3, 0);
            $$->resultType = booleanType;
        }
    | identifierHead LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateIdentifierCall(syms, $1.name, $1.named, 0, $3, 1); }
    | identifierHead TYPEAPPLY typelist RIGHTPAREN LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateIdentifierCall(syms, $1.name, $1.named, $3, $6, 1); }
    | identifierHead TYPEAPPLY typelist RIGHTPAREN %prec MEMBER_NAME
        { $$ = generateIdentifierCall(syms, $1.name, $1.named, $3, 0, -1); }
    | functionCall LEFTPAREN optexpressionList RIGHTPAREN
        {$$ = generateFunctionCall(syms, $1, $3, 1); }
    | functionCall PERIOD ID LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateMemberCall(syms, $1, $3, $5, 1); }
    | functionCall PERIOD ID TYPEAPPLY typelist RIGHTPAREN LEFTPAREN optexpressionList RIGHTPAREN
        { $$ = generateTypedMember(syms, $1, $3, $5, $8, 1); }
    | functionCall PERIOD ID TYPEAPPLY typelist RIGHTPAREN %prec MEMBER_NAME
        { $$ = generateTypedMember(syms, $1, $3, $5, 0, -1); }
    | functionCall TYPEAPPLY typelist RIGHTPAREN
        {
            $$ = $1;
            applyExpressionType($$, $3);
        }
    | bracketPrefix QUALIFY_MODE typelist RIGHTBRACK
        {
            $$ = $1;
            applyExpressionType($$, $3);
        }
    | CFUNCTIONkw ID LEFTPAREN optexpressionList RIGHTPAREN returnType
        {$$ = generateCFunctionCall($2, $4, $6);}
    ;

basicExpression:
    reference
        {$$ = $1; }
    | ICONSTANT
        {$$ = integerConstant($1);}
    | CCONSTANT
        {$$ = characterConstant($1);}
    | SCONSTANT
        {$$ = stringConstant($1);}
    | RCONSTANT
        {$$ = realConstant($1); }
    | LEFTPAREN expression RIGHTPAREN
        {$$ = $2;}
    | functionExpressionHead declarations body
        {
            $$ = newExpression(makeClosure);
            $$->u.l.context = newExpression(getCurrentContext);
            $$->u.l.code = genBody(syms, $3);
            $$->resultType = $1;
            syms = syms->surroundingContext;
        }
    | LEFTBRACK expressionList RIGHTBRACK
        {$$ = generateArrayLiteral(syms, $2);}
    ;

bracketPrefix:
    functionCall LEFTBRACK
        {
            $$ = $1;
            bracketModeToken = clpSource() && (!$1->resultType || $1->resultType->ttyp != qualifiedType)
                                ? INDEX_MODE : QUALIFY_MODE;
        }
    ;

/* Capture an actual lexical binding before parsing value arguments.
   Only unresolved names defer alias selection until arguments are known. */
identifierHead:
    ID
        { $$.name = $1; $$.named = lookupNamedIdentifier(syms, $1); }
    ;

reference:
    identifierHead %prec MEMBER_NAME
        { $$ = generateIdentifierCall(syms, $1.name, $1.named, 0, 0, -1); }
    | ID COLON type
        {
            addVariable(syms, $1, $3);
            $$ = lookupIdentifier(syms, $1);
        }
    | bracketPrefix INDEX_MODE expression RIGHTBRACK
        { $$ = generateFixedArrayReference($1, $3); }
    | functionCall PERIOD ID %prec MEMBER_NAME
        {
            $$ = selectMember($1, $3);
        }
    ;

functionExpressionHead:
    FUNCTIONkw valueArguments optReturnType anonymousSeparator
        {
            syms = generateFunctionExpression(syms, $2, predicateType($3));
            $$ = syms->definingType;
        }
    | genericFunctionTypePrefix valueArguments optReturnType anonymousSeparator
        {
            $$ = $1;
            syms->definingType = $1->u.q.baseType;
            syms->definingType->u.f.revisedSignature = 1;
            addFunctionArguments(syms, $2, $3);
        }
    ;

/* The revised paper omits the semicolon before an anonymous body. */
anonymousSeparator:
    SEMI
    | /* empty */
        { if (!clpSource()) yyerror("anonymous function header requires semicolon"); }
    ;

%%

#include "lc.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

void yyserror(char* pattern, char* name)
{
    fprintf(stderr,"%s:%d:[%s] ", fileName, linenumber, yytext);
    fprintf(stderr, pattern, name);
    fprintf(stderr, "\n");
    exit(1);
}

int yyerror(char* s)
{
    fprintf(stderr,"%s:%d:[%s] %s\n", fileName, linenumber, yytext, s);
    exit(1);
}

static char* includeDirectories[10];
static int includeDirTop = 0;

static int testInclude(char* name)
{
    FILE * fid;
    fid = fopen(name, "r");

    if (fid != NULL)
    {
        fclose(fid);
        openInputFile(name);
        return 1;
    }

    return 0;
}

void doInclude(char* name)
{
    int i;
    char namebuffer[256];

    if (testInclude(name)) return;
    for (i = 0; i < includeDirTop; i++)
    {
        int n = snprintf(namebuffer, sizeof(namebuffer), "%s/%s",
                         includeDirectories[i], name);
        if (n < 0 || (size_t)n >= sizeof(namebuffer))
            yyserror("include path too long for %s", name);
        /* The lexer retains fileName until the included file is consumed. */
        if (testInclude(newString(namebuffer))) return;
    }

    yyserror("unable to open include file %s", name);
}

int main(int argc, char** argv)
{
    extern int displayStatements;
    extern int displayOperators;
    extern int displayFunctions;


    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--word-size") == 0)
        {
            printf("%d\n", LEDA_WORD_BYTES);
            return 0;
        }
        else if (strcmp(argv[i], "--clp") == 0)
        {
            clpMode = 1;
        }
        else if (strcmp(argv[i], "-C") == 0)
        {
            if (++i == argc) yyerror("-C requires an output C filename");
            cOutput = argv[i];
        }
        else if (strcmp(argv[i], "-df") == 0)
        {
            displayFunctions = 1;
        }
        else if (strcmp(argv[i], "-ds") == 0)
        {
            displayFunctions = 1;
            displayStatements = 1;
        }
        else if (strcmp(argv[i], "-do") == 0)
        {
            displayFunctions = 1;
            displayStatements = 1;
            displayOperators = 1;
        }
        else if (strcmp(argv[i], "-v") == 0)
        {
            printf(VERSION);
            exit(0);
        }
        else if (strcmp(argv[i], "-p") == 0)
        {
            justParse = 1;
        }
        else if ((argv[i][0] == '-') && (argv[i][1] == 'I'))
        {
            if (argv[i][2])
            {
                includeDirectories[includeDirTop++] = &argv[i][2];
            }
            else
            {
                includeDirectories[includeDirTop++] = argv[++i];
            }
        }
        else if ((argv[i][0] == '-') && (argv[i][1] == 'm'))
        {
            initialMemorySize = atoi(argv[++i]);
        }
        else if ((argv[i][0] == '-') && (argv[i][1] == 's'))
        {
            initialStaticMemorySize = atoi(argv[++i]);
        }
        else if (argv[i][0] == '-')
        {
            yyserror("unknown option %s", argv[i]);
        }
        else
        {
            if (cOutput && justParse) yyerror("-C cannot be combined with -p");
            if (cOutput && !strcmp(cOutput, argv[i])) yyerror("C output must differ from input");
            openInputFile(argv[i]);
            gcinit(initialStaticMemorySize,initialMemorySize);

            // Create global symbol table
            globalSyms = syms = initialCreation();

            // Parse program
            yyparse();
            exit(0);
        }
    }

    yyerror("no input file specified");
}


// -----------------------------------------------------------------------------
