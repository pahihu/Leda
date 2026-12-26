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
static Nodes expressions, functions, field_classes;
static int* field_allocs;
static FILE* out;
static struct typeRecord* array_class;
static int array_put_id = -1, array_put_slot = -1;
static int array_at_id = -1, array_at_slot = -1;
static const struct expressionRecord* transfer_store, *array_read;
static unsigned char* array_allocs;
static const struct expressionRecord* bounds_conditions[2];
static int bounds_slots[6], bounds_codes[8], bounds_globals[2];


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
    case genStringConstant: case genRealConstant: case genCharacterConstant: break;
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
        case tailCall: expr(s->u.r.e); break;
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

/* A dense C-stack index is allocated only for a numeric local whose frame
 * does not escape. The analysis is deliberately conservative: constructing
 * any closure/thunk over this frame disables its promotion; taking the
 * address of a local disables that slot. No object layout changes. */
typedef struct {
    int size, count, escapes, numeric_params; /* -1: boxed-only */
    int* slots;                    /* -1 blocked, 0 unknown, 1 candidate */
    unsigned char* param_numeric;  /* by-value parameter shadows; NULL means all */
    unsigned char* param_move;     /* sole syntactic read in an acyclic frame */
    struct typeRecord* receiver;  /* declaring class, for implicit receivers */
    Nodes members;
} LocalPlan;
static LocalPlan* local_plans;
static int* owners;

static int locals_base(const struct expressionRecord* e)
{
    return e->operator == getOffset && e->u.o.location == 3 &&
           e->u.o.base->operator == getCurrentContext;
}
static int local_slot(const struct expressionRecord* e)
{
    if (e->operator == assignment) {
        e = e->u.a.left;
        if (e->operator != makeReference) return -1;
    } else if (e->operator != getOffset && e->operator != makeReference)
        return -1;
    return locals_base(e->u.o.base) ? e->u.o.location : -1;
}
static int expression_id(const struct expressionRecord* e)
{
    for (int i = 0; i < expressions.count; ++i)
        if (expressions.items[i] == e) return i;
    return -1;
}
static void local_scan(int id, const struct expressionRecord* e);
static void local_args(int id, struct list* p)
{
    for (; p; p = p->next) local_scan(id, (struct expressionRecord*)p->value);
}
static void local_scan(int id, const struct expressionRecord* e)
{
    if (!e) return;
    LocalPlan* plan = &local_plans[id];
    int old = plan->members.count;
    if (node(&plan->members, e) < old) return;
    int ei = expression_id(e);
    if (ei >= 0) {
        if (owners[ei] == -1) owners[ei] = id;
        else if (owners[ei] != id) owners[ei] = -2;
    }
    int slot = local_slot(e);
    if (slot >= 0 && slot <= plan->size && plan->slots) {
        if (e->operator == makeReference) plan->slots[slot] = -1;
        if (e->operator == getOffset && plan->slots[slot] >= 0) {
            struct typeRecord* t = e->resultType;
            if (t && t->ttyp == constantType) t = t->u.u.baseType;
            plan->slots[slot] = t == integerType || t == realType ? 1 : -1;
        }
    }
    switch (e->operator) {
    case getCurrentContext:
        plan->escapes = 1; break;
    case getOffset:
        if (slot >= 0) break;
        // An ordinary argument/parent lookup does not expose its frame.
        if (e->u.o.base->operator == getCurrentContext && e->u.o.location != 3)
            break;
        local_scan(id, e->u.o.base); break;
    case makeReference:
        if (slot < 0) local_scan(id, e->u.o.base);
        break;
    case assignment:
        if (slot < 0) local_scan(id, e->u.a.left);
        local_scan(id, e->u.a.right); break;
    case makeClosure:
        local_scan(id, e->u.l.context); break;
    case makeMethodContext: case evalThunk: case evalReference:
        local_scan(id, e->u.o.base); break;
    case doFunctionCall:
        local_scan(id, e->u.f.fun); local_args(id, e->u.f.args); break;
    case doSpecialCall: local_args(id, e->u.c.args); break;
    case buildInstance:
        local_scan(id, e->u.n.table); local_args(id, e->u.n.args); break;
    case commaOp:
        local_scan(id, e->u.a.left); local_scan(id, e->u.a.right); break;
    case patternMatch:
        local_scan(id, e->u.p.base); local_scan(id, e->u.p.class);
        local_args(id, e->u.p.args); break;
    default: break;
    }
}
static int numeric_type(struct typeRecord* t)
{
    return t == integerType || t == realType;
}
static struct typeRecord* base_class(struct typeRecord* t)
{
    while (t) {
        if (t->ttyp == resolvedType || t->ttyp == appliedType) t = t->u.r.baseType;
        else if (t->ttyp == qualifiedType) t = t->u.q.baseType;
        else if (t->ttyp == constantType) t = t->u.u.baseType;
        else return t->ttyp == classType ? t : NULL;
    }
    return NULL;
}
/* The frontend's member table already contains inherited fields at their
 * original offsets. Do not infer numeric storage from resolved type
 * parameters: only explicitly declared integer and real fields qualify. */
static int field_count(struct symbolTableRecord* members)
{
    int count = 0;
    for (struct list* p = members->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == varSymbol && numeric_type(s->u.v.typ) &&
            s->u.v.location >= 2 && s->u.v.location <= members->size)
            ++count;
    }
    return count;
}
static void emit_field_layouts(void)
{
    for (int id = 0; id < field_classes.count; ++id) {
        const struct symbolTableRecord* members = field_classes.items[id];
        int* indices = malloc(((size_t)members->size + 1) * sizeof(int));
        if (!indices) yyerror("out of memory in C backend");
        for (int i = 0; i <= members->size; ++i) indices[i] = -1;
        int count = 0;
        for (struct list* p = members->firstSymbol; p; p = p->next) {
            struct symbolRecord* s = (struct symbolRecord*)p->value;
            if (s->styp == varSymbol && numeric_type(s->u.v.typ) &&
                s->u.v.location >= 2 && s->u.v.location <= members->size)
                indices[s->u.v.location] = count++;
        }
        fprintf(out, "static const int field_indices%d[] = {", id);
        for (int i = 0; i <= members->size; ++i) fprintf(out, "%d,", indices[i]);
        fprintf(out, "};\nstatic const NativeFieldLayout field_layout%d = {%d,%d,field_indices%d};\n",
                id, members->size, count, id);
        free(indices);
    }
}
static const struct statementRecord* skip_null(const struct statementRecord* s)
{
    while (s && s->statementType == nullStatement) s = s->next;
    return s;
}
/* Count syntactic reads (including repeated edges to a shared expression).
 * Saturating at two suffices: one use may transfer a private scalar to
 * another frame; zero or multiple uses must retain ordinary semantics. */
static int count_frame_slot(const struct expressionRecord* e, int slot)
{
    if (!e) return 0;
    if (frame_offset(e, slot)) return 1;
    struct list* p = NULL;
    int count = 0;
    switch (e->operator) {
    case getOffset: case makeReference: case makeMethodContext:
    case evalThunk: case evalReference: return count_frame_slot(e->u.o.base, slot);
    case assignment: case commaOp:
        count = count_frame_slot(e->u.a.left, slot) + count_frame_slot(e->u.a.right, slot);
        break;
    case makeClosure: return count_frame_slot(e->u.l.context, slot);
    case doFunctionCall:
        count = count_frame_slot(e->u.f.fun, slot);
        p = e->u.f.args; break;
    case doSpecialCall: p = e->u.c.args; break;
    case buildInstance:
        count = count_frame_slot(e->u.n.table, slot);
        p = e->u.n.args; break;
    case patternMatch:
        count = count_frame_slot(e->u.p.base, slot) + count_frame_slot(e->u.p.class, slot);
        p = e->u.p.args; break;
    default: break;
    }
    for (; p && count < 2; p = p->next)
        count += count_frame_slot((struct expressionRecord*)p->value, slot);
    return count > 1 ? 2 : count;
}
/* Identify the actual generic array wrappers, rather than matching method
 * names alone. A store transfers a fresh value from a parameter only when
 * the complete body has one terminal primitive store and no other read of
 * that parameter. The alternate read entry executes the original bounds
 * condition and only changes the primitive read's materialization policy. */
static void analyze_arrays(struct symbolTableRecord* syms)
{
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == classDefSymbol && !strcmp(s->name, "array"))
            array_class = base_class(s->u.c.typ);
    }
    if (!array_class) return;
    struct symbolTableRecord* members = array_class->u.c.symbols;
    int data_field = -1;
    for (struct list* p = members->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == varSymbol && !strcmp(s->name, "data")) data_field = s->u.v.location;
    }
    if (data_field != 4) { array_class = NULL; return; }
    for (struct list* p = members->u.c.methodTable; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp != functionSymbol || !s->u.f.code) continue;
        int put = !strcmp(s->name, "atPut"), at = !strcmp(s->name, "at");
        if (!put && !at) continue;
        struct typeRecord* t = checkFunction(s->u.f.typ);
        if (!t || length(t->u.f.argumentTypes) != (put ? 2 : 1)) continue;
        if ((put && t->u.f.returnType) || (at && !t->u.f.returnType)) continue;
        int all_value = 1;
        for (struct list* a = t->u.f.argumentTypes; a; a = a->next)
            if (((struct symbolRecord*)a->value)->u.a.form != byValue) all_value = 0;
        if (!all_value) continue;
        const struct statementRecord* start = skip_null(s->u.f.code);
        if (!start || start->statementType != makeLocalsStatement || start->u.k.size) continue;
        const struct statementRecord* cond = skip_null(start->next);
        if (!cond || cond->statementType != conditionalStatement) continue;
        const struct statementRecord* yes = skip_null(cond->next);
        const struct statementRecord* no = skip_null(cond->u.c.falsePart);
        if (!yes || (no && no->statementType != returnStatement) || (at && !no)) continue;
        if (yes->statementType != (put ? expressionStatement : returnStatement)) continue;
        const struct expressionRecord* body = yes->u.r.e;
        if (!body || body->operator != doSpecialCall || body->u.c.index != (put ? 17 : 16) ||
            length(body->u.c.args) != (put ? 3 : 2)) continue;
        const struct expressionRecord* data = (struct expressionRecord*)body->u.c.args->value;
        if (data->operator != getOffset || data->u.o.location != data_field ||
            !frame_offset(data->u.o.base, 1)) continue;
        struct ledaValue* table = array_class->u.c.staticTable;
        if (!table || s->u.f.location < 5 || s->u.f.location > (table->size >> 2) ||
            table->data[s->u.f.location] != (struct ledaValue*)s->u.f.code) continue;
        int id;
        for (id = 0; id < functions.count; ++id)
            if (functions.items[id] == s->u.f.code) break;
        if (id == functions.count) continue;
        if (put) {
            const struct expressionRecord* value = (struct expressionRecord*)body->u.c.args->next->next->value;
            if ((no && no->u.r.e) || skip_null(yes->next) != no || !frame_offset(value, 4) ||
                count_frame_slot(cond->u.c.expr, 4) ||
                count_frame_slot((struct expressionRecord*)body->u.c.args->next->value, 4))
                continue;
            free(local_plans[id].param_numeric);
            local_plans[id].param_numeric = NULL;
            local_plans[id].numeric_params = 2;
            array_put_id = id; array_put_slot = s->u.f.location;
            transfer_store = body;
        } else {
            /* The false branch is a pure return (normally NIL). It is
             * evaluated with the ordinary boxed expression helper. */
            array_at_id = id; array_at_slot = s->u.f.location; array_read = body;
        }
    }
}
/* Recognize the actual short-circuit comparison graph, rather than a
 * name or file/line number. The runtime guards every participating method
 * table entry and both canonical boolean objects. */
static const struct expressionRecord* single_return(const struct statementRecord* entry, int frame)
{
    const struct statementRecord* s = skip_null(entry);
    if (frame) {
        if (!s || s->statementType != makeLocalsStatement || s->u.k.size) return NULL;
        s = skip_null(s->next);
    }
    return s && s->statementType == returnStatement ? s->u.r.e : NULL;
}
static int method_slot(const struct expressionRecord* e, int count)
{
    return e && e->operator == doFunctionCall && e->u.f.fun->operator == makeMethodContext &&
           length(e->u.f.args) == count ? e->u.f.fun->u.o.location : -1;
}
static const struct expressionRecord* method_base(const struct expressionRecord* e)
{
    return e->u.f.fun->u.o.base;
}
static const struct expressionRecord* method_arg(const struct expressionRecord* e)
{
    return (const struct expressionRecord*)e->u.f.args->value;
}
static int compare_slots(const struct expressionRecord* e, int receiver, int arg)
{
    int slot = method_slot(e, 1);
    return slot >= 0 && frame_offset(method_base(e), receiver) &&
           frame_offset(method_arg(e), arg) ? slot : -1;
}
static const struct expressionRecord* thunk_body(const struct expressionRecord* e)
{
    if (!e || e->operator != makeClosure || e->u.l.context->operator != getCurrentContext) return NULL;
    return single_return(e->u.l.code, 0);
}
static const struct statementRecord* table_code(struct ledaValue* table, int slot)
{
    return table && slot >= 5 && slot <= (table->size >> 2) ?
        (const struct statementRecord*)table->data[slot] : NULL;
}
static int primitive_compare(const struct statementRecord* entry, int op)
{
    const struct expressionRecord* e = single_return(entry, 1);
    return e && e->operator == doSpecialCall && e->u.c.index == op &&
           length(e->u.c.args) == 2 &&
           frame_offset((const struct expressionRecord*)e->u.c.args->value, 1) &&
           frame_offset((const struct expressionRecord*)e->u.c.args->next->value, 4);
}
static int global_return(const struct statementRecord* entry, int slot)
{
    const struct expressionRecord* e = single_return(entry, 1);
    return e && e->operator == getGlobalOffset && e->u.o.location == slot;
}
static int thunk_return(const struct statementRecord* entry)
{
    const struct expressionRecord* e = single_return(entry, 1);
    return e && e->operator == evalThunk && frame_offset(e->u.o.base, 4);
}
static int bound_field(const struct expressionRecord* e, int field)
{
    return e->operator == getOffset && e->u.o.location == field && frame_offset(e->u.o.base, 1);
}
static void analyze_bounds(struct symbolTableRecord* syms)
{
    struct ledaValue* it = integerType->u.c.staticTable, *tt = NULL, *ft = NULL;
    int tg = -1, fg = -1;
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == classDefSymbol && !strcmp(s->name, "True")) tt = checkClass(s->u.c.typ)->u.c.staticTable;
        if (s->styp == classDefSymbol && !strcmp(s->name, "False")) ft = checkClass(s->u.c.typ)->u.c.staticTable;
        if (s->styp == varSymbol && !strcmp(s->name, "true")) tg = s->u.v.location;
        if (s->styp == varSymbol && !strcmp(s->name, "false")) fg = s->u.v.location;
    }
    if (!it || !tt || !ft || tg < 0 || fg < 0) return;
    for (int put = 0; put <= 1; ++put) {
        int id = put ? array_put_id : array_at_id;
        if (id < 0) continue;
        const struct statementRecord* start = skip_null(functions.items[id]);
        const struct statementRecord* cond = skip_null(start->next);
        const struct expressionRecord* e = cond->u.c.expr;
        int between = method_slot(e, 2);
        if (between < 0 || !frame_offset(method_base(e), put ? 5 : 4) ||
            !bound_field(method_arg(e), 3) ||
            !bound_field((const struct expressionRecord*)e->u.f.args->next->value, 2)) continue;
        const struct statementRecord* b = table_code(it, between);
        const struct expressionRecord* be = single_return(b, 1);
        int and = method_slot(be, 1);
        if (and < 0) continue;
        int le = compare_slots(method_base(be), 5, 1);
        if (le < 0 || compare_slots(thunk_body(method_arg(be)), 1, 4) != le) continue;
        const struct statementRecord* l = table_code(it, le);
        const struct expressionRecord* le_e = single_return(l, 1);
        int or = method_slot(le_e, 1);
        if (or < 0) continue;
        int less = compare_slots(method_base(le_e), 1, 4);
        int equal = compare_slots(thunk_body(method_arg(le_e)), 1, 4);
        const struct statementRecord* lt = table_code(it, less), *eq = table_code(it, equal);
        const struct statementRecord* to = table_code(tt, or), *fo = table_code(ft, or);
        const struct statementRecord* ta = table_code(tt, and), *fa = table_code(ft, and);
        if (!primitive_compare(lt, 10) || !primitive_compare(eq, 4) ||
            !global_return(to, tg) || !thunk_return(fo) ||
            !thunk_return(ta) || !global_return(fa, fg)) continue;
        int slots[6] = {between,le,less,equal,or,and};
        if ((bounds_conditions[0] || bounds_conditions[1]) &&
            memcmp(bounds_slots, slots, sizeof(slots))) continue;
        memcpy(bounds_slots, slots, sizeof(slots));
        const struct statementRecord* methods[8] = {b,l,lt,eq,to,fo,ta,fa};
        for (int j = 0; j < 8; ++j) bounds_codes[j] = code(methods[j]);
        bounds_globals[0] = tg; bounds_globals[1] = fg;
        bounds_conditions[put] = e;
    }
}
/* Only declared, unqualified signatures with by-value parameters qualify.
 * Ordinary object parameters travel boxed in their original frame slots.
 * A procedure may specialize its numeric inputs without changing its
 * ordinary NIL return convention. */
static void plan_signature(struct symbolRecord* s, struct typeRecord* receiver)
{
    if (s->styp != functionSymbol || !s->u.f.code || (receiver && s->u.f.inherited)) return;
    struct typeRecord* t = s->u.f.typ;
    if (!t || t->ttyp != functionType ||
        (t->u.f.returnType && !numeric_type(t->u.f.returnType))) return;
    int count = length(t->u.f.argumentTypes), numeric = 0, index = 0;
    for (struct list* p = t->u.f.argumentTypes; p; p = p->next, ++index) {
        struct symbolRecord* arg = (struct symbolRecord*)p->value;
        if (arg->u.a.form != byValue || arg->u.a.location != index + 4) return;
        numeric += numeric_type(arg->u.a.typ);
    }
    if (!t->u.f.returnType && !numeric) return;
    int id;
    for (id = 0; id < functions.count; ++id)
        if (functions.items[id] == s->u.f.code) break;
    if (id == functions.count) return;
    LocalPlan* plan = &local_plans[id];
    plan->receiver = receiver;
    plan->numeric_params = count;
    if (numeric != count) {
        plan->param_numeric = calloc((size_t)count, 1);
        if (!plan->param_numeric) yyerror("out of memory in C backend");
        index = 0;
        for (struct list* p = t->u.f.argumentTypes; p; p = p->next)
            plan->param_numeric[index++] = numeric_type(((struct symbolRecord*)p->value)->u.a.typ);
    }
}
static int numeric_parameter(int id, int index)
{
    const LocalPlan* plan = &local_plans[id];
    return index >= 0 && index < plan->numeric_params &&
           (!plan->param_numeric || plan->param_numeric[index]);
}
/* Discovery order is a conservative topological test: any backwards
 * edge (even a harmless merge) disables ordinary single-use forwarding.
 * Tail transfers have a separate proof because their frame is departing. */
static void analyze_parameter_moves(int id)
{
    LocalPlan* plan = &local_plans[id];
    if (plan->numeric_params <= 0) return;
    Nodes v = graph(functions.items[id]);
    for (int j = 0; j < v.count; ++j) {
        const struct statementRecord* s = v.items[j];
        if (s->statementType == returnStatement || s->statementType == tailCall) continue;
        if ((s->next && node(&v, s->next) <= j) ||
            (s->statementType == conditionalStatement && s->u.c.falsePart &&
             node(&v, s->u.c.falsePart) <= j)) {
            free(v.items);
            return;
        }
    }
    plan->param_move = calloc((size_t)plan->numeric_params, 1);
    if (!plan->param_move) yyerror("out of memory in C backend");
    for (int i = 0; i < plan->numeric_params; ++i) {
        if (!numeric_parameter(id, i)) continue;
        int reads = 0;
        for (int j = 0; j < v.count && reads < 2; ++j) {
            const struct statementRecord* s = v.items[j];
            switch (s->statementType) {
            case conditionalStatement: reads += count_frame_slot(s->u.c.expr, i + 4); break;
            case expressionStatement: case returnStatement: case tailCall:
                reads += count_frame_slot(s->u.r.e, i + 4); break;
            default: break;
            }
        }
        plan->param_move[i] = reads == 1;
    }
    free(v.items);
}
static void analyze_locals(struct symbolTableRecord* syms)
{
    local_plans = calloc(functions.count, sizeof(*local_plans));
    owners = malloc(expressions.count * sizeof(*owners));
    if (!local_plans || !owners) yyerror("out of memory in C backend");
    for (int i = 0; i < expressions.count; ++i) owners[i] = -1;
    for (int i = 0; i < functions.count; ++i) local_plans[i].numeric_params = -1;
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == functionSymbol) plan_signature(s, NULL);
        else if (s->styp == classDefSymbol) {
            struct typeRecord* t = base_class(s->u.c.typ);
            if (t && t->u.c.symbols)
                for (struct list* m = t->u.c.symbols->u.c.methodTable; m; m = m->next)
                    plan_signature((struct symbolRecord*)m->value, t);
        }
    }
    analyze_arrays(syms);
    for (int id = 0; id < functions.count; ++id) {
        LocalPlan* plan = &local_plans[id];
        Nodes v = graph(functions.items[id]);
        int locals = 0;
        for (int j = 0; j < v.count; ++j) {
            const struct statementRecord* s = v.items[j];
            if (s->statementType == makeLocalsStatement) {
                ++locals;
                plan->size = s->u.k.size;
            }
        }
        // Entry is the global context; thunks don't create a local frame.
        if (id && locals == 1 && plan->size > 0) {
            plan->slots = calloc((size_t)plan->size + 1, sizeof(int));
            if (!plan->slots) yyerror("out of memory in C backend");
        }
        for (int j = 0; j < v.count; ++j) {
            const struct statementRecord* s = v.items[j];
            switch (s->statementType) {
            case conditionalStatement: local_scan(id, s->u.c.expr); break;
            case expressionStatement: case returnStatement: case tailCall:
                local_scan(id, s->u.r.e); break;
            default: break;
            }
        }
        free(v.items);
    }
    for (int id = 0; id < functions.count; ++id) {
        LocalPlan* plan = &local_plans[id];
        if (plan->slots && !plan->escapes) {
            // Generated expression helpers may be shared by IR nodes.
            // Never make a helper depend on the wrong C activation.
            for (int j = 0; j < plan->members.count; ++j) {
                const struct expressionRecord* e = plan->members.items[j];
                int slot = local_slot(e), ei = expression_id(e);
                if (slot >= 0 && slot <= plan->size && ei >= 0 && owners[ei] != id)
                    plan->slots[slot] = -1;
            }
            for (int j = 0; j <= plan->size; ++j)
                if (plan->slots[j] == 1) plan->slots[j] = ++plan->count;
        }
        if (plan->escapes) plan->numeric_params = -1;
        if (plan->numeric_params >= 0) {
            for (int j = 0; j < plan->members.count; ++j) {
                const struct expressionRecord* e = plan->members.items[j];
                int ei = expression_id(e);
                if (e->operator == getOffset && e->u.o.base->operator == getCurrentContext &&
                    e->u.o.location >= 4 && ei >= 0 && owners[ei] != id)
                    plan->numeric_params = -1;
            }
        }
        free(plan->members.items);
        analyze_parameter_moves(id);
    }
    if (array_put_id >= 0 && local_plans[array_put_id].numeric_params < 0) {
        array_put_id = -1; transfer_store = NULL;
    }
    if (array_at_id >= 0 && local_plans[array_at_id].escapes) { array_at_id = -1; array_read = NULL; }
}
/* 1-based dense index; zero means use the original boxed frame access. */
static int promoted(const struct expressionRecord* e)
{
    int slot = local_slot(e), ei = expression_id(e);
    if (slot < 0 || ei < 0 || owners[ei] < 0) return 0;
    LocalPlan* plan = &local_plans[owners[ei]];
    return plan->count && slot <= plan->size && plan->slots[slot] > 0 ?
           plan->slots[slot] : 0;
}

/* A parameter has a scalar shadow only while its numeric entry is active.
 * Boxed entries initialize all shadows to the boxed sentinel. */
static int parameter(const struct expressionRecord* e)
{
    if (e->operator != getOffset || e->u.o.base->operator != getCurrentContext ||
        e->u.o.location < 4) return -1;
    int ei = expression_id(e);
    if (ei < 0 || owners[ei] < 0) return -1;
    int index = e->u.o.location - 4;
    return numeric_parameter(owners[ei], index) ? index : -1;
}
static int array_method(const struct expressionRecord* e, int slot, int count)
{
    return array_class && e->operator == doFunctionCall &&
           e->u.f.fun->operator == makeMethodContext &&
           e->u.f.fun->u.o.location == slot &&
           base_class(e->u.f.fun->u.o.base->resultType) == array_class &&
           length(e->u.f.args) == count;
}
static int numeric_call(const struct expressionRecord* e)
{
    if (!e || e->operator != doFunctionCall) return -1;
    if (array_put_id >= 0 && array_method(e, array_put_slot, 2)) return array_put_id;
    const struct expressionRecord* fun = e->u.f.fun;
    const struct statementRecord* target;
    if (fun->operator == makeClosure) target = fun->u.l.code;
    else if (fun->operator == makeMethodContext) {
        /* Prefer the established primitive scalar path. For other methods,
         * select the declared descriptor, checked again at runtime before
         * evaluating any argument. Inherited methods share that descriptor. */
        if (numeric_op(e).arity) return -1;
        struct typeRecord* t = base_class(fun->u.o.base->resultType);
        if (!t && frame_offset(fun->u.o.base, 1)) {
            int ei = expression_id(e);
            if (ei >= 0 && owners[ei] >= 0) t = local_plans[owners[ei]].receiver;
        }
        int slot = fun->u.o.location;
        if (!t || !t->u.c.staticTable || slot < 5 || slot > (t->u.c.staticTable->size >> 2))
            return -1;
        target = (const struct statementRecord*)t->u.c.staticTable->data[slot];
    } else return -1;
    for (int id = 0; id < functions.count; ++id)
        if (functions.items[id] == target)
            return local_plans[id].numeric_params == length(e->u.f.args) ? id : -1;
    return -1;
}
/* Disjoint keys for locals and parameter slots; -1 means neither. */
static int storage_slot(const struct expressionRecord* e)
{
    int p = parameter(e);
    return p >= 0 ? -2 - p : local_slot(e);
}

/* A scalar read is a snapshot of an object that has not escaped yet.
 * If evaluation of the right operand can expose that same local (including
 * a guarded fallback), materialize the left first, preserving aliasing. */
static int mentions_local(const struct expressionRecord* e, int slot);
static int mentions_args(struct list* p, int slot)
{
    for (; p; p = p->next)
        if (mentions_local((struct expressionRecord*)p->value, slot)) return 1;
    return 0;
}
static int mentions_local(const struct expressionRecord* e, int slot)
{
    if (storage_slot(e) == slot) return 1;
    switch (e->operator) {
    case getOffset: case makeReference: case makeMethodContext:
    case evalThunk: case evalReference: return mentions_local(e->u.o.base, slot);
    case assignment: case commaOp:
        return mentions_local(e->u.a.left, slot) || mentions_local(e->u.a.right, slot);
    case makeClosure: return mentions_local(e->u.l.context, slot);
    case doFunctionCall:
        return mentions_local(e->u.f.fun, slot) || mentions_args(e->u.f.args, slot);
    case doSpecialCall: return mentions_args(e->u.c.args, slot);
    case buildInstance:
        return mentions_local(e->u.n.table, slot) || mentions_args(e->u.n.args, slot);
    case patternMatch:
        return mentions_local(e->u.p.base, slot) || mentions_local(e->u.p.class, slot) ||
               mentions_args(e->u.p.args, slot);
    default: return 0;
    }
}

static int has_number(const struct expressionRecord* e)
{
    return e->operator == genIntegerConstant || e->operator == genRealConstant ||
           (e->operator == getOffset && promoted(e)) || parameter(e) >= 0 ||
           numeric_call(e) >= 0 || numeric_op(e).arity;
}

static void number(const struct expressionRecord* e)
{
    if (has_number(e)) fprintf(out, "n%d()", expr(e));
    else fprintf(out, "native_fast_boxed(e%d())", expr(e));
}

static void read_guard(int real, int slot, const struct statementRecord* method)
{
    if (method) fprintf(out, ",%s,%d,&c%d", real ? "NATIVE_REAL" : "NATIVE_INTEGER", slot, code(method));
    else fputs(",NATIVE_BOXED,0,NULL", out);
}
/* Implicit method receivers (including lexical context chains) may have
 * no result type on their IR base. The runtime verifies the marker.
 * Do not route ordinary current-frame/global slots through field helpers. */
static int field_candidate(const struct expressionRecord* base)
{
    return base_class(base->resultType) ||
           (base->operator == getOffset && base->u.o.location == 1);
}
static void numeric_operand(const struct expressionRecord* e, int peek, int real,
                            int slot, const struct statementRecord* method)
{
    if (peek && array_at_id >= 0 && array_method(e, array_at_slot, 1)) {
        fprintf(out, "native_method_peek_call(e%d(),%d,&c%d,pf%d,",
                expr(e->u.f.fun->u.o.base), array_at_slot, array_at_id, array_at_id);
        args(e->u.f.args);
        read_guard(real, slot, method);
        fputc(')', out);
    } else if (peek && e->operator == doSpecialCall && e->u.c.index == 16 &&
               length(e->u.c.args) == 2) {
        fprintf(out, "native_vector_peek(e%d,e%d", expr((struct expressionRecord*)e->u.c.args->value),
                expr((struct expressionRecord*)e->u.c.args->next->value));
        read_guard(real, slot, method);
        fputc(')', out);
    } else if (peek && e->operator == getOffset && !has_number(e) &&
               e->u.o.location >= 2 && field_candidate(e->u.o.base) &&
               (base_class(e->resultType) == integerType || base_class(e->resultType) == realType)) {
        fprintf(out, "native_field_peek(e%d,%d,", expr(e->u.o.base), e->u.o.location);
        quote(e->u.o.symbol);
        read_guard(real, slot, method);
        fputc(')', out);
    } else number(e);
}
/* Passing an existing variable must preserve its object identity. Fresh
 * numeric expressions may travel through the specialized ABI unboxed. */
static int parameter_move(const struct expressionRecord* e);
static void argument_number(const struct expressionRecord* e)
{
    if ((e->operator == getOffset && promoted(e)) ||
        (parameter(e) >= 0 && !parameter_move(e)))
        fprintf(out, "native_fast_boxed(e%d())", expr(e));
    else number(e);
}
/* A terminal transfer can move the sole occurrence of a private scalar
 * out of the departing frame. If another argument or the receiver uses
 * that slot, materialize normally so both uses see the very same object.
 * Guarded method fallback always uses the ordinary boxed callbacks. */
static int tail_move(const struct expressionRecord* call, const struct list* arg)
{
    const struct expressionRecord* e = (const struct expressionRecord*)arg->value;
    if (!(e->operator == getOffset && (promoted(e) || parameter(e) >= 0))) return 0;
    int slot = storage_slot(e);
    if (mentions_local(call->u.f.fun, slot)) return 0;
    for (struct list* p = call->u.f.args; p; p = p->next)
        if (p != arg && mentions_local((struct expressionRecord*)p->value, slot)) return 0;
    return 1;
}
static int parameter_move(const struct expressionRecord* e)
{
    int p = parameter(e);
    if (p < 0) return 0;
    const LocalPlan* plan = &local_plans[owners[expression_id(e)]];
    return plan->param_move && plan->param_move[p];
}
static void number_call(const struct expressionRecord* e, int target, int tail)
{
    if (e->u.f.fun->operator == makeMethodContext) {
        fprintf(out, "native_method_number_%s(e%d(),%d,&c%d,nf%d,%d,",
                tail ? "tail" : "call", expr(e->u.f.fun->u.o.base),
                e->u.f.fun->u.o.location, target, target, length(e->u.f.args));
        args(e->u.f.args);
        fputs(",(NativeNumberExpr const[]){", out);
    } else fprintf(out, "native_direct_%s(e%d(),nf%d,%d,(NativeNumberExpr const[]){",
            tail ? "number_tail" : "stack_number_call", expr(e->u.f.fun->u.l.context), target, length(e->u.f.args));
    int index = 0;
    for (struct list* p = e->u.f.args; p; p = p->next, ++index) {
        char adapter = !numeric_parameter(target, index) ? 'b' :
                       (tail ? tail_move(e, p) : parameter_move((struct expressionRecord*)p->value)) ? 'n' : 'a';
        fprintf(out, "%c%d,", adapter, expr((struct expressionRecord*)p->value));
    }
    fputs("NULL}", out);
    if (tail && e->u.f.fun->operator == makeMethodContext)
        fprintf(out, ",%d", tail == 1); /* preserve the original fallback */
    fputc(')', out);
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
    int target = numeric_call(e);
    if (target >= 0) {
        fputs(" return ", out);
        number_call(e, target, 0);
        fputs("; }\n", out);
        return;
    }
    if (parameter(e) >= 0) {
        fprintf(out, " return native_fast_param_load(%d); }\n", parameter(e));
        return;
    }
    if (e->operator == getOffset && promoted(e)) {
        fprintf(out, " return native_fast_local_load(%d,%d); }\n", promoted(e) - 1, local_slot(e));
        return;
    }
    if (e->operator == genIntegerConstant || e->operator == genRealConstant) {
        fputs(" return ", out);
        if (e->operator == genIntegerConstant) int_literal(e, "native_fast_int");
        else real_bits(e, "native_fast_real_bits");
        fputs("; }\n", out);
        return;
    }
    NumericOp n = numeric_op(e);
    int real = n.index >= 24;
    const char* type = real ? "LedaReal" : "LedaInt";
    const char* read = real ? "native_fast_as_real" : "native_fast_as_int";
    int local = (n.left->operator == getOffset && promoted(n.left)) || parameter(n.left) >= 0;
    fputs(" NativeNumber a = ", out);
    if (local && n.right && mentions_local(n.right, storage_slot(n.left)))
        fprintf(out, "native_fast_boxed(e%d())", expr(n.left));
    else {
        /* No read identity may escape through a peek. A left operand
         * can stay scalar if the next evaluation is inert, or the direct
         * real primitive consumes its payload before evaluating the right. */
        int peek = !n.right || n.right->operator == genIntegerConstant ||
                   n.right->operator == genRealConstant || (real && !n.method);
        numeric_operand(n.left, peek, real, n.method ? e->u.f.fun->u.o.location : 0, n.method);
    }
    fputs(";\n", out);
    if (n.method) {
        int slot = e->u.f.fun->u.o.location;
        fprintf(out, " if (!native_fast_method(a,%s,%d,&c%d))\n"
                     "  return native_fast_boxed(native_method_call(",
                real ? "NATIVE_REAL" : "NATIVE_INTEGER", slot, code(n.method));
        if (local) fprintf(out, "e%d()", expr(n.left));
        else fputs("native_fast_box(a)", out);
        fprintf(out, ",%d,%d,", slot, n.arity - 1);
        args(e->u.f.args);
        fputs(",0));\n", out);
    }
    // A real primitive reads its first payload before evaluating the second.
    // A method receives both already-evaluated arguments, just like integers.
    int early = real && !n.method && n.arity == 2;
    if (early) fprintf(out, " %s x = %s(a);\n", type, read);
    if (n.arity == 2) {
        if (!early) fputs(" native_fast_push(a);\n", out);
        fputs(" NativeNumber b = ", out); numeric_operand(n.right, 1, real, 0, NULL); fputs(";\n", out);
        if (!early) fputs(" native_fast_pop(&a);\n", out);
    }
    if (n.method) {
        fputs(" fileName = ", out); quote(n.ret->fileName);
        fprintf(out, "; linenumber = %d;\n", n.ret->lineNumber);
    }
    if (!early) fprintf(out, " %s x = %s(a);\n", type, read);
    if (n.arity == 2) fprintf(out, " %s y = %s(b);\n", type, read);
    fputs(" return ", out);
    switch (n.index) {
    case 4: case 30: fputs("native_fast_bool(x == y)", out); break;
    case 10: case 28: fputs("native_fast_bool(x < y)", out); break;
    case 5: case 6: case 7:
        fprintf(out, "native_fast_int(native_fast_wrap((LedaUInt)x %c (LedaUInt)y))",
                n.index == 5 ? '+' : n.index == 6 ? '-' : '*'); break;
    case 8: fputs("native_fast_int(native_integer_divide(x,y))", out); break;
    case 11: fputs("native_fast_int(x | y)", out); break;
    case 12: fputs("native_fast_int(x & y)", out); break;
    case 13: fputs("native_fast_int(~x)", out); break;
    case 14: fputs("native_fast_real((LedaReal)x)", out); break;
    case 24: case 25: case 26: case 27:
        fprintf(out, "native_fast_real(x %c y)", "+-*/"[n.index - 24]); break;
    case 29: fputs("native_fast_int(native_real_to_int(x))", out); break;
    default: yyerror("unsupported numeric operation");
    }
    fputs("; }\n", out);
}

/* Runtime marker checks also cover implicit receivers and generic calls.
 * Only direct offset stores of fresh numeric expressions use this path;
 * address-taken writes and alias transfers retain ordinary boxed semantics. */
static int field_assignment(const struct expressionRecord* e)
{
    return e->operator == assignment && !promoted(e) &&
           e->u.a.left->operator == makeReference && e->u.a.left->u.o.location >= 2 &&
           field_candidate(e->u.a.left->u.o.base) && has_number(e->u.a.right);
}

static void emit_expr(int id)
{
    const struct expressionRecord* e = expressions.items[id];
    fprintf(out, "static inline Value* e%d(void) { return ", id);
    if (numeric_op(e).arity || numeric_call(e) >= 0) {
        fprintf(out, "native_fast_box(n%d()); }\n", id);
        return;
    }
    if (parameter(e) >= 0) {
        fprintf(out, "native_param_box(%d); }\n", parameter(e));
        return;
    }
    if (e->operator == getOffset && promoted(e)) {
        fprintf(out, "native_local_box(%d,%d); }\n", promoted(e) - 1, local_slot(e));
        return;
    }
    switch (e->operator) {
    case getCurrentContext: fputs("currentContext", out); break;
    case getGlobalOffset: fprintf(out, "globalContext->data[%d]", e->u.o.location); break;
    case getOffset: case makeReference: case makeMethodContext:
        fprintf(out, "%s(e%d(),%d,", e->operator == getOffset ? "native_fast_offset" :
            e->operator == makeReference ? "native_reference" : "native_method_context",
            expr(e->u.o.base), e->u.o.location);
        quote(e->u.o.symbol); fputc(')', out); break;
    case genIntegerConstant: int_literal(e, "native_int"); break;
    case genCharacterConstant:
        fprintf(out, "native_character(%d,(LedaInt)%" PRIdPTR ")",
            e->resultType->u.c.globalLocation, e->u.i.value); break;
    case genRealConstant: real_bits(e, "native_real_bits"); break;
    case genStringConstant:
        fputs("native_string(", out); quote(e->u.s.value); fputc(')', out); break;
    case assignment: {
        if (promoted(e)) {
            const struct expressionRecord* rhs = e->u.a.right;
            fprintf(out, "native_fast_local_store(%d,%d,", promoted(e) - 1, local_slot(e));
            // An assignment from another local must share its object, not
            // copy an unboxed payload into two independent lazy boxes.
            argument_number(rhs);
            fputc(')', out);
            break;
        }
        const struct expressionRecord* l = e->u.a.left;
        if (field_assignment(e)) {
            fprintf(out, "native_field_assign(e%d,%d,a%d,", expr(l->u.o.base),
                    l->u.o.location, expr(e->u.a.right));
            quote(e->u.a.symbol); fputc(')', out); break;
        }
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
        if (array_allocs[id]) {
            struct list* p = e->u.c.args;
            fprintf(out, "native_vector_allocate(e%d,(NativeNumberExpr const[]){", expr((struct expressionRecord*)p->value));
            for (p = p->next; p; p = p->next) fprintf(out, "a%d,", expr((struct expressionRecord*)p->value));
            fputs("NULL})", out);
        } else if (e == array_read && numeric_op((struct expressionRecord*)e->u.c.args->next->value).arity) {
            struct list* p = e->u.c.args;
            fprintf(out, "native_vector_get_number(e%d,n%d)", expr((struct expressionRecord*)p->value),
                    expr((struct expressionRecord*)p->next->value));
        } else if (e->u.c.index == 17 && length(e->u.c.args) == 3) {
            struct list* p = e->u.c.args;
            const struct expressionRecord* v = (struct expressionRecord*)p->next->next->value;
            int scalar_index = e == transfer_store && numeric_op((struct expressionRecord*)p->next->value).arity;
            fprintf(out, "%s(e%d,%c%d,%c%d)", scalar_index ? "native_vector_put_number" : "native_vector_put",
                    expr((struct expressionRecord*)p->value), scalar_index ? 'n' : 'e',
                    expr((struct expressionRecord*)p->next->value),
                    e == transfer_store && parameter(v) >= 0 ? 'n' : 'a', expr(v));
        } else {
            fprintf(out, "native_special(%d,", e->u.c.index); args(e->u.c.args); fputc(')', out);
        }
        break;
    case evalThunk: case evalReference:
        fprintf(out, "%s(e%d())", e->operator == evalThunk ? "native_thunk" : "native_deref",
            expr(e->u.o.base)); break;
    case buildInstance:
        if (field_allocs[id] >= 0) {
            fprintf(out, "native_field_instance(e%d,&field_layout%d,(NativeNumberExpr const[]){",
                    expr(e->u.n.table), field_allocs[id]);
            for (struct list* p = e->u.n.args; p; p = p->next)
                fprintf(out, "a%d,", expr((struct expressionRecord*)p->value));
            fputs("NULL})", out);
        } else {
            fprintf(out, "native_instance(e%d,%d,", expr(e->u.n.table), e->u.n.size);
            args(e->u.n.args); fputc(')', out);
        }
        break;
    case commaOp:
        fprintf(out, "(e%d(),e%d())", expr(e->u.a.left), expr(e->u.a.right)); break;
    case patternMatch:
        fprintf(out, "native_pattern(e%d,e%d,", expr(e->u.p.base), expr(e->u.p.class));
        args(e->u.p.args); fputc(')', out); break;
    default: yyerror("unsupported C backend expression");
    }
    fputs("; }\n", out);
}
static void exit_function(int count, int numeric)
{
    if (count) fputs("native_local_values = saved_locals; ", out);
    if (numeric) fputs("native_param_values = saved_params; ", out);
    fputs("return result; }\n", out);
}
static void jump(Nodes* v, const struct statementRecord* s, int count, int numeric)
{
    if (s) fprintf(out, "goto L%d;\n", node(v, s));
    else {
        fputs(numeric ? "{ NativeNumber result = native_fast_boxed(NULL); " :
                        "{ Value* result = NULL; ", out);
        exit_function(count, numeric);
    }
}
static void emit_condition(const struct expressionRecord* e)
{
    if (e == bounds_conditions[0] || e == bounds_conditions[1]) {
        fputs("native_array_bounds(currentContext->data[1],", out);
        if (e == bounds_conditions[1]) fputs("native_fast_param_load(1)", out);
        else fputs("native_fast_boxed(currentContext->data[4])", out);
        fprintf(out, ",&bounds_plan,e%d)", expr(e));
    } else fprintf(out, "native_fast_true(e%d())", expr(e));
}
static void emit_function(int id)
{
    Nodes v = graph(functions.items[id]);
    int params = local_plans[id].numeric_params;
    int numeric = params >= 0;
    int count = local_plans[id].count;
    if (numeric) {
        fprintf(out, "static Value* f%d(void) { NativeNumber params[%d] = {{0}}; "
                     "return native_fast_box(nf%d(params)); }\n", id, params + 1, id);
        fprintf(out, "static NativeNumber nf%d(NativeNumber* params) {\n"
                     " native_check_roots();\n NativeNumber* saved_params = native_param_values;\n"
                     " native_param_values = params;\n", id);
    } else fprintf(out, "static Value* f%d(void) {\n native_check_roots();\n", id);
    if (count) fprintf(out, " NativeNumber locals[%d] = {{0}};\n"
                           " NativeNumber* saved_locals = native_local_values;\n"
                           " native_local_values = locals;\n", count);
    jump(&v, v.items[0], count, numeric);
    for (int i = 0; i < v.count; ++i) {
        const struct statementRecord* s = v.items[i];
        fprintf(out, "L%d: fileName = ", i); quote(s->fileName);
        fprintf(out, "; linenumber = %d;\n", s->lineNumber);
        switch (s->statementType) {
        case makeLocalsStatement: fprintf(out, "native_locals(%d);\n", s->u.k.size); break;
        case expressionStatement: fprintf(out, "native_check_statement(e%d());\n", expr(s->u.r.e)); break;
        case returnStatement:
            if (numeric && numeric_call(s->u.r.e) >= 0) {
                fputs("{ NativeNumber result = native_fast_boxed(", out);
                number_call(s->u.r.e, numeric_call(s->u.r.e), 2);
                fputs("); ", out);
                exit_function(count, numeric);
                continue;
            }
            if (numeric) {
                fputs("{ NativeNumber result = ", out);
                if (s->u.r.e) number(s->u.r.e);
                else fputs("native_fast_boxed(NULL)", out);
                fputs("; ", out);
            } else if (s->u.r.e) fprintf(out, "{ Value* result = e%d(); ", expr(s->u.r.e));
            else fputs("{ Value* result = NULL; ", out);
            exit_function(count, numeric);
            continue;
        case tailCall:
            fputs(numeric ? "{ NativeNumber result = native_fast_boxed(" : "{ Value* result = ", out);
            if (numeric_call(s->u.r.e) >= 0)
                number_call(s->u.r.e, numeric_call(s->u.r.e), 1);
            else call(s->u.r.e, 1);
            fputs(numeric ? "); " : "; ", out);
            exit_function(count, numeric);
            continue;
        case conditionalStatement:
            fputs("if (", out); emit_condition(s->u.c.expr); fputs(") { ", out);
            jump(&v, s->next, count, numeric); fputs("} else { ", out);
            jump(&v, s->u.c.falsePart, count, numeric); fputs("}\n", out); continue;
        case nullStatement: break;
        default: yyerror("unsupported C backend statement");
        }
        jump(&v, s->next, count, numeric);
    }
    fputs("}\n", out);
    free(v.items);
}
static void emit_peek_function(void)
{
    if (array_at_id < 0) return;
    const struct statementRecord* start = skip_null(functions.items[array_at_id]);
    const struct statementRecord* cond = skip_null(start->next);
    const struct statementRecord* yes = skip_null(cond->next);
    const struct statementRecord* no = skip_null(cond->u.c.falsePart);
    struct list* p = yes->u.r.e->u.c.args;
    fprintf(out, "static inline NativeNumber pf%d(NativeNumberKind kind,int slot,const NativeCode* expected) {\n"
                 " native_check_roots(); native_locals(0); fileName = ", array_at_id);
    quote(cond->fileName);
    fprintf(out, "; linenumber = %d;\n if (", cond->lineNumber);
    emit_condition(cond->u.c.expr);
    fputs(") { fileName = ", out);
    quote(yes->fileName);
    int scalar_index = numeric_op((struct expressionRecord*)p->next->value).arity != 0;
    fprintf(out, "; linenumber = %d; return %s(e%d,%c%d,kind,slot,expected); }\n fileName = ",
            yes->lineNumber, scalar_index ? "native_vector_peek_number" : "native_vector_peek",
            expr((struct expressionRecord*)p->value), scalar_index ? 'n' : 'e',
            expr((struct expressionRecord*)p->next->value));
    quote(no->fileName);
    fprintf(out, "; linenumber = %d; return native_fast_boxed(", no->lineNumber);
    if (no->u.r.e) fprintf(out, "e%d()", expr(no->u.r.e));
    else fputs("NULL", out);
    fputs("); }\n", out);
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
    analyze_locals(syms);
    analyze_bounds(syms);
    /* Only emit argument adapters actually referenced by a numeric call. */
    unsigned char* number_args = calloc(expressions.count, 1);
    array_allocs = calloc(expressions.count, 1);
    field_allocs = malloc((size_t)expressions.count * sizeof(int));
    if (!number_args || !array_allocs || !field_allocs) yyerror("out of memory in C backend");
    for (int i = 0; i < expressions.count; ++i) {
        const struct expressionRecord* e = expressions.items[i];
        field_allocs[i] = -1;
        if (e->operator == buildInstance) {
            struct typeRecord* t = base_class(e->resultType);
            if (t && t != array_class && t->u.c.symbols && t->u.c.symbols->size == e->u.n.size &&
                field_count(t->u.c.symbols))
                field_allocs[i] = node(&field_classes, t->u.c.symbols);
        }
        if (array_class && e->operator == buildInstance && base_class(e->resultType) == array_class &&
            length(e->u.n.args) == 3) {
            const struct expressionRecord* data = (struct expressionRecord*)e->u.n.args->next->next->value;
            if (data->operator == doSpecialCall && data->u.c.index == 15 && data->u.c.args)
                array_allocs[expr(data)] = 1;
        }
    }
    for (int i = 0; i < expressions.count; ++i) {
        const struct expressionRecord* e = expressions.items[i];
        if (field_allocs[i] >= 0)
            for (struct list* p = e->u.n.args; p; p = p->next)
                number_args[expr((struct expressionRecord*)p->value)] |= 1;
        if (field_assignment(e)) number_args[expr(e->u.a.right)] |= 1;
        int target = numeric_call(e);
        if (target >= 0) {
            int index = 0;
            for (struct list* p = e->u.f.args; p; p = p->next, ++index)
                number_args[expr((struct expressionRecord*)p->value)] |=
                    numeric_parameter(target, index) ? 1 : 2;
        }
        if (array_allocs[i])
            for (struct list* p = e->u.c.args->next; p; p = p->next)
                number_args[expr((struct expressionRecord*)p->value)] |= 1;
        if (e->operator == doSpecialCall && e->u.c.index == 17 && length(e->u.c.args) == 3 &&
            (e != transfer_store || parameter((struct expressionRecord*)e->u.c.args->next->next->value) < 0))
            number_args[expr((struct expressionRecord*)e->u.c.args->next->next->value)] |= 1;
    }
    out = fopen(path, "w");
    if (!out) { perror(path); exit(1); }
    fputs("/* Generated by lc -C; compile as C99. */\n#include <stddef.h>\n#include \"native_runtime.h\"\n", out);
    fprintf(out, "#if LEDA_WORD_BYTES != %d\n#error \"Leda C source and runtime numeric widths differ\"\n#endif\n", LEDA_WORD_BYTES);
    emit_field_layouts();
    for (int i = 0; i < expressions.count; ++i) {
        fprintf(out, "static inline Value* e%d(void);\n", i);
        if (number_args[i] & 1) fprintf(out, "static inline NativeNumber a%d(void);\n", i);
        if (number_args[i] & 2) fprintf(out, "static inline NativeNumber b%d(void);\n", i);
        if (has_number(expressions.items[i])) fprintf(out, "static inline NativeNumber n%d(void);\n", i);
    }
    for (int i = 0; i < functions.count; ++i) {
        fprintf(out, "static Value* f%d(void);\n", i);
        if (local_plans[i].numeric_params >= 0) {
            fprintf(out, "static NativeNumber nf%d(NativeNumber*);\n"
                         "static const NativeCode c%d = {f%d,nf%d,\"", i, i, i, i);
            for (int j = 0; j < local_plans[i].numeric_params; ++j)
                fputc(numeric_parameter(i, j) ? '1' : '0', out);
            fputs("\",1};\n", out);
        } else fprintf(out, "static const NativeCode c%d = {f%d,NULL,NULL,%d};\n", i, i, i == array_at_id);
    }
    if (bounds_conditions[0] || bounds_conditions[1]) {
        fputs("static const NativeBoundsPlan bounds_plan = {", out);
        for (int j = 0; j < 6; ++j) fprintf(out, "%d,", bounds_slots[j]);
        fprintf(out, "%d,%d,", bounds_globals[0], bounds_globals[1]);
        for (int j = 0; j < 8; ++j) fprintf(out, "&c%d,", bounds_codes[j]);
        fputs("};\n", out);
    }
    if (array_at_id >= 0)
        fprintf(out, "static inline NativeNumber pf%d(NativeNumberKind,int,const NativeCode*);\n", array_at_id);
    for (int i = 0; i < expressions.count; ++i) {
        if (has_number(expressions.items[i])) emit_number(i);
        emit_expr(i);
        if (number_args[i] & 1) {
            fprintf(out, "static inline NativeNumber a%d(void) { return ", i);
            argument_number(expressions.items[i]);
            fputs("; }\n", out);
        }
        if (number_args[i] & 2)
            fprintf(out, "static inline NativeNumber b%d(void) { return native_fast_boxed(e%d()); }\n", i, i);
    }
    for (int i = 0; i < functions.count; ++i) emit_function(i);
    emit_peek_function();
    fprintf(out, "int main(void) {\n native_init(%d,%d,%d);\n", statics, heap, syms->size);
    for (struct list* p = syms->firstSymbol; p; p = p->next) {
        struct symbolRecord* s = (struct symbolRecord*)p->value;
        if (s->styp == functionSymbol)
            fprintf(out, "globalContext->data[%d] = (Value*)&c%d;\n", s->u.f.location, code(s->u.f.code));
        else if (s->styp == classDefSymbol) {
            struct typeRecord* cls = checkClass(s->u.c.typ);
            struct ledaValue* t = cls->u.c.staticTable;
            if (!t) continue;
            fprintf(out, "native_class(%d,%d);\n", s->u.c.location, (int)(t->size >> 2));
            for (struct list* q = cls->u.c.symbols->u.c.methodTable; q; q = q->next) {
                struct symbolRecord* member = (struct symbolRecord*)q->value;
                if (member->styp == sharedSymbol)
                    fprintf(out, "native_shared(%d,%d,%d);\n", s->u.c.location,
                        member->u.shared.location, member->u.shared.storageLocation);
            }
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
            quote(printedName(s->name)); fputs(");\n", out);
        }
    }
    fputs("native_start(&c0);\nreturn 0;\n}\n", out);
    int failed = ferror(out);
    if (fclose(out) || failed) { perror(path); exit(1); }
    for (int i = 0; i < functions.count; ++i) {
        free(local_plans[i].slots);
        free(local_plans[i].param_numeric);
        free(local_plans[i].param_move);
    }
    free(local_plans); free(owners); free(number_args); free(array_allocs);
    free(field_allocs); free(field_classes.items);
    free(expressions.items); free(functions.items);
}
