#!/bin/sh
# Verify numeric range diagnostics (both interpreter and generated C).
set -eu
width=$1
shift
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-numeric.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
case "$width" in
    4) too_big=4294967296; real_limit=2147483648.0; real_below=-2147483904.0 ;;
    8) too_big=18446744073709551616; real_limit=9223372036854775808.0; real_below=-9223372036854777856.0 ;;
    *) echo "unexpected Leda word width: $width" >&2; exit 1 ;;
esac
# Preserve command arguments without eval.
check() {
    diagnostic=$1
    expression=$2
    shift 2
    printf 'include "std.led";\nbegin\n%s;\nend;\n' "$expression" > "$dir/error.led"
    if "$@" "$dir/error.led" > "$dir/output" 2>&1; then
        echo "unexpected success: $expression" >&2
        exit 1
    fi
    grep -q "$diagnostic" "$dir/output" || { cat "$dir/output" >&2; exit 1; }
}
check 'integer literal out of range' "print($too_big)" "$@"
real_overflow="1$(printf '%0400d' 0).0"
check 'real literal out of range' "print($real_overflow)" "$@"
check 'integer division by zero' 'print(1 / 0)' "$@"
check 'real to integer conversion out of range' "print(($real_limit).asInteger())" "$@"
check 'object size out of range' 'print(cfunction Leda_object_allocate(-1)->object)' "$@"
# The native backing's private trailer must not enlarge the primitive's
# logical index range. Check both read and write.
check 'object subscript out of range' 'print(cfunction Leda_object_at([100, 200].data, 3)->integer)' "$@"
check 'object subscript out of range' 'cfunction Leda_object_atPut([100, 200].data, 4, 300)' "$@"

# An eligible numeric instance still has its original logical index range.
for access in 'print(cfunction Leda_object_at(x,4)->integer)' 'cfunction Leda_object_atPut(x,5,300)'; do
    printf 'include "std.led";\nclass Field; var n : integer; end;\nvar x : Field;\nbegin\nx := Field(100+1);\n%s;\nend;\n' "$access" > "$dir/error.led"
    if "$@" "$dir/error.led" > "$dir/output" 2>&1; then
        echo "unexpected success: $access" >&2; exit 1
    fi
    grep -q 'object subscript out of range' "$dir/output" || { cat "$dir/output" >&2; exit 1; }
done

check 'real to integer conversion out of range' "print(($real_below).asInteger())" "$@"
if [ "$width" = 8 ]; then
    check 'object size out of range' 'print(cfunction Leda_object_allocate(4294967296)->object)' "$@"
    check 'object subscript out of range' 'print(cfunction Leda_object_at(cfunction Leda_object_allocate(1)->object, 4294967296)->integer)' "$@"
    check 'substring out of range' 'print(cfunction Leda_string_substring("a", 4294967296, 1)->string)' "$@"
fi
