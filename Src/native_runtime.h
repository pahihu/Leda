/* Native Leda runtime interface. Generated C99 uses only this interface. */
#ifndef LEDA_NATIVE_RUNTIME_H
#define LEDA_NATIVE_RUNTIME_H
#include "memory.h"
#include "numeric.h"
#include <string.h>
typedef struct ledaValue Value;
typedef Value* (*NativeExpr)(void);
typedef struct NativeCode NativeCode;
/* Numeric expressions and per-activation shadows; never stored in the Leda heap or boxed ABI. */
typedef enum { NATIVE_BOXED, NATIVE_INTEGER, NATIVE_REAL } NativeNumberKind;
typedef struct {
    NativeNumberKind kind;
    union { Value* box; LedaInt i; LedaReal r; } u;
} NativeNumber;
/* A promoted local's boxed representation, when present, lives in the
 * ordinary GC-traced frame slot, not in this C stack array. */
typedef NativeNumber (*NativeNumberExpr)(void);
typedef NativeNumber (*NativeNumberCode)(NativeNumber*);
/* Optional numeric entry and exact parameter representation signature.
 * Older generated C descriptors initialize only run and remain boxed. */
struct NativeCode {
    NativeExpr run;
    NativeNumberCode numeric;
    const char* signature;
    int stack_safe; /* generated nonescaping activation proof */
};
typedef struct {
    int between, less_equal, less, equal, logical_or, logical_and;
    int true_slot, false_slot;
    const NativeCode *between_code, *le_code, *less_code, *equal_code;
    const NativeCode *true_or, *false_or, *true_and, *false_and;
} NativeBoundsPlan;
int native_array_bounds(Value* array, NativeNumber index, const NativeBoundsPlan* plan,
                        NativeExpr fallback);
typedef NativeNumber (*NativeReadCode)(NativeNumberKind, int, const NativeCode*);
/* Static descriptor: logical last slot and dense shadow indices (-1 for
 * nonnumeric slots). The descriptor outlives all instances. */
typedef struct { int size, count; const int* indices; } NativeFieldLayout;
Value* native_field_instance(NativeExpr table, const NativeFieldLayout* layout,
                             NativeNumberExpr const* args);
Value* native_field_assign(NativeExpr base, int slot, NativeNumberExpr rhs, char* symbol);
NativeNumber native_field_peek(NativeExpr base, int index, char* symbol,
                               NativeNumberKind kind, int slot, const NativeCode* expected);
Value* native_vector_allocate(NativeExpr size, NativeNumberExpr const* values);
Value* native_vector_put(NativeExpr base, NativeExpr index, NativeNumberExpr value);
Value* native_vector_get_number(NativeExpr base, NativeNumberExpr index);
Value* native_vector_put_number(NativeExpr base, NativeNumberExpr index, NativeNumberExpr value);
NativeNumber native_vector_peek_number(NativeExpr base, NativeNumberExpr index,
                                       NativeNumberKind kind, int slot, const NativeCode* expected);
NativeNumber native_vector_peek(NativeExpr base, NativeExpr index,
                                 NativeNumberKind kind, int slot, const NativeCode* expected);
NativeNumber native_method_number_call(Value* context, int slot, const NativeCode* expected,
                                       NativeNumberCode code, int count,
                                       NativeExpr const* boxed, NativeNumberExpr const* args);
Value* native_method_number_tail(Value* context, int slot, const NativeCode* expected,
                                NativeNumberCode code, int count,
                                NativeExpr const* boxed, NativeNumberExpr const* args,
                                int fallback_tail);
Value* native_direct_number_tail(Value* context, NativeNumberCode code, int count,
                                 NativeNumberExpr const* args);
NativeNumber native_method_peek_call(Value* context, int slot, const NativeCode* expected,
                                     NativeReadCode code, NativeExpr const* args,
                                     NativeNumberKind kind, int guard_slot, const NativeCode* guard);

extern NativeNumber* native_param_values;
NativeNumber native_param_load(int index);
Value* native_param_box(int index);
NativeNumber native_direct_number_call(Value* context, NativeNumberCode code, int count,
                                       NativeNumberExpr const* args);
NativeNumber native_direct_stack_number_call(Value* context, NativeNumberCode code, int count,
                                             NativeNumberExpr const* args);
extern NativeNumber* native_local_values;
NativeNumber native_local_load(int index, int slot);
Value* native_local_box(int index, int slot);
Value* native_local_store(int index, int slot, NativeNumber n);
NativeNumber native_number_boxed(Value* v);
NativeNumber native_number_int(LedaInt i);
NativeNumber native_number_real(LedaReal r);
NativeNumber native_number_real_bits(LedaUInt bits);
Value* native_box_number(NativeNumber n);
LedaInt native_number_as_int(NativeNumber n);
LedaReal native_number_as_real(NativeNumber n);
void native_number_push(NativeNumber n);
void native_number_pop(NativeNumber* n);
int native_number_method(NativeNumber n, NativeNumberKind kind, int slot,
                         const NativeCode* expected);
NativeNumber native_number_bool(int b);
LedaInt native_wrap_integer(LedaUInt bits);
LedaInt native_integer_divide(LedaInt x, LedaInt y);
LedaInt native_real_to_int(LedaReal value);
extern char* fileName;
extern int linenumber;
extern int displayOperators;
void native_init(int statics, int heap, int globals);
void native_class(int slot, int size);
void native_method(int slot, int index, const NativeCode* code);
void native_shared(int slot, int index, int storage);
void native_finish_class(int slot, int parent, int metaclass, const char* name);
void native_builtins(int integer, int real, int string, int trueClassSlot,
                     int falseClassSlot, int trueSlot, int falseSlot);
void native_start(const NativeCode* entry);
Value* native_int(LedaInt n);
Value* native_character(int slot, LedaInt n);
Value* native_real(LedaReal n);
Value* native_real_bits(LedaUInt bits);
/* Copies an external, nonmoving NUL-terminated C string. */
Value* native_string(char* s);
Value* native_offset(Value* base, int slot, char* symbol);
Value* native_reference(Value* base, int slot, char* symbol);
Value* native_assign(NativeExpr base, int slot, NativeExpr rhs, char* symbol);
Value* native_method_context(Value* base, int slot, char* symbol);
Value* native_closure(Value* context, const NativeCode* code);
Value* native_call(NativeExpr fun, int count, NativeExpr const* args, int tail);
Value* native_direct_call(Value* context, const NativeCode* code, int count,
                          NativeExpr const* args, int tail);
Value* native_method_call(Value* context, int slot, int count,
                          NativeExpr const* args, int tail);
Value* native_thunk(Value* closure);
Value* native_deref(Value* ref);
Value* native_special(int index, NativeExpr const* args);
Value* native_instance(NativeExpr table, int size, NativeExpr const* args);
Value* native_pattern(NativeExpr base, NativeExpr cls, NativeExpr const* args);
int native_true(Value* value);
void native_locals(int size);
void native_check_statement(Value* value);
void native_check_roots(void);
/* Small, allocation-free scalar paths visible to the C optimizer.
 * The external runtime functions above remain available to previously
 * generated programs. Slow paths preserve diagnostics, boxed identity
 * and the exact primitive/method guards; no moving pointers are cached. */
extern Value* native_integer_class;
extern Value* native_real_class;
extern Value* native_true_object;
extern Value* native_false_object;
extern Value* native_integer_table[20];

/* A present value in the prefix common to every heap layout needs no
 * shadow lookup. The final three slots may be private trailer data;
 * NIL (including a deferred scalar) and those slots use the checked path. */
static inline Value* native_fast_offset(Value* base, int slot, char* symbol)
{
    if (base && slot >= 0 && slot <= (base->size >> 2) - 3 && base->data[slot])
        return base->data[slot];
    return native_offset(base, slot, symbol);
}
static inline NativeNumber native_fast_boxed(Value* v)
{
    NativeNumber n;
    n.kind = NATIVE_BOXED; n.u.box = v;
    return n;
}
static inline NativeNumber native_fast_int(LedaInt i)
{
    if ((LedaUInt)i < 20 && native_integer_table[i])
        return native_fast_boxed(native_integer_table[i]);
    NativeNumber n;
    n.kind = NATIVE_INTEGER; n.u.i = i;
    return n;
}
static inline NativeNumber native_fast_real(LedaReal r)
{
    volatile LedaReal rounded = r;
    NativeNumber n;
    n.kind = NATIVE_REAL; n.u.r = rounded;
    return n;
}
static inline NativeNumber native_fast_real_bits(LedaUInt bits)
{
    LedaReal r;
    memcpy(&r, &bits, sizeof(r));
    return native_fast_real(r);
}
static inline LedaInt native_fast_wrap(LedaUInt bits)
{
    LedaInt i;
    memcpy(&i, &bits, sizeof(i));
    return i;
}
static inline Value* native_fast_box(NativeNumber n)
{
    return n.kind == NATIVE_BOXED ? n.u.box : native_box_number(n);
}
static inline LedaInt native_fast_as_int(NativeNumber n)
{
    return n.kind == NATIVE_INTEGER ? n.u.i : native_number_as_int(n);
}
static inline LedaReal native_fast_as_real(NativeNumber n)
{
    return n.kind == NATIVE_REAL ? n.u.r : native_number_as_real(n);
}
static inline void native_fast_push(NativeNumber n)
{
    if (n.kind == NATIVE_BOXED) native_number_push(n);
}
static inline void native_fast_pop(NativeNumber* n)
{
    if (n->kind == NATIVE_BOXED) native_number_pop(n);
}
static inline int native_fast_method(NativeNumber n, NativeNumberKind kind,
                                     int slot, const NativeCode* expected)
{
    Value* cls = n.kind == NATIVE_INTEGER ? native_integer_class :
                 n.kind == NATIVE_REAL ? native_real_class :
                 n.u.box ? n.u.box->data[0] : NULL;
    Value* canonical = kind == NATIVE_INTEGER ? native_integer_class : native_real_class;
    return cls && cls == canonical && cls->data[slot] == (Value*)expected;
}
static inline NativeNumber native_fast_bool(int b)
{
    return native_fast_boxed(b ? native_true_object : native_false_object);
}
static inline int native_fast_true(Value* v)
{
    return v == native_true_object;
}
static inline NativeNumber native_fast_local_load(int index, int slot)
{
    NativeNumber n = native_local_values[index];
    if (n.kind == NATIVE_BOXED) n.u.box = currentContext->data[3]->data[slot];
    return n;
}
static inline Value* native_fast_local_store(int index, int slot, NativeNumber n)
{
    currentContext->data[3]->data[slot] = n.kind == NATIVE_BOXED ? n.u.box : NULL;
    if (n.kind == NATIVE_BOXED) n.u.box = NULL;
    native_local_values[index] = n;
    return NULL;
}
static inline NativeNumber native_fast_param_load(int index)
{
    NativeNumber n = native_param_values[index];
    if (n.kind == NATIVE_BOXED) n.u.box = currentContext->data[index + 4];
    return n;
}
#endif
