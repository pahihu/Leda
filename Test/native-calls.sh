#!/bin/sh
# Check the actual generated entries and calls, not merely their results.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-calls.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
"$@" -m 1000 -C "$dir/program.c" native-calls.led
check() {
    line=$(awk -v name="$1" '$1=="function" && $2 ~ ("^" name "\\(") {print NR; exit}' native-calls.led)
    awk -v line="$line" -v expected="$2" '
        /^static Value\* f[0-9]+\(void\) \{/ {numeric=0}
        /^static NativeNumber nf[0-9]+\(NativeNumber\* params\) \{/ {numeric=1}
        $0 == ("L0: fileName = \"native-calls.led\"; linenumber = " line ";") {
            if (numeric != expected) exit 1
            found=1
        }
        END {if (!found) exit 1}
    ' "$dir/program.c" || { echo "unexpected numeric entry for $1" >&2; exit 1; }
}
for f in add scale mixed pass tick expose aliasLocal recurse tail hold; do check "$f" 1; done
for f in byref lazy captured; do check "$f" 0; done
grep -Eq 'native_direct_stack_number_call\(e[0-9]+\(\),nf[0-9]+,2,' "$dir/program.c"
grep -Fq 'native_fast_param_load(' "$dir/program.c"
grep -Fq 'native_param_box(' "$dir/program.c"
grep -Eq 'NativeNumber result = n[0-9]+\(\);' "$dir/program.c"
grep -Eq 'NativeNumber result = native_fast_boxed\(native_direct_number_tail\(.*\{n[0-9]+,NULL\}\)\);' "$dir/program.c"
echo "Native numeric calling convention and boxed fallback: PASS"
