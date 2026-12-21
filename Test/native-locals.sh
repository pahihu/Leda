#!/bin/sh
# Check promotion in the test functions themselves, not just in std.led.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-locals.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
"$@" -m 1000 -C "$dir/program.c" native-locals.led
# Each function's first label records its declaration line.
check() {
    line=$(awk -v name="$1" '$1=="function" && $2 ~ ("^" name "\\(") {print NR; exit}' native-locals.led)
    awk -v line="$line" -v expected="$2" '
        /^static Value\* f[0-9]+\(void\) \{/ || /^static NativeNumber nf[0-9]+\(NativeNumber\* params\) \{/ {count=0}
        /NativeNumber locals\[/ {count=$0; sub(/^.*\[/,"",count); sub(/\].*$/,"",count)}
        $0 == ("L0: fileName = \"native-locals.led\"; linenumber = " line ";") {
            if (count != expected) exit 1
            found=1
        }
        END {if (!found) exit 1}
    ' "$dir/program.c" || { echo "unexpected local promotion in $1" >&2; exit 1; }
}
check calc 3
check identity 3
check references 1
check captured 0
check lazy 0
check recurse 1
check tailLoop 1
check tailCaller 1
check boxedAcrossGC 2
check forSum 3
grep -Fq 'native_fast_local_load(' "$dir/program.c"
grep -Fq 'native_fast_local_store(' "$dir/program.c"
grep -Fq 'native_local_box(' "$dir/program.c"
echo "Native private numeric locals and escape analysis: PASS"
