#!/bin/sh
# Validate source-level literal boundaries with either backend.
set -eu
width=$1
shift
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-literals.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
case "$width" in
    4) max=0xffffffff; octmax=037777777777; over=0x100000000; octover=040000000000 ;;
    8) max=0xffffffffffffffff; octmax=01777777777777777777777; over=0x10000000000000000; octover=02000000000000000000000 ;;
    *) echo "unexpected Leda word width: $width" >&2; exit 1 ;;
esac
write() { printf 'include "std.led";\n%s\n' "$1" > "$dir/main.led"; }
check() {
    diagnostic=$1; program=$2; shift 2
    write "$program"
    if "$@" --clp "$dir/main.led" > "$dir/output" 2>&1; then
        echo "unexpected success: $program" >&2; exit 1
    fi
    grep -q "$diagnostic" "$dir/output" || { cat "$dir/output" >&2; exit 1; }
}
write "begin print($max); print(\" \" + $octmax + \"\\n\"); end;"
"$@" --clp "$dir/main.led" > "$dir/output"
grep -qx -- '-1 -1' "$dir/output"
check 'integer literal out of range' "begin print($over); end;" "$@"
check 'integer literal out of range' "begin print($octover); end;" "$@"
check 'invalid integer literal' 'begin print(0x); end;' "$@"
check 'invalid integer literal' 'begin print(0xG); end;' "$@"
check 'invalid integer literal' 'begin print(0x1z); end;' "$@"
check 'invalid integer literal' 'begin print(089); end;' "$@"
check 'empty character literal' "begin print(''); end;" "$@"
check 'character literal must contain exactly one byte' "begin print('ab'); end;" "$@"
check 'unterminated character literal' "begin print('a); end;" "$@"
check 'unterminated literal string' 'begin print("no end); end;' "$@"
check 'unknown literal escape' 'begin print("\q"); end;' "$@"
check 'hex escape requires a digit' 'begin print("\x"); end;' "$@"
check 'octal escape out of byte range' 'begin print("\400"); end;' "$@"
check 'NUL byte in string literal' 'begin print("a\0b"); end;' "$@"
check 'NUL byte in string literal' 'begin print("a\000b"); end;' "$@"
check 'NUL byte in string literal' 'begin print("a\x00b"); end;' "$@"
check 'NUL byte in string literal' 'begin print("\x0"); end;' "$@"
check 'NUL byte in string literal' 'begin print("end\0"); end;' "$@"
# The lexer also rejects a literal raw NUL byte before C-string interning.
printf 'include "std.led";\nbegin print("a\000b"); end;\n' > "$dir/main.led"
for mode in '' --clp; do
    if "$@" $mode "$dir/main.led" > "$dir/output" 2>&1; then
        echo "unexpected success: raw NUL in string literal" >&2; exit 1
    fi
    grep -q 'NUL byte in string literal' "$dir/output" || { cat "$dir/output" >&2; exit 1; }
done
check 'assignment types are not conformable' "var i:integer; begin i:='a'; end;" "$@"
check 'assignment types are not conformable' "var s:string; begin s:='a'; end;" "$@"
check 'assignment types are not conformable' 'var c:character; begin c:=65; end;' "$@"
check 'assignment types are not conformable' 'var c:character; begin c:="a"; end;' "$@"
check 'character values must be created with literals' 'begin print(character()); end;' "$@"
check 'cannot extend the predefined character class' 'type X:=class of character end; begin ; end;' "$@"
# The limit applies to decoded bytes, not source spelling.
long=; n=0
while [ "$n" -lt 255 ]; do long="${long}\\x41"; n=$((n + 1)); done
write "begin print(\"$long\".length()); print(\"\\n\"); end;"
"$@" --clp "$dir/main.led" > "$dir/output"
grep -qx '255' "$dir/output"
check 'literal string too long' "begin print(\"${long}A\"); end;" "$@"
# Legacy decimal and unknown-escape behavior stays unchanged.
write 'begin print(052); print(" \q\f\r\n"); end;'
"$@" "$dir/main.led" > "$dir/output"
grep -qx '52 qfr' "$dir/output"

# Legacy globals may shadow the predefined character class without changing
# its type identity or slot. Check both kinds of declaration and duplicates.
legacy() {
    expected=$1; program=$2; shift 2
    write "$program"
    "$@" "$dir/main.led" > "$dir/output"
    grep -qx "$expected" "$dir/output" || { cat "$dir/output" >&2; exit 1; }
}
legacy 'variable 42' 'var character:integer; begin character:=42; print("variable "+character+"\n"); end;' "$@"
legacy 'class 17 19' 'class character; var code:integer; function get()->integer; begin return code; end; end; class derived of character; end; var c:character; d:derived; begin c:=character(17); d:=derived(19); print("class "+c.get()+" "+d.get()+"\n"); end;' "$@"
legacy 'alias 12' 'type character:integer; var n:character; begin n:=12; print("alias "+n+"\n"); end;' "$@"
legacy 'parameter 8' 'function f(character:integer)->integer; begin return character; end; begin print("parameter "+f(8)+"\n"); end;' "$@"
legacy 'legacy a0b' 'begin print("legacy a\0b\n"); end;' "$@"
# A declaration before std.led must not accidentally intercept the library's
# own class definition or internal references.
printf 'var character:integer;\ninclude "std.led";\nbegin character:=23; print("before "+character+"\\n"); end;\n' > "$dir/main.led"
"$@" "$dir/main.led" > "$dir/output"
grep -qx 'before 23' "$dir/output"
write 'var character:integer; character:integer; begin ; end;'
if "$@" "$dir/main.led" > "$dir/output" 2>&1; then
    echo "unexpected duplicate legacy character declaration" >&2; exit 1
fi
grep -q 'name must be unique within context: character' "$dir/output"
write 'class character; end; class character; end; begin ; end;'
if "$@" "$dir/main.led" > "$dir/output" 2>&1; then
    echo "unexpected duplicate legacy character class" >&2; exit 1
fi
grep -q 'class character multiply defined' "$dir/output"
check 'name must be unique within context: character' 'var character:integer; begin ; end;' "$@"
check 'class character multiply defined' 'class character; end; begin ; end;' "$@"
