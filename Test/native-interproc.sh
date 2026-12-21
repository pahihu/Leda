#!/bin/sh
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-interproc.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
"$@" -m 1000 -C "$dir/program.c" native-interproc.led
grep -Eq 'native_direct_stack_number_call\(e[0-9]+\(\),nf[0-9]+,1,\(NativeNumberExpr const\[\]\)\{n[0-9]+,NULL\}' "$dir/program.c"
grep -Eq 'native_direct_number_tail\(e[0-9]+\(\),nf[0-9]+,2,\(NativeNumberExpr const\[\]\)\{a[0-9]+,a[0-9]+,NULL\}' "$dir/program.c"
grep -Eq 'native_direct_stack_number_call\(e[0-9]+\(\),nf[0-9]+,2,\(NativeNumberExpr const\[\]\)\{b[0-9]+,a[0-9]+,NULL\}' "$dir/program.c"
grep -Eq 'native_method_number_call\(.*&c[0-9]+,nf[0-9]+,2,.*\{b[0-9]+,n[0-9]+,NULL\}' "$dir/program.c"
grep -Eq 'native_method_number_tail\(.*&c[0-9]+,nf[0-9]+,2,.*\{b[0-9]+,n[0-9]+,NULL\},0\)' "$dir/program.c"
grep -Eq 'native_method_number_tail\(.*&c[0-9]+,nf[0-9]+,1,.*\{n[0-9]+,NULL\},1\)' "$dir/program.c"
grep -Eq 'native_method_number_call\(.*&c[0-9]+,nf[0-9]+,0,' "$dir/program.c"
grep -Eq 'Value\* result = native_direct_number_tail\(' "$dir/program.c"
grep -Eq 'NativeNumber result = native_fast_boxed\(native_call\(.*,[[:space:]]*1\)\);' "$dir/program.c"
grep -Eq 'NativeNumber b[0-9]+\(void\) \{ return native_fast_boxed\(e[0-9]+\(\)\);' "$dir/program.c"
echo "Interprocedural numeric calls, tail transfers and boxed boundaries: PASS"
