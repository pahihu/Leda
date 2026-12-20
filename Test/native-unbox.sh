#!/bin/sh
# Check the generated code, not just its output: arithmetic must have a
# scalar path, with a guarded boxed fallback for dynamic dispatch.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-unbox.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
"$@" -m 1000 -C "$dir/program.c" native-unbox.led
grep -Fq 'native_number_method(a,NATIVE_INTEGER,' "$dir/program.c"
grep -Fq 'native_number_method(a,NATIVE_REAL,' "$dir/program.c"
grep -Fq 'native_number_int(native_wrap_integer((LedaUInt)x + (LedaUInt)y))' "$dir/program.c"
grep -Fq 'native_number_real(x * y)' "$dir/program.c"
grep -Eq 'NativeNumber b = n[0-9]+\(\);' "$dir/program.c"
echo "Native numeric expression unboxing: PASS"
