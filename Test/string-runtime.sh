#!/bin/sh
# Runtime string errors and growth must match in both execution backends.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-strings.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
write() { printf 'include "std.led";\n%s\n' "$1" > "$dir/main.led"; }
check() {
    diagnostic=$1; mode=$2; program=$3; shift 3
    write "$program"
    if "$@" $mode "$dir/main.led" < "$dir/input" > "$dir/output" 2>&1; then
        echo "unexpected success: $program" >&2; exit 1
    fi
    grep -q "$diagnostic" "$dir/output" || { cat "$dir/output" >&2; exit 1; }
}
: > "$dir/input"
check 'cannot convert NUL character to string' --clp "begin print('\\0'.asString()); end;" "$@"
check 'cannot convert NUL character to string' --clp "begin print(\"ab\" + '\\0'); end;" "$@"
check 'cannot convert NUL character to string' --clp "begin print('\\0'); end;" "$@"
for mode in '' --clp; do
    check 'undefined value used.*string compare right' "$mode" 'var s:string; begin if "ab" = s then print("bad"); end;' "$@"
    check 'undefined value used.*string compare left' "$mode" 'begin print(cfunction Leda_string_compare(NIL,"ab")->integer); end;' "$@"
    check 'undefined value used.*string compare right' "$mode" 'begin print(cfunction Leda_string_compare("ab",NIL)->integer); end;' "$@"
    check 'undefined value used.*string concat left' "$mode" 'begin print(cfunction Leda_string_concat(NIL,"ab")->string); end;' "$@"
    check 'undefined value used.*string concat right' "$mode" 'begin print(cfunction Leda_string_concat("ab",NIL)->string); end;' "$@"
    check 'undefined value used.*string print' "$mode" 'begin cfunction Leda_string_print(NIL); end;' "$@"
done

printf 'a\000b\n' > "$dir/input"
for mode in '' --clp; do
    check 'NUL byte in input' "$mode" 'var s:string; begin if readLine(s) then print(s); end;' "$@"
done

# Zero is still a valid character and ordinary print(NIL) is intentional.
write "begin print('\\0'.asInteger()); print(\" \" + '\\1'.pred().asInteger()+\"\\n\"); print(NIL); print(\"\\n\"); end;"
"$@" --clp "$dir/main.led" > "$dir/output"
grep -qx '0 0' "$dir/output"
grep -qx '(undefined)' "$dir/output"

# Preserve the old 255-byte chunk limit, newline, blank lines, and the final
# partial line. In particular, EOF must not be confused with a NUL byte.
printf '%0255d\n\nend' 0 > "$dir/input"
write 'var s:string; begin while readLine(s) do print("chunk "+s.length()+"\n"); end;'
"$@" "$dir/main.led" < "$dir/input" > "$dir/output"
cat > "$dir/expected" <<'REF'
parse ok, starting execution
chunk 255
chunk 1
chunk 1
chunk 3

execution ended normally
REF
diff --ignore-space-change "$dir/expected" "$dir/output"

# Exercise thousands of distinct integer/real conversions and input lines,
# checking retained string values after the table grows and GC runs.
awk 'BEGIN { for (i=1; i<=1500; ++i) print "line " i }' > "$dir/input"
write 'var i,n:integer; s,r,first,last:string;
begin
    first:=1.asString();
    for i:=1 to 2500 do begin
        s:=i.asString();
        r:=(i.asReal()+0.25).asString();
    end;
    print("converted "+first+" "+s+" "+r+"\n");
    n:=0;
    while readLine(s) do begin
        n:=n+1;
        if s = "line "+n+"\n" then last:=s else print("bad input\n");
    end;
    print("read "+n+" "+last);
end;'
cat > "$dir/expected" <<'REF'
parse ok, starting execution
converted 1 2500 2500.25
read 1500 line 1500

execution ended normally
REF
"$@" -m 1000 "$dir/main.led" < "$dir/input" > "$dir/output"
diff --ignore-space-change "$dir/expected" "$dir/output"
LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 "$@" -m 1000 "$dir/main.led" < "$dir/input" > "$dir/output" 2>&1
grep -q '^finished gc$' "$dir/output"
grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$)' "$dir/output" > "$dir/result"
grep -Ev '^$' "$dir/expected" > "$dir/expected-result"
diff --ignore-space-change "$dir/expected-result" "$dir/result"
