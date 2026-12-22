#!/bin/sh
# Runtime errors must occur in both the interpreter and generated C.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-array.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
check() {
    diagnostic=$1
    program=$2
    shift 2
    printf 'include "std.led";\n%s\n' "$program" > "$dir/error.led"
    if "$@" --clp "$dir/error.led" > "$dir/output" 2>&1; then
        echo "unexpected success: $program" >&2
        exit 1
    fi
    grep -q "$diagnostic" "$dir/output" || { cat "$dir/output" >&2; exit 1; }
}
check 'array subscript out of range' 'var a:array[-2..2] of integer; begin a[-3]:=1; end;' "$@"
check 'array subscript out of range' 'var a:array[1] of integer; begin print(a[2]); end;' "$@"
check 'array subscript out of range' 'var a:array[1] of integer; function f(var x:integer); begin x:=1; end; begin f(a[-2147483648]); end;' "$@"
check 'array subscript out of range' 'var a:array[1..3] of integer; begin if a[2147483647] <- 9 then ; end;' "$@"
check 'undefined value used' 'var a:array[1] of integer; i:integer; begin a[i]:=1; end;' "$@"
check 'undefined value used' 'var a:array[1] of integer; begin a:=NIL; a[1]:=1; end;' "$@"
