/* Direct runtime verification of transfer buffers, mixed arguments and
 * the ordinary boxed trampoline. The Leda-level tests prove semantics;
 * these checks also prove that a large scalar survives without boxing. */
#include "native_runtime.h"
#include <stdio.h>
static int failed = 1, remaining = 12000;
#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "numeric transfer check failed at line %d\n", __LINE__); \
    return native_number_boxed(NULL); \
} } while (0)
static Value* context(void) { return globalContext; }
static NativeNumber first(NativeNumber*);
static NativeNumber second(NativeNumber*);
static NativeNumber payload(void) { return native_number_int(INTPTR_MIN); }
static NativeNumber boxed(void) { return native_number_boxed(globalContext->data[8]); }
static NativeNumber load(void) { return native_param_load(0); }
static NativeNumber identity(NativeNumber* p)
{
    return p[0].kind == NATIVE_BOXED ?
        native_number_boxed(currentContext->data[4]) : p[0];
}
/* Nested numeric calls during argument evaluation may neither overwrite
 * the outer active buffer nor leave their pending state in its dispatcher. */
static NativeNumber nested(void)
{
    NativeNumber n = native_direct_number_call(context(), identity, 1,
        (NativeNumberExpr const[]){load,NULL});
    return n;
}
static NativeNumber first(NativeNumber* p)
{
    NativeNumber* saved = native_param_values;
    native_param_values = p;
    NativeNumber n = native_param_load(0);
    if (n.kind != NATIVE_INTEGER || n.u.i != INTPTR_MIN) failed = 2;
    if (--remaining > 0) native_direct_number_tail(context(), second, 3,
        (NativeNumberExpr const[]){nested,boxed,load,NULL});
    native_param_values = saved;
    return n;
}
static NativeNumber second(NativeNumber* p)
{
    NativeNumber* saved = native_param_values;
    native_param_values = p;
    NativeNumber n = native_param_load(0);
    NativeNumber a = native_param_load(1), b = native_param_load(2);
    if (n.kind != NATIVE_INTEGER || b.kind != NATIVE_INTEGER ||
        n.u.i != INTPTR_MIN || b.u.i != INTPTR_MIN ||
        a.kind != NATIVE_BOXED || a.u.box != globalContext->data[8]) failed = 2;
    if (--remaining > 0) {
        if (remaining % 3 == 0) native_direct_number_tail(context(), second, 3,
            (NativeNumberExpr const[]){nested,boxed,load,NULL});
        else native_direct_number_tail(context(), first, 1,
            (NativeNumberExpr const[]){nested,NULL});
    }
    native_param_values = saved;
    return n;
}
static Value* bridge(void)
{
    return native_direct_number_tail(context(), identity, 1,
        (NativeNumberExpr const[]){boxed,NULL});
}
static const NativeCode bridge_code = {bridge};
static NativeNumber test_number(void)
{
    globalContext->data[8] = native_int(1001);
    int top = rootTop;
    NativeNumber n = native_direct_number_call(context(), first, 1,
        (NativeNumberExpr const[]){payload,NULL});
    CHECK(failed == 1 && remaining == 0 && n.kind == NATIVE_INTEGER && n.u.i == INTPTR_MIN);
    CHECK(rootTop == top && currentContext == globalContext);
    Value* v = native_direct_call(context(), &bridge_code, 0, (NativeExpr const[]){NULL}, 0);
    CHECK(v == globalContext->data[8] && rootTop == top);
    failed = 0;
    puts("Native tail-transfer runtime payloads, roots and mixed arguments: PASS");
    return native_number_boxed(NULL);
}
static Value* test(void) { return native_box_number(test_number()); }
static const NativeCode entry = {test};
int main(void)
{
    native_init(512, 512, 12);
    for (int i = 1; i <= 5; ++i) native_class(i, 5);
    native_builtins(1,2,3,4,5,6,7);
    native_start(&entry);
    return failed;
}
