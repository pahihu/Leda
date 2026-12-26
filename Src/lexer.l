%{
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
/// Title: lexical analyzer for Leda
///  Description:
//    Revision August 26, 1993
//    Updated for flex: 23/8/2015
// -----------------------------------------------------------------------------

#include "lc.h"
#include "interp.h"
#include "gram.y.h"
#include <errno.h>
#include <math.h>
#include <string.h>

int     linenumber = 1;
char*   fileName = "no file";

static int input(void);
#define YY_DECL static int lexToken(void)
extern int bracketModeToken, scanArrayBoundName;
extern int isArrayBoundName(char*);
extern int clpSource(void);

struct inputSources
{
    YY_BUFFER_STATE buff;
    struct inputSources* next;
    int lineSave;
    char* fileNameSave;
};

struct inputSources * inputSource = 0;


void openInputFile(char * name)
{
    struct inputSources *p =
        (struct inputSources*) malloc(sizeof(struct inputSources));

    if (p == 0)
    {
        yyerror("out of memory");
    }

    p->lineSave = linenumber;
    p->fileNameSave = fileName;
    p->next = inputSource;

    FILE *fd = fopen(name, "r");
    if (fd != NULL)
    {
        inputSource = p;
        p->buff = yy_create_buffer(fd, YY_BUF_SIZE);

        linenumber = 1;
        fileName = name;
    }
    else
    {
        yyserror("cannot open input file named %s", name);
    }

    yy_switch_to_buffer(p->buff);
}


int yywrap(void)
{
    yy_delete_buffer(YY_CURRENT_BUFFER);

    // Should execution continue?
    if (inputSource == 0) return 1;

    linenumber = inputSource->lineSave;
    fileName = inputSource->fileNameSave;

    struct inputSources *next = inputSource->next;
    free(inputSource);
    inputSource = next;

    if (inputSource == 0) return 1;

    yy_switch_to_buffer(inputSource->buff);

    return 0;
}


// This is a silly hack to save space until we get real garbage collection --
// intended to ensure we have only one copy of any string
static char* strTable[1000];
static int strTop = 0;

char* newString(char * c)
{
    for (int i=0; i<strTop; i++)
    {
        if (strcmp(c, strTable[i]) == 0)
        {
            return strTable[i];
        }
    }

    // Not found, make a new copy
    char* p = (char *) malloc(strlen(c) + 1);
    if (p == 0)
    {
        yyerror("out of memory for string");
    }
    strcpy(p, c);
    strTable[strTop++] = p;
    if (strTop >= 1000)
    {
        yyerror("too many strings");
    }

    #ifdef DEBUG
        printf("created new string %s\n", c);
    #endif

    return p;
}


char* newTextString(char* c)
{
    char* p = c;

    // Skip leading quote mark
    if (p) p++;

    // Remove ending quote mark
    p[strlen(p)-1] = '\0';

    // Make new string
    return newString(p);
}


/* Decode a complete, single-line token. Flex matches the closing delimiter
   before decoding, so an unterminated token cannot consume the next file. */
static int hexDigit(unsigned char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static unsigned int literalByte(const char** cursor, const char* end, int revised)
{
    const char* p = *cursor;
    unsigned int c = (unsigned char)*p++;
    if (c == '\\')
    {
        if (p == end) yyerror("unterminated literal escape");
        c = (unsigned char)*p++;
        switch (c)
        {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'b': c = '\b'; break;
            case '"': case '\\': case '\'': break;
            default:
                if (!revised) break; /* original dialect drops the backslash */
                if (c == 'f') c = '\f';
                else if (c == 'r') c = '\r';
                else if (c == 'x')
                {
                    if (p == end || hexDigit((unsigned char)*p) < 0)
                        yyerror("hex escape requires a digit");
                    c = (unsigned int)hexDigit((unsigned char)*p++);
                    if (p < end && hexDigit((unsigned char)*p) >= 0)
                        c = c * 16 + (unsigned int)hexDigit((unsigned char)*p++);
                }
                else if (c >= '0' && c <= '7')
                {
                    c -= '0';
                    for (int n = 1; n < 3 && p < end && *p >= '0' && *p <= '7'; ++n)
                        c = c * 8 + (unsigned int)(*p++ - '0');
                    if (c > 255) yyerror("octal escape out of byte range");
                }
                else yyerror("unknown literal escape");
                break;
        }
    }
    *cursor = p;
    return c;
}

static char* decodeString(const char* token, size_t size)
{
    char buffer[256];
    size_t n = 0;
    const char* p = token + 1;
    const char* end = token + size - 1;
    int revised = clpSource();
    while (p < end)
    {
        if (n == sizeof(buffer) - 1) yyerror("literal string too long");
        unsigned int c = literalByte(&p, end, revised);
        /* The runtime stores C strings, so accepting a decoded zero
           would silently discard the remainder of the literal. */
        if (!c) yyerror("NUL byte in string literal");
        buffer[n++] = (char)c;
    }
    buffer[n] = '\0';
    return newString(buffer);
}

static LedaInt decodeCharacter(const char* token, size_t size)
{
    const char* p = token + 1;
    const char* end = token + size - 1;
    if (p == end) yyerror("empty character literal");
    if (*p != '\\' && ((unsigned char)*p < 32 || (unsigned char)*p > 126))
        yyerror("character literal requires a printing ASCII byte or escape");
    unsigned int c = literalByte(&p, end, 1);
    if (p != end) yyerror("character literal must contain exactly one byte");
    return (LedaInt)c;
}

static LedaInt decodeInteger(const char* token, int base)
{
    errno = 0;
    char* end;
    uintmax_t value = strtoumax(token, &end, base);
    if (*end || end == token) yyerror("invalid integer literal");
    if (errno == ERANGE || value > UINTPTR_MAX)
        yyerror("integer literal out of range");
    // Native-word bit patterns, including the magnitude of INTPTR_MIN.
    LedaUInt bits = (LedaUInt)value;
    LedaInt result;
    memcpy(&result, &bits, sizeof(bits));
    return result;
}

static void skipComment()
{
    while(1)
    {
        switch(input())
        {
            case EOF: yyerror("unexpected eof in comment");
            case '\n': linenumber++; break;
            case '{': yyerror("nested comment");
            case '}': return;
        }
    }
}

#ifdef DEBUG
    #define lexReturn(x) printf("token %s:%s\n", yytext, #x); return(x)
#else
    #define lexReturn(x) return(x)
#endif

%}

letter      [A-Za-z\_]
digit       [0-9]
id          {letter}({letter}|{digit})*
number      {digit}+(\.{digit}+)?(E[+\-]?{digit}+)?

%%

\n          linenumber++;
[ \t]+      /* white space, do nothing */;
"{"         {skipComment(); /* do nothing */ }
"//"[^\n]*  {
                if (!clpSource()) {
                    yyless(1); yylval.c = "divide"; lexReturn(TIMESop);
                }
            }
\"([^\"\\\r\n]|\\[^\r\n])*\" {yylval.c = decodeString(yytext, yyleng); lexReturn(SCONSTANT);}
\"          {yyerror("unterminated literal string");}
\'([^\'\\\r\n]|\\[^\r\n])*\' {
                if (!clpSource()) yyerror("character literal requires --clp");
                yylval.integer = decodeCharacter(yytext, yyleng); lexReturn(CCONSTANT);
            }
\'          {yyerror("unterminated character literal");}
"begin"     {lexReturn(BEGINkw);}
"byName"    {lexReturn(BYNAME);}
"byRef"     {lexReturn(BYREF);}
"cfunction" {lexReturn(CFUNCTIONkw);}
"class"     {lexReturn(CLASSkw);}
"const"     {lexReturn(CONSTkw);}
"defined"   {lexReturn(DEFINEDkw);}
"do"        {lexReturn(DOkw);}
"else"      {lexReturn(ELSEkw);}
"end"       {lexReturn(ENDkw);}
"for"       {yylval.i = linenumber; lexReturn(FORkw);}
"function"  {lexReturn(FUNCTIONkw);}
"if"        {yylval.i = linenumber; lexReturn(IFkw);}
"include"   {lexReturn(INCLUDEkw);}
"lazy"      {if (clpSource()) {lexReturn(BYNAME);} yylval.c = newString(yytext); lexReturn(ID);}
"shared"    {if (clpSource()) {lexReturn(SHAREDkw);} yylval.c = newString(yytext); lexReturn(ID);}
"method"    {if (clpSource()) {lexReturn(METHODkw);} yylval.c = newString(yytext); lexReturn(ID);}
"repeat"    {if (clpSource()) {yylval.i = linenumber; lexReturn(REPEATkw);} yylval.c = newString(yytext); lexReturn(ID);}
"until"     {if (clpSource()) {lexReturn(UNTILkw);} yylval.c = newString(yytext); lexReturn(ID);}
"downto"    {if (clpSource()) {lexReturn(DOWNTOkw);} yylval.c = newString(yytext); lexReturn(ID);}
"is"        {lexReturn(ISkw);}
"of"        {lexReturn(OFkw);}
"return"    {yylval.i = linenumber; lexReturn(RETURNkw);}
"then"      {lexReturn(THENkw);}
"to"        {lexReturn(TOkw);}
"type"      {lexReturn(TYPEkw);}
"var"       {lexReturn(VARkw);}
"while"     {yylval.i = linenumber; lexReturn(WHILEkw);}
{id}        {
                if (clpSource() && !strncmp(yytext, "Leda_enum", 9))
                    yyerror("reserved enumeration implementation name");
                yylval.c = newString(yytext); lexReturn(ID);
            }
0[xX][A-Za-z0-9_]* {
                if (!clpSource()) { yyless(1); yylval.integer = 0; lexReturn(ICONSTANT); }
                yylval.integer = decodeInteger(yytext, 16); lexReturn(ICONSTANT);
            }
{digit}+    {
                yylval.integer = decodeInteger(yytext,
                    clpSource() && yytext[0] == '0' ? 8 : 10);
                lexReturn(ICONSTANT);
            }
{digit}+"."{digit}+ {
                yylval.r = LEDA_REAL_PARSE(yytext, NULL);
                if (!isfinite(yylval.r)) yyerror("real literal out of range");
                lexReturn(RCONSTANT);
            }
":"[ \t\r\n]*"(" {
                if (!clpSource()) { yyless(1); lexReturn(COLON); }
                for (char* p = yytext; *p; ++p) if (*p == '\n') ++linenumber;
                lexReturn(TYPEAPPLY);
            }
":"         {lexReturn(COLON);}
";"         {lexReturn(SEMI);}
".."        {lexReturn(RANGEkw);}
"."         {lexReturn(PERIOD);}
":="        {lexReturn(ASSIGN);}
","         {lexReturn(COMMA);}
"->"        {lexReturn(ARROW);}
"<-"        {lexReturn(LEFTARROW);}
"<"         {yylval.c = "less"; lexReturn(RELATIONALOP);}
"<="        {yylval.c = "lessEqual"; lexReturn(RELATIONALOP);}
">"         {yylval.c = "greater"; lexReturn(RELATIONALOP);}
">="        {yylval.c = "greaterEqual"; lexReturn(RELATIONALOP);}
"["         {lexReturn(LEFTBRACK);}
"]"         {lexReturn(RIGHTBRACK);}
"("         {lexReturn(LEFTPAREN);}
")"         {lexReturn(RIGHTPAREN);}
"="         {yylval.c = "equals"; lexReturn(RELATIONALOP);}
"<>"        {yylval.c = "notEquals"; lexReturn(RELATIONALOP);}
"=="        {yylval.c = "sameAs"; lexReturn(RELATIONALOP);}
"~="        {yylval.c = "notSameAs"; lexReturn(RELATIONALOP);}
"+"         {yylval.c = "plus"; lexReturn(PLUSop);}
"-"         {yylval.c = "minus"; lexReturn(MINUSop);}
"*"         {yylval.c = "times"; lexReturn(TIMESop);}
"/"         {yylval.c = "divide"; lexReturn(TIMESop);}
"%"         {yylval.c = "remainder"; lexReturn(TIMESop);}
"~"         {lexReturn(NOT);}
"&"         {yylval.c = "and"; lexReturn(ANDop);}
"|"         {yylval.c = "or"; lexReturn(ORop);}
.           {
                fprintf(stderr,"character %c %d\n", yytext[0], yytext[0]);
                yyerror("unknown character");
            }

%%

/* One token from the input, with the array bound name handling. */
static int scanToken(void)
{
    int token = lexToken();
    if (token == RANGEkw)
        scanArrayBoundName = clpSource();
    else if (scanArrayBoundName && token != MINUSop && token != PLUSop)
    {
        scanArrayBoundName = 0;
        if (token == ID && isArrayBoundName(yylval.c)) return BOUND_ID;
    }
    return token;
}

/* -----------------------------------------------------------------------------
    CLEDA allows a type declaration to name a superclass, or another type, that
    is declared later in the same type section. The parser needs those first,
    so read the whole section and hand its declarations over in dependency
    order. Each token keeps its source position for diagnostics.
----------------------------------------------------------------------------- */
struct savedToken
{
    int token;
    YYSTYPE value;
    int line;
    char* file;
    char* text;
};

static struct savedToken* saved;    /* the tokens, as read */
static int savedCount, savedSize;
static struct savedToken* queue;    /* the tokens, in the order to parse */
static int queueCount, queueNext;
static char* liveText;              /* yytext while replaying */

/* Declaration d is saved[first .. end-1] */
struct typeDecl
{
    int first, end, state;
};

static struct typeDecl* decls;
static int declCount, declSize;

static void* grow(void* array, int* size, size_t element)
{
    *size = *size ? 2 * *size : 64;
    array = realloc(array, *size * element);
    if (!array) yyerror("out of memory");
    return array;
}

static int readToken(void)
{
    if (savedCount == savedSize)
        saved = grow(saved, &savedSize, sizeof *saved);
    int n = savedCount;
    int token = scanToken();
    saved[n].token = token;
    saved[n].value = yylval;
    saved[n].line = linenumber;
    saved[n].file = fileName;
    saved[n].text = strdup(yytext);
    savedCount++;
    /* the parser would turn this on after reading "array [" */
    if (token == LEFTBRACK && n > 0 && saved[n-1].token == ID &&
        !strcmp(saved[n-1].value.c, "array"))
        scanArrayBoundName = clpSource();
    return token;
}

static int opens(int token)
{
    return token == LEFTPAREN || token == TYPEAPPLY || token == LEFTBRACK;
}

static int closes(int token)
{
    return token == RIGHTPAREN || token == RIGHTBRACK;
}

/* Read one declaration. Returns 0 at the end of the section; the tokens
   read past the end stay in saved[]. */
static int readDeclaration(void)
{
    int first = savedCount;
    if (readToken() != ID) return 0;
    int token = readToken();
    if (token != ASSIGN && token != COLON) return 0;
    token = readToken();
    if (token == CLASSkw)
    {
        int previous = 0;
        while (!(previous == ENDkw && token == SEMI))
        {
            previous = token;
            if ((token = readToken()) == 0) return 0;
        }
    }
    else
    {
        int depth = 0;
        while (token != SEMI || depth > 0)
        {
            if (opens(token)) depth++;
            else if (closes(token)) depth--;
            if ((token = readToken()) == 0) return 0;
        }
    }
    if (declCount == declSize)
        decls = grow(decls, &declSize, sizeof *decls);
    decls[declCount].first = first;
    decls[declCount].end = savedCount;
    decls[declCount].state = 0;
    declCount++;
    return 1;
}

static int isClass(int d)
{
    return saved[decls[d].first + 2].token == CLASSkw;
}

static void placeDeclaration(int d);

/* Declaration d mentions the name in saved[i]. A soft mention is a member
   type: classes may refer to each other there, but aliases and enumerations
   still have to come first. */
static void need(int d, int i, int soft)
{
    if (saved[i].token != ID) return;
    for (int e = 0; e < declCount; e++)
        if (!strcmp(saved[i].value.c, saved[decls[e].first].value.c))
        {
            if (e == d || (soft && isClass(e))) return;
            if (decls[e].state == 1)
            {
                linenumber = saved[i].line;
                fileName = saved[i].file;
                yytext = saved[i].text;
                yyerror("cyclic dependency between type declarations");
            }
            placeDeclaration(e);
            return;
        }
}

/* Visit the bracketed group starting at i; returns the index after it.
   In a type parameter list, the parameter names are not dependencies. */
static int needGroup(int d, int i, int parameters)
{
    int depth = 0;
    do
    {
        if (opens(saved[i].token)) depth++;
        else if (closes(saved[i].token)) depth--;
        else if (!parameters || depth != 1 ||
                 (saved[i-1].token != TYPEAPPLY && saved[i-1].token != COMMA))
            need(d, i, 0);
        i++;
    } while (depth > 0 && i < decls[d].end);
    return i;
}

static void placeDeclaration(int d)
{
    if (decls[d].state) return;
    decls[d].state = 1;
    int i = decls[d].first + 2, end = decls[d].end;
    if (isClass(d))
    {
        i++;
        if (saved[i].token == TYPEAPPLY) i = needGroup(d, i, 1);
        if (saved[i].token == OFkw)     /* the superclass */
        {
            need(d, ++i, 0);
            if (opens(saved[++i].token)) i = needGroup(d, i, 0);
        }
        /* member types lie between ':' and the ';' that ends the member */
        for (int inType = 0, depth = 0; i < end; i++)
        {
            int token = saved[i].token;
            if (opens(token)) depth++;
            else if (closes(token)) depth--;
            if (token == COLON && depth == 0) inType = 1;
            else if (token == SEMI && depth == 0) inType = 0;
            else if (inType) need(d, i, 1);
        }
    }
    else if (saved[i].token != LEFTPAREN)   /* not an enumeration */
        while (i < end) need(d, i++, 0);

    for (i = decls[d].first; i < end; i++)
        queue[queueCount++] = saved[i];
    decls[d].state = 2;
}

static void readTypeSection(void)
{
    savedCount = declCount = queueCount = queueNext = 0;
    while (readDeclaration())
        ;
    queue = realloc(queue, savedCount * sizeof *queue);
    if (!queue) yyerror("out of memory");
    for (int d = 0; d < declCount; d++)
        placeDeclaration(d);
    /* and then whatever ended the section */
    for (int i = declCount ? decls[declCount-1].end : 0; i < savedCount; i++)
        queue[queueCount++] = saved[i];
    scanArrayBoundName = 0;
}

int yylex(void)
{
    if (bracketModeToken)
    {
        int token = bracketModeToken;
        bracketModeToken = 0;
        return token;
    }
    if (queueNext < queueCount)
    {
        struct savedToken t = queue[queueNext++];
        /* another type section may directly follow this one */
        if (t.token == TYPEkw && queueNext == queueCount && clpSource())
        {
            yytext = liveText;
            readTypeSection();
            liveText = yytext;
        }
        yylval = t.value;
        linenumber = t.line;
        fileName = t.file;
        yytext = t.text;
        scanArrayBoundName = 0;
        return t.token;
    }
    if (liveText)       /* done replaying: give flex its pointer back */
    {
        yytext = liveText;
        liveText = 0;
    }
    int token = scanToken();
    if (token == TYPEkw && clpSource())
    {
        readTypeSection();
        liveText = yytext;
    }
    return token;
}
