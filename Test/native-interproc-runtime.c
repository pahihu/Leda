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
/* A receiver with a compatible numeric override must not evaluate the
 * boxed callback. An incompatible signature must use it exactly once.
 * Exercise both direct and trampoline transfers with forced GC. */
static int boxed_calls, numeric_calls;
static Value* receiver(void) { return globalContext->data[9]; }
static Value* table(void) { return globalContext->data[5]; }
static Value* boxed_arg(void) { ++boxed_calls; return native_int(1001); }
static NativeNumber numeric_arg(void) { ++numeric_calls; gcollect(0); return payload(); }
static Value* boxed_override(void) { return currentContext->data[4]; }
static NativeNumber numeric_override(NativeNumber* p) { return p[0]; }
static const NativeCode expected = {boxed_override,identity,"1"};
static const NativeCode override = {boxed_override,numeric_override,"1",1};
static const NativeCode mismatch = {boxed_override,numeric_override,"0"};
static Value* virtual_tail(void)
{
    return native_method_number_tail(receiver(),5,&expected,identity,1,
        (NativeExpr const[]){boxed_arg,NULL},
        (NativeNumberExpr const[]){numeric_arg,NULL},1);
}
static const NativeCode virtual_tail_code = {virtual_tail};
/* A heap child may outlive its stack caller. Its private dynamic link
 * must not retain a stack address, even when the child is explicitly saved. */
static Value* escape_child(void)
{
    globalContext->data[10] = currentContext;
    gcollect(0);
    return currentContext->data[4];
}
static const NativeCode child_code = {escape_child};
static NativeNumber stack_body(NativeNumber* p)
{
    (void)p;
#if defined(__GNUC__) || defined(__clang__)
    CHECK(gcStackFrames && gcStackFrames->object == currentContext);
#endif
    gcollect(0);
    CHECK(currentContext->data[4] == globalContext->data[8]);
    Value* v = native_direct_call(context(), &child_code, 1,
                                  (NativeExpr const[]){boxed_arg,NULL},0);
    CHECK(native_number_as_int(native_fast_boxed(v)) == 1001);
    CHECK(currentContext->data[4] == globalContext->data[8]);
    CHECK(globalContext->data[10]->data[2] == globalContext);
    return native_fast_boxed(currentContext->data[4]);
}
static NativeNumber collect_payload(void)
{
    gcollect(0);
    return payload();
}
static NativeNumber test_number(void)
{
    globalContext->data[8] = native_int(1001);
    int top = rootTop;
    NativeNumber n = native_direct_stack_number_call(context(), first, 1,
        (NativeNumberExpr const[]){payload,NULL});
    CHECK(failed == 1 && remaining == 0 && n.kind == NATIVE_INTEGER && n.u.i == INTPTR_MIN);
    CHECK(rootTop == top && currentContext == globalContext);
    Value* v = native_direct_call(context(), &bridge_code, 0, (NativeExpr const[]){NULL}, 0);
    CHECK(v == globalContext->data[8] && rootTop == top);
    globalContext->data[9] = native_instance(table, 1, (NativeExpr const[]){NULL});
    native_method(5,5,&override);
    n = native_method_number_call(receiver(),5,&expected,identity,1,
        (NativeExpr const[]){boxed_arg,NULL}, (NativeNumberExpr const[]){numeric_arg,NULL});
    CHECK(n.kind == NATIVE_INTEGER && n.u.i == INTPTR_MIN);
    v = native_direct_call(context(), &virtual_tail_code, 0, (NativeExpr const[]){NULL}, 0);
    CHECK(native_number_as_int(native_fast_boxed(v)) == INTPTR_MIN);
    CHECK(numeric_calls == 2 && boxed_calls == 0);
    native_method(5,5,&mismatch);
    n = native_method_number_call(receiver(),5,&expected,identity,1,
        (NativeExpr const[]){boxed_arg,NULL}, (NativeNumberExpr const[]){numeric_arg,NULL});
    CHECK(n.kind == NATIVE_BOXED && native_number_as_int(n) == 1001);
    v = native_direct_call(context(), &virtual_tail_code, 0, (NativeExpr const[]){NULL}, 0);
    CHECK(native_number_as_int(native_fast_boxed(v)) == 1001);
    CHECK(numeric_calls == 2 && boxed_calls == 2);
    CHECK(rootTop == top && currentContext == globalContext);
    n = native_direct_stack_number_call(context(), stack_body, 2,
        (NativeNumberExpr const[]){boxed,collect_payload,NULL});
    CHECK(n.kind == NATIVE_BOXED && n.u.box == globalContext->data[8]);
    CHECK(!gcStackFrames && currentContext == globalContext);
    gcollect(0);
    CHECK(globalContext->data[10]->data[2] == globalContext);
    CHECK(rootTop == top);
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
