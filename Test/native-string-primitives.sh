#!/bin/sh
# Runner and executable follow the usual Test/Makefile command convention.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-native-strings.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
"$@" > "$dir/output"
grep -q 'Native string primitives and stable interned text: PASS' "$dir/output"
for spec in 'zero:cannot convert NUL character to string' \
    'compare-left:undefined value used.*string compare left' \
    'compare-right:undefined value used.*string compare right' \
    'concat-left:undefined value used.*string concat left' \
    'concat-right:undefined value used.*string concat right' \
    'print:undefined value used.*string print' \
    'input:NUL byte in input'; do
    mode=${spec%%:*}; diagnostic=${spec#*:}
    printf 'a\000b\n' > "$dir/input"
    if "$@" "$mode" < "$dir/input" > "$dir/output" 2>&1; then
        echo "unexpected success: $mode" >&2; exit 1
    fi
    grep -q "$diagnostic" "$dir/output" || { cat "$dir/output" >&2; exit 1; }
done
