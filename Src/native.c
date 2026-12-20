/* C99 backend for the typed Leda intermediate representation.
 * Distributed under the same MIT license as Leda.
 */
#include "lc.h"
#include "interp.h"
#include "memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct {
    const void** items;
    int count, capacity;
} Nodes;
static Nodes expressions, functions;
static FILE* out;

/* Pointer identity matters: statements form cyclic graphs and recursive
 * closures refer back to the same entry. IDs are deterministic discovery order. */
static int node(Nodes* v, const void* p)
{
    if (!p) return -1;
    for (int i = 0; i < v->count; ++i)
        if (v->items[i] == p) return i;
    if (v->count == v->capacity) {
        v->capacity = v->capacity ? 2 * v->capacity : 128;
        const void** items = realloc(v->items, v->capacity * sizeof(*items));
        if (!items) yyerror("out of memory in C backend");
        v->items = items;
    }
    v->items[v->count] = p;
    return v->count++;
}
static int expr(const struct expressionRecord* e) { return node(&expressions, e); }
static int code(const struct statementRecord* s) { return node(&functions, s); }
static void quote(const char* s)
{
    if (!s) { fputs("NULL", out); return; }
    fputc('"', out);
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') fprintf(out, "\\%c", c);
        else if (c >= 32 && c <= 126 && c != '?') fputc(c, out);
        else fprintf(out, "\\%03o", c);
    }
    fputc('"', out);
}
static void scan_args(struct list* args)
{
    for (; args; args = args->next) expr((struct expressionRecord*)args->value);
}
static void scan_call(const struct expressionRecord* e)
{
    const struct expressionRecord* fun = e->u.f.fun;
    if (fun->operator == makeClosure) {
        expr(fun->u.l.context);
        code(fun->u.l.code);
    } else if (fun->operator == makeMethodContext) expr(fun->u.o.base);
    else expr(fun);
    scan_args(e->u.f.args);
}
static void scan_expr(const struct expressionRecord* e)
{
    switch (e->operator) {
    case getCurrentContext: case getGlobalOffset: case genIntegerConstant:
    case genStringConstant: case genRealConstant: break;
    case getOffset: case makeReference: case makeMethodContext:
    case evalThunk: case evalReference: expr(e->u.o.base); break;
    case assignment:
        expr(e->u.a.left->operator == makeReference ? e->u.a.left->u.o.base :
             e->u.a.left);
        expr(e->u.a.right); break;
    case commaOp: expr(e->u.a.left); expr(e->u.a.right); break;
    case makeClosure: expr(e->u.l.context); code(e->u.l.code); break;
    case doFunctionCall: scan_call(e); break;
    case doSpecialCall: scan_args(e->u.c.args); break;
    case buildInstance: expr(e->u.n.table); scan_args(e->u.n.args); break;
    case patternMatch:
        expr(e->u.p.base); expr(e->u.p.class); scan_args(e->u.p.args); break;
    default: yyerror("unsupported C backend expression");
    }
}
static Nodes graph(const struct statementRecord* entry)
{
    Nodes v = {0};
    node(&v, entry);
    for (int i = 0; i < v.count; ++i) {
        const struct statementRecord* s = v.items[i];
        switch (s->statementType) {
        case conditionalStatement:
            expr(s->u.c.expr);
            node(&v, s->u.c.falsePart);
            node(&v, s->next);
            break;
        case returnStatement: expr(s->u.r.e); break;
        case tailCall: scan_call(s->u.r.e); break;
        case expressionStatement: expr(s->u.r.e); /* fall through */
        case makeLocalsStatement: case nullStatement: node(&v, s->next); break;
        default: yyerror("unsupported C backend statement");
        }
    }
    return v;
}
static void args(struct list* p)
{
    fputs("(NativeExpr const[]){", out);
    for (; p; p = p->next) fprintf(out, "e%d,", expr((struct expressionRecord*)p->value));
    fputs("NULL}", out);
}
static void call(const struct expressionRecord* e, int tail)
{
    const struct expressionRecord* fun = e->u.f.fun;
    int count = length(e->u.f.args);
    if (fun->operator == makeClosure)
        fprintf(out, "native_direct_call(e%d(),&c%d,%d,",
            expr(fun->u.l.context), code(fun->u.l.code), count);
    else if (fun->operator == makeMethodContext)
        fprintf(out, "native_method_call(e%d(),%d,%d,",
            expr(fun->u.o.base), fun->u.o.location, count);
    else fprintf(out, "native_call(e%d,%d,", expr(fun), count);
    args(e->u.f.args);
    fprintf(out, ",%d)", tail);
}
/* Only lower actual primitive wrappers, never infer semantics from an
 * operator name. Calls on subclasses or replaced method entries use the
 * normal boxed dispatch path. */
typedef struct {
    int index, arity;
    const struct statementRecord* method;
    const struct statementRecord* ret;
    const struct expressionRecord* left;
    const struct expressionRecord* right;
} NumericOp;

static int numeric_arity(int index)
{
    switch (index) {
    case 13: case 14: case 29: return 1;
    case 4: case 5: case 6: case 7: case 8: case 10: case 11: case 12:
    case 24: case 25: case 26: case 27: case 28: case 30: return 2;
    default: return 0;
    }
}

static int frame_offset(const struct expressionRecord* e, int offset)
{
    return e->operator == getOffset && e->u.o.location == offset &&
           e->u.o.base->operator == getCurrentContext;
}

static NumericOp numeric_op(const struct expressionRecord* e)
{
    NumericOp n = {0};
    struct list* p;
    if (e->operator == doSpecialCall) {
        n.index = e->u.c.index;
        n.arity = numeric_arity(n.index);
        p = e->u.c.args;
        if (!n.arity || length(p) != n.arity) return (NumericOp){0};
        n.left = (struct expressionRecord*)p->value;
        if (n.arity == 2) n.right = (struct expressionRecord*)p->next->value;
        return n;
    }
    if (e->operator != doFunctionCall ||
        e->u.f.fun->operator != makeMethodContext) return n;
    const struct expressionRecord* fun = e->u.f.fun;
    struct typeRecord* t = fun->u.o.base->resultType;
    if (t && t->ttyp == constantType) t = t->u.u.baseType;
    if (t != integerType && t != realType) return n;
    struct ledaValue* table = t->u.c.staticTable;
    int slot = fun->u.o.location;
    if (!table || slot < 5 || slot > (table->size >> 2)) return n;
    const struct statementRecord* entry = (struct statementRecord*)table->data[slot];
    const struct statementRecord* start = entry;
    while (start && start->statementType == nullStatement) start = start->next;
    if (!start || start->statementType != makeLocalsStatement ||
        start->u.k.size || !start->next) return n;
    const struct statementRecord* ret = start->next;
    while (ret && ret->statementType == nullStatement) ret = ret->next;
    if (!ret || ret->statementType != returnStatement) return n;
    const struct expressionRecord* body = ret->u.r.e;
    if (!body || body->operator != doSpecialCall) return n;
    n.index = body->u.c.index;
    n.arity = numeric_arity(n.index);
    p = body->u.c.args;
    if (!n.arity || (n.index >= 24) != (t == realType) ||
        length(p) != n.arity || length(e->u.f.args) != n.arity - 1 ||
        !frame_offset((struct expressionRecord*)p->value, 1) ||
        (n.arity == 2 && !frame_offset((struct expressionRecord*)p->next->value, 4)))
        return (NumericOp){0};
    n.method = entry;
    n.ret = ret;
    n.left = fun->u.o.base;
    if (n.arity == 2) n.right = (struct expressionRecord*)e->u.f.args->value;
    return n;
}

static int has_number(const struct expressionRecord* e)
{
    return e->operator == genIntegerConstant || e->operator == genRealConstant ||
           numeric_op(e).arity;
}

static void number(const struct expressionRecord* e)
{
    if (has_number(e)) fprintf(out, "n%d()", expr(e));
    else fprintf(out, "native_number_boxed(e%d())", expr(e));
}

static void real_bits(const struct expressionRecord* e, const char* constructor)
{
    if (!isfinite(e->u.r.value)) yyerror("nonfinite real literal in C backend");
    LedaUInt bits;
    memcpy(&bits, &e->u.r.value, sizeof(bits));
    fprintf(out, "%s((LedaUInt)0x", constructor);
    for (int shift = LEDA_WORD_BYTES * 8 - 4; shift >= 0; shift -= 4)
        fputc("0123456789abcdef"[(bits >> shift) & 15], out);
    fputs("ULL)", out);
}

static void int_literal(const struct expressionRecord* e, const char* constructor)
{
    if (e->u.i.value == INTPTR_MIN) fprintf(out, "%s(INTPTR_MIN)", constructor);
    else fprintf(out, "%s((LedaInt)%" PRIdPTR ")", constructor, e->u.i.value);
}

static void emit_number(int id)
{
    const struct expressionRecord* e = expressions.items[id];
    fprintf(out, "static inline NativeNumber n%d(void) {\n", id);
    if (e->operator == genIntegerConstant || e->operator == genRealConstant) {
        fputs(" return ", out);
        if (e->operator == genIntegerConstant) int_literal(e, "native_number_int");
        else real_bits(e, "native_number_real_bits");
        fputs("; }\n", out);
        return;
    }
    NumericOp n = numeric_op(e);
    int real = n.index >= 24;
    const char* type = real ? "LedaReal" : "LedaInt";
    const char* read = real ? "native_number_as_real" : "native_number_as_int";
    fputs(" NativeNumber a = ", out); number(n.left); fputs(";\n", out);
    if (n.method) {
        int slot = e->u.f.fun->u.o.location;
        fprintf(out, " if (!native_number_method(a,%s,%d,&c%d))\n"
                     "  return native_number_boxed(native_method_call(native_box_number(a),%d,%d,",
                real ? "NATIVE_REAL" : "NATIVE_INTEGER", slot, code(n.method),
                slot, n.arity - 1);
        args(e->u.f.args);
        fputs(",0));\n", out);
    }
    // A real primitive reads its first payload before evaluating the second.
    // A method receives both already-evaluated arguments, just like integers.
    int early = real && !n.method && n.arity == 2;
    if (early) fprintf(out, " %s x = %s(a);\n", type, read);
    if (n.arity == 2) {
        if (!early) fputs(" native_number_push(a);\n", out);
        fputs(" NativeNumber b = ", out); number(n.right); fputs(";\n", out);
        if (!early) fputs(" native_number_pop(&a);\n", out);
    }
    if (n.method) {
        fputs(" fileName = ", out); quote(n.ret->fileName);
        fprintf(out, "; linenumber = %d;\n", n.ret->lineNumber);
    }
    if (!early) fprintf(out, " %s x = %s(a);\n", type, read);
    if (n.arity == 2) fprintf(out, " %s y = %s(b);\n", type, read);
    fputs(" return ", out);
    switch (n.index) {
    case 4: case 30: fputs("native_number_bool(x == y)", out); break;
    case 10: case 28: fputs("native_number_bool(x < y)", out); break;
    case 5: case 6: case 7:
        fprintf(out, "native_number_int(native_wrap_integer((LedaUInt)x %c (LedaUInt)y))",
                n.index == 5 ? '+' : n.index == 6 ? '-' : '*'); break;
    case 8: fputs("native_number_int(native_integer_divide(x,y))", out); break;
    case 11: fputs("native_number_int(x | y)", out); break;
    case 12: fputs("native_number_int(x & y)", out); break;
    case 13: fputs("native_number_int(~x)", out); break;
    case 14: fputs("native_number_real((LedaReal)x)", out); break;
    case 24: case 25: case 26: case 27:
        fprintf(out, "native_number_real(x %c y)", "+-*/"[n.index - 24]); break;
    case 29: fputs("native_number_int(native_real_to_int(x))", out); break;
    default: yyerror("unsupported numeric operation");
    }
    fputs("; }\n", out);
}

static void emit_expr(int id)
{
    const struct expressionRecord* e = expressions.items[id];
    fprintf(out, "static inline Value* e%d(void) { return ", id);
    if (numeric_op(e).arity) {
        fprintf(out, "native_box_number(n%d()); }\n", id);
        return;
    }
    switch (e->operator) {
    case getCurrentContext: fputs("currentContext", out); break;
    case getGlobalOffset: fprintf(out, "globalContext->data[%d]", e->u.o.location); break;
    case getOffset: case makeReference: case makeMethodContext:
        fprintf(out, "%s(e%d(),%d,", e->operator == getOffset ? "native_offset" :
            e->operator == makeReference ? "native_reference" : "native_method_context",
            expr(e->u.o.base), e->u.o.location);
        quote(e->u.o.symbol); fputc(')', out); break;
    case genIntegerConstant: int_literal(e, "native_int"); break;
    case genRealConstant: real_bits(e, "native_real_bits"); break;
    case genStringConstant:
        fputs("native_string(", out); quote(e->u.s.value); fputc(')', out); break;
    case assignment: {
        const struct expressionRecord* l = e->u.a.left;
        fprintf(out, "native_assign(e%d,%d,e%d,",
            expr(l->operator == makeReference ? l->u.o.base : l),
            l->operator == makeReference ? l->u.o.location : -1,
            expr(e->u.a.right));
        quote(e->u.a.symbol); fputc(')', out); break;
    }
    case makeClosure:
        if (!e->u.l.code) yyerror("null closure code in C backend");
        fprintf(out, "native_closure(e%d(),&c%d)", expr(e->u.l.context), code(e->u.l.code));
        break;
    case doFunctionCall: call(e, 0); break;
    case doSpecialCall:
        fprintf(out, "native_special(%d,", e->u.c.index); args(e->u.c.args); fputc(')', out); break;
    case evalThunk: case evalReference:
        fprintf(out, "%s(e%d())", e->operator == evalThunk ? "native_thunk" : "native_deref",
            expr(e->u.o.base)); break;
    case buildInstance:
        fprintf(out, "native_instance(e%d,%d,", expr(e->u.n.table), e->u.n.size);
        args(e->u.n.args); fputc(')', out); break;
    case commaOp:
        fprintf(out, "(e%d(),e%d())", expr(e->u.a.left), expr(e->u.a.right)); break;
    case patternMatch:
        fprintf(out, "native_pattern(e%d,e%d,", expr(e->u.p.base), expr(e->u.p.class));
        args(e->u.p.args); fputc(')', out); break;
    default: yyerror("unsupported C backend expression");
    }
    fputs("; }\n", out);
}
static void jump(Nodes* v, const struct statementRecord* s)
{
    if (s) fprintf(out, "goto L%d;\n", node(v, s));
    else fputs("return NULL;\n", out);
}
static void emit_function(int id)
{
    Nodes v = graph(functions.items[id]);
    fprintf(out, "static Value* f%d(void) {\n native_check_roots();\n", id);
    jump(&v, v.items[0]);
    for (int i = 0; i < v.count; ++i) {
        const struct statementRecord* s = v.items[i];
        fprintf(out, "L%d: fileName = ", i); quote(s->fileName);
        fprintf(out, "; linenumber = %d;\n", s->lineNumber);
        switch (s->statementType) {
        case makeLocalsStatement: fprintf(out, "native_locals(%d);\n", s->u.k.size); break;
        case expressionStatement: fprintf(out, "native_check_statement(e%d());\n", expr(s->u.r.e)); break;
        case returnStatement:
            if (s->u.r.e) fprintf(out, "return e%d();\n", expr(s->u.r.e));
            else fputs("return NULL;\n", out);
            continue;
        case tailCall:
            fputs("return ", out); call(s->u.r.e, 1); fputs(";\n", out); continue;
        case conditionalStatement:
            fprintf(out, "if (native_true(e%d())) { ", expr(s->u.c.expr));
            jump(&v, s->next); fputs("} else { ", out);
            jump(&v, s->u.c.falsePart); fputs("}\n", out); continue;
        case nullStatement: break;
        default: yyerror("unsupported C backend statement");
        }
        jump(&v, s->next);
    }
    fputs("}\n", out);
    free(v.items);
}
static int slot(struct symbolTableRecord* syms, const char* name)
{
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (!strcmp(s->name, name)) {
            if (s->styp == classDefSymbol) return s->u.c.location;
            if (s->styp == varSymbol) return s->u.v.location;
        }
    }
    yyerror("missing builtin in C backend");
    return -1;
}
static int class_slot(struct symbolTableRecord* syms, struct ledaValue* table)
{
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == classDefSymbol && checkClass(s->u.c.typ)->u.c.staticTable == table)
            return s->u.c.location;
    }
    yyerror("missing parent class in C backend");
    return -1;
}
void emitNative(struct symbolTableRecord* syms, struct statementRecord* entry,
    const char* path, int statics, int heap)
{
    code(entry);
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == functionSymbol) code(s->u.f.code);
        else if (s->styp == classDefSymbol) {
            struct ledaValue* t = checkClass(s->u.c.typ)->u.c.staticTable;
            if (t) for (int i = 5; i <= (t->size >> 2); ++i)
                code((struct statementRecord*)t->data[i]);
        }
    }
    int f = 0, e = 0;
    while (f < functions.count || e < expressions.count) {
        if (f < functions.count) { Nodes v = graph(functions.items[f++]); free(v.items); }
        else scan_expr(expressions.items[e++]);
    }
    out = fopen(path, "w");
    if (!out) { perror(path); exit(1); }
    fputs("/* Generated by lc -C; compile as C99. */\n#include <stddef.h>\n#include \"native_runtime.h\"\n", out);
    fprintf(out, "#if LEDA_WORD_BYTES != %d\n#error \"Leda C source and runtime numeric widths differ\"\n#endif\n", LEDA_WORD_BYTES);
    for (int i = 0; i < expressions.count; ++i) {
        fprintf(out, "static inline Value* e%d(void);\n", i);
        if (has_number(expressions.items[i])) fprintf(out, "static inline NativeNumber n%d(void);\n", i);
    }
    for (int i = 0; i < functions.count; ++i)
        fprintf(out, "static Value* f%d(void);\nstatic const NativeCode c%d = {f%d};\n", i, i, i);
    for (int i = 0; i < expressions.count; ++i) {
        if (has_number(expressions.items[i])) emit_number(i);
        emit_expr(i);
    }
    for (int i = 0; i < functions.count; ++i) emit_function(i);
    fprintf(out, "int main(void) {\n native_init(%d,%d,%d);\n", statics, heap, syms->size);
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == functionSymbol)
            fprintf(out, "globalContext->data[%d] = (Value*)&c%d;\n", s->u.f.location, code(s->u.f.code));
        else if (s->styp == classDefSymbol) {
            struct ledaValue* t = checkClass(s->u.c.typ)->u.c.staticTable;
            if (!t) continue;
            fprintf(out, "native_class(%d,%d);\n", s->u.c.location, (int)(t->size >> 2));
            for (int i = 5; i <= (t->size >> 2); ++i)
                if (t->data[i]) fprintf(out, "native_method(%d,%d,&c%d);\n", s->u.c.location,
                    i, code((struct statementRecord*)t->data[i]));
        }
    }
    fprintf(out, "native_builtins(%d,%d,%d,%d,%d,%d,%d);\n",
        slot(syms,"integer"), slot(syms,"real"), slot(syms,"string"),
        slot(syms,"True"), slot(syms,"False"), slot(syms,"true"), slot(syms,"false"));
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == classDefSymbol) {
            struct typeRecord* t = checkClass(s->u.c.typ);
            if (!t->u.c.staticTable) continue;
            fprintf(out, "native_finish_class(%d,%d,%d,", s->u.c.location,
                class_slot(syms,checkClass(t->u.c.parent)->u.c.staticTable), slot(syms,"Class"));
            quote(s->name); fputs(");\n", out);
        }
    }
    fputs("native_start(&c0);\nreturn 0;\n}\n", out);
    int failed = ferror(out);
    if (fclose(out) || failed) { perror(path); exit(1); }
    free(expressions.items); free(functions.items);
}
