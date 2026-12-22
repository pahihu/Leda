#!/bin/sh
# Array and shared-member runtime errors on both execution backends.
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
check 'undefined value used' 'type A:=class shared x:integer; end; var a:A; begin A.x:=1; print(a.x); end;' "$@"
check 'undefined value used' 'type A:=class shared x:integer; end; var a:A; begin a:=A(); print(a.x+1); end;' "$@"
check 'array subscript out of range' 'function f:(T)(a:array[-1..1] of T)->T; begin return a[2]; end; var a:array[-1..1] of integer; begin print(f(a)); end;' "$@"
check 'undefined value used' 'type G:=class:(T) a:array[1] of T; end; var g:G:(integer); begin g:=G:(integer)(); g.a:=NIL; g.a[1]:=1; end;' "$@"
