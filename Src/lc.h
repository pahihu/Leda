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
/// Title: Structures used in the lc leda compiler
// -----------------------------------------------------------------------------

#ifndef lc_h
#define lc_h
#include "numeric.h"

// -----------------------------------------------------------------------------
///  List
// -----------------------------------------------------------------------------

//- List is a polymorphic list structure.
//  casts are used to convert pointers of various types to
//  pointers to char

struct list
{
    char* value;
    struct list * next;
};

struct list* newList(char*, struct list*);
struct list* reverse(struct list*);


// -----------------------------------------------------------------------------
///  Symbol Tables
// -----------------------------------------------------------------------------

//- Symbol Tablesare represented just as lists of symbol records

enum forms
{
    byValue,
    byName,
    byReference
};

enum symbolTypes
{
    varSymbol,
    typeSymbol,
    classDefSymbol,
    functionSymbol,
    argumentSymbol,
    constSymbol,
    sharedSymbol
};

struct symbolRecord
{
    char* name;
    enum symbolTypes styp;
    /* A local name for something that lives at program scope */
    int programScope;
    /* An instance member declared with a method type. It holds a function
       whose first parameter is the receiver. */
    int methodMember;
    union
    {
        struct         // variable Symbols
        {
            int location;
            struct typeRecord* typ;
        } v;

        struct         // shared variable symbols (virtual class-table slots)
        {
            int location;
            int ownerLocation;
            int storageLocation;
            struct typeRecord* typ;
        } shared;

        struct         // type Symbols
        {
            struct typeRecord* typ;
        } t;

        struct         // class definition symbols
        {
            int location;
            struct typeRecord* typ;
        } c;

        struct         // function symbols
        {
            int location;
            int inherited;
            int genericDependent;
            char* alias; /* optional revised method overload name */
            struct typeRecord* typ;
            struct statementRecord* code;
        } f;

        struct         // arguments
        {
            int location;
            struct typeRecord* typ;
            enum forms form;
        } a;

        struct         // constant symbols
        {
            int location;
            struct expressionRecord* val;
            struct typeRecord* typ;
            int lineNumber;
        } s;
    } u;
};

enum tableTypes
{
    globals,
    functionTable,
    classTable
};

struct symbolTableRecord
{
    enum tableTypes ttype;
    struct symbolTableRecord* surroundingContext;
    struct typeRecord* definingType;
    struct list* firstSymbol;
    int size;

    union
    {
        struct         //  function tables
        {
            struct symbolRecord* theFunctionSymbol;
            int argumentLocation;
            struct typeRecord* inheritedFunctionType;
        } f;

        struct        // class tables
        {
            struct list* methodTable;
            int methodTableSize;
        } c;
    } u;
};

struct symbolTableRecord* newSymbolTable
(
    enum tableTypes,
    struct symbolTableRecord*
);

struct symbolRecord* newSymbolRecord(char*, enum symbolTypes);

struct symbolRecord* addVariable
(
    struct symbolTableRecord*,
    char*,
    struct typeRecord*
);

void addSharedVariable(struct symbolTableRecord*, char*, struct typeRecord*);

void addNewSymbol(struct symbolTableRecord*, struct symbolRecord*);

struct symbolRecord* lookupLocal(struct symbolTableRecord*, char*);

struct symbolRecord* lookupSymbol(struct symbolTableRecord*, char*);

struct symbolTableRecord* addFunctionSymbol
(
    struct symbolTableRecord* syms,
    char* name,
    struct list* ta
);

struct symbolRecord* argumentNumber(struct typeRecord* t, int n);


// -----------------------------------------------------------------------------
/// Types
// -----------------------------------------------------------------------------

struct typeRecord* newFunctionType(struct list*, struct typeRecord*);

enum typeForms
{
    functionType,
    classType,
    qualifiedType,
    unresolvedType,
    resolvedType,
    classDefType,
    constantType,
    fixedArrayType,
    genericParameterType,
    appliedType,
    constructorSelectionType /* expression-only explicit initializer arguments */
};

struct typeRecord
{
    enum typeForms ttyp;
    union
    {

        struct  // functionType
        {
            struct list* argumentTypes;
            struct typeRecord* returnType;
            int revisedSignature;
            int methodReceiver; /* last (first source) argument must match exactly */
        }f;

        struct         // class type
        {
            struct typeRecord* parent;
            struct symbolTableRecord* symbols;
            struct ledaValue * staticTable;
            int enumeration;
            int revisedClass;
            int globalLocation;
            struct typeRecord* genericType;
        }c;

        struct  // qualified types
        {
            struct list* qualifiers;
            struct typeRecord* baseType;
        } q;

        struct  // explicitly specialized constructor selection
        {
            struct typeRecord* classExpression;
            struct list* types;
        } constructor;

        struct  // revised fixed arrays
        {
            LedaInt lower, upper;
            struct typeRecord* element;
        } array;

        struct  // unresolved types, constant types
        {
            struct typeRecord* baseType;
        } u;

        struct  // resolved types
        {
            struct list* patterns;
            struct list* replacements;
            struct typeRecord* baseType;
        } r;
    } u ;
};

struct typeRecord* newTypeRecord(enum typeForms);

struct typeRecord* newConstantType(struct typeRecord*);
struct typeRecord* revisedSelfType(struct typeRecord*);
int usesGenericParameter(struct typeRecord*);
struct typeRecord* newFixedArrayType(LedaInt, LedaInt, struct typeRecord*);

void addFunctionArguments
(
    struct symbolTableRecord*,
    struct list*,
    struct typeRecord*
);

struct list* enterFunctionArguments
(
    struct symbolTableRecord*,
    struct list*
);

struct symbolRecord* newClassSymbol
(
    struct symbolTableRecord*,
    struct symbolTableRecord*,
    char*
);

struct typeRecord* newQualifiedType
(
    struct symbolTableRecord* syms,
    struct list* qualifiers,
    struct typeRecord* t
);

int isRevisedGenericFunction(struct typeRecord*);
int revisedFunctionAcceptsTypes(struct typeRecord*, struct list*);
struct typeRecord* inferRevisedFunction(struct typeRecord*, struct list*);
int genericBoundsMatch(struct list*, struct list*);
struct typeRecord* newRevisedQualifiedType(struct symbolTableRecord*, struct list*, struct typeRecord*);

struct typeRecord* fixResolvedType(struct typeRecord*, struct typeRecord*);

void fillInClass(struct typeRecord*, struct list*, struct typeRecord*);

struct typeRecord* checkFunction(struct typeRecord* t);

struct list* newTypelist
(
    struct typeRecord* t,
    enum forms stform,
    struct list* old
);

extern struct typeRecord* objectType;
extern struct typeRecord* booleanType;
extern struct typeRecord* integerType;
extern struct typeRecord* realType;
extern struct typeRecord* stringType;
extern struct typeRecord* characterType;
extern struct typeRecord* trueType;
extern struct typeRecord* falseType;
extern struct typeRecord* relationType;;
extern struct typeRecord* undefinedType;;
extern struct typeRecord* ClassType;


// -----------------------------------------------------------------------------
/// Arguments
// -----------------------------------------------------------------------------

struct argumentRecord
{
    char* name;
    enum forms stform;
    struct typeRecord* theType;
};

struct argumentRecord* newArgument
(
    char*,
    struct typeRecord*,
    enum forms
);

struct list* buildArgumentList
(
    struct list*,
    enum forms,
    struct typeRecord*,
    struct list*
);


// -----------------------------------------------------------------------------
/// Function declarations
// -----------------------------------------------------------------------------

extern char* fileName;
extern int linenumber;
extern char *yytext;

int yyerror(char*);
void yyserror(char*, char*);
extern void openInputFile(char * name);

struct symbolTableRecord* initialCreation();

struct typeRecord* checkType(struct symbolRecord*);
struct typeRecord* checkClass(struct typeRecord*);
struct typeRecord* checkQualifications(struct typeRecord*, struct list*);
void beginTypeQualifications(void);
void finishTypeQualifications(void);
struct expressionRecord* checkExpression(struct symbolRecord*);

/* Interned text is immutable and lives for the process lifetime. */
char* newString(char*);

/* Symbols for local declarations carry a space and a serial number, which
   no source identifier can contain. Do not show that part to programs. */
void uniqueName(struct symbolTableRecord* syms, char* name);
char* printedName(const char* name);
void addProgramAlias(struct symbolTableRecord* syms, const char* name,
                     struct symbolRecord* target);

void addConstant
(
    struct symbolTableRecord* syms,
    char* name,
    struct expressionRecord* value
);

void addTypeDeclaration
(
    struct symbolTableRecord* syms,
    char* name,
    struct typeRecord* typ
);

void fillInParent
(
    struct typeRecord* theClass,
    struct typeRecord* theParent,
    struct list* typeArgs
);

int typeConformable(struct typeRecord* a, struct typeRecord* b);
int revisedMethodOverride(struct typeRecord*, struct typeRecord*);

int length(struct list* p);


// -----------------------------------------------------------------------------
#endif // lc_h
// -----------------------------------------------------------------------------
