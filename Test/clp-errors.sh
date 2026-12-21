#!/bin/sh
# Compile-time diagnostics in the shared frontend (both backends).
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-clp.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
check() {
    diagnostic=$1
    program=$2
    mode=$3
    shift 3
    printf 'include "std.led";\n%s\n' "$program" > "$dir/error.led"
    if "$@" $mode "$dir/error.led" > "$dir/output" 2>&1; then
        echo "unexpected success: $program" >&2
        exit 1
    fi
    grep -q "$diagnostic" "$dir/output" || { cat "$dir/output" >&2; exit 1; }
}
check 'require --clp' 'var x : integer; begin x <- 1; end;' '' "$@"
check 'Non conformable types' 'var x : integer; begin x <- "bad"; end;' '--clp' "$@"
check 'cannot assign to a constant' 'const x := 1; begin x <- 2; end;' '--clp' "$@"
check 'CLP goal must be Boolean or relation' 'begin if 1 then ; end;' '--clp' "$@"
check 'cannot override a deterministic Boolean method' 'class Broken of integer; function between(low, high : integer)->relation; begin return true; end; end; begin end;' '--clp' "$@"
check 'type := requires --clp' 'type Alias := integer; begin end;' '' "$@"
check 'for limit type does not match loop variable' 'var x : integer; begin for x := 1 downto "bad" do ; end;' '--clp' "$@"
