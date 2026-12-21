#!/bin/sh
# Check the actual numeric backing allocation, guarded stores and
# arithmetic-only reads in generated C.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-arrays.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
"$@" -m 1000 -C "$dir/program.c" native-arrays.led
grep -Eq 'native_vector_allocate\(e[0-9]+,\(NativeNumberExpr const\[\]\)\{a[0-9]+,' "$dir/program.c"
grep -Eq 'native_vector_allocate\(e[0-9]+,\(NativeNumberExpr const\[\]\)\{NULL\}' "$dir/program.c"
grep -Eq 'native_vector_put_number\(e[0-9]+,n[0-9]+,n[0-9]+\)' "$dir/program.c"
grep -Eq 'native_method_number_call\(e[0-9]+\(\),[0-9]+,&c[0-9]+,nf[0-9]+,2,' "$dir/program.c"
grep -Eq 'native_method_peek_call\(.*NATIVE_INTEGER,[0-9]+,&c[0-9]+\)' "$dir/program.c"
grep -Eq 'native_method_peek_call\(.*NATIVE_REAL,[0-9]+,&c[0-9]+\)' "$dir/program.c"
grep -Eq 'native_method_peek_call\(.*NATIVE_BOXED,0,NULL\)' "$dir/program.c"
grep -Eq 'native_vector_peek\(e[0-9]+,e[0-9]+,NATIVE_INTEGER,' "$dir/program.c"
grep -Eq 'native_vector_get_number\(e[0-9]+,n[0-9]+\)' "$dir/program.c"
grep -Eq 'native_vector_peek_number\(e[0-9]+,n[0-9]+,kind,slot,expected\)' "$dir/program.c"
grep -Fq 'native_special(16,' "$dir/program.c"
grep -Eq 'native_array_bounds\(currentContext->data\[1\],native_fast_param_load\(1\),&bounds_plan,e[0-9]+\)' "$dir/program.c"
grep -Eq 'native_array_bounds\(currentContext->data\[1\],native_fast_boxed\(currentContext->data\[4\]\),&bounds_plan,e[0-9]+\)' "$dir/program.c"
echo "Native numeric array backing, guarded stores and reads: PASS"
