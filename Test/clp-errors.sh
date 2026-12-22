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
check 'name must be unique' 'type E := (a,a); begin end;' '--clp' "$@"
check 'name must be unique' 'type E := (a,b); F := (a,c); begin end;' '--clp' "$@"
check 'assignment types are not conformable' 'type E := (a,b); F := (c,d); var x:E; begin x := c; end;' '--clp' "$@"
check 'enumerated values cannot be constructed' 'type E := (a,b); var x:E; begin x := E(); end;' '--clp' "$@"
check 'cannot assign to a constant' 'type E := (a,b); begin a := b; end;' '--clp' "$@"
check 'method declared but not defined' 'type A := class shared m:method(); end; begin ; end;' '--clp' "$@"
check 'method definition does not match declaration' 'type A := class shared m:method(integer); end; method A.m(x:real); begin end; begin end;' '--clp' "$@"
check 'method not declared here or already defined' 'type A := class end; method A.m(); begin end; begin end;' '--clp' "$@"
check 'method not declared here or already defined' 'type A := class shared m:method(); end; method A.m(); begin end; method A.m(); begin end; begin end;' '--clp' "$@"
check 'cannot find match for binary operator equals' 'type E := (a,b); F := (c,d); begin if a = c then ; end;' '--clp' "$@"
check 'cannot extend an enumerated type' 'type E := (a,b); F := class of E end; begin ; end;' '--clp' "$@"
check 'wrong number of revised constructor arguments' 'type A := class x,y:integer; end; var a:A; begin a:=A(1); end;' '--clp' "$@"
check 'revised constructor argument type mismatch' 'type A := class x:integer; end; var a:A; begin a:=A("x"); end;' '--clp' "$@"
check 'fixed array declaration requires --clp' 'var a:array[2] of integer; begin ; end;' '' "$@"
check 'invalid array size' 'var a:array[0] of integer; begin ; end;' '--clp' "$@"
check 'invalid array bounds' 'var a:array[3..2] of integer; begin ; end;' '--clp' "$@"
check 'array bounds too large' 'var a:array[-2147483648..2147483647] of integer; begin ; end;' '--clp' "$@"
check 'array bound must be a nonnegative literal integer constant' 'const N := "bad"; var a:array[N] of integer; begin ; end;' '--clp' "$@"
check 'array index must be integer' 'var a:array[2] of integer; begin a["bad"] := 1; end;' '--clp' "$@"
check 'subscript on non-fixed-array expression' 'var a:integer; begin a[1] := 1; end;' '--clp' "$@"
check 'assignment types are not conformable' 'var a:array[2] of integer; begin a[1] := "bad"; end;' '--clp' "$@"
check 'assignment types are not conformable' 'var a:array[2] of integer; b:array[0..1] of integer; begin a := b; end;' '--clp' "$@"
check 'assignment types are not conformable' 'var a:array[2] of integer; b:array[2] of real; begin a := b; end;' '--clp' "$@"
check 'class patterns cannot match fixed arrays' 'var a:array[1] of integer; begin if a is object then ; end;' '--clp' "$@"
check 'class patterns cannot bind fixed arrays' 'type A:=class x:array[1] of integer; end; var a:A; function f(); var x:integer; begin if a is A(x) then ; end; begin ; end;' '--clp' "$@"
check 'name must be unique' 'type A:=class x:integer; shared x:integer; end; begin ; end;' '--clp' "$@"
check 'name must be unique' 'type A:=class shared x:integer; x:integer; end; begin ; end;' '--clp' "$@"
check 'name must be unique' 'type A:=class shared x:integer; end; B:=class of A x:integer; end; begin ; end;' '--clp' "$@"
check 'name must be unique' 'type A:=class x:integer; end; B:=class of A shared x:integer; end; begin ; end;' '--clp' "$@"
check 'incompatible shared variable override' 'type A:=class shared x:integer; end; B:=class of A shared x:real; end; begin ; end;' '--clp' "$@"
check 'incompatible shared variable override' 'type A:=class shared x:array[2] of integer; end; B:=class of A shared x:array[3] of integer; end; begin ; end;' '--clp' "$@"
check 'non function name redefined as function' 'type A:=class shared x:integer; end; B:=class of A shared x:method(); end; begin ; end;' '--clp' "$@"
check 'name must be unique' 'type A:=class shared x:method(); end; B:=class of A shared x:integer; end; begin ; end;' '--clp' "$@"
check 'cannot assign to a constant' 'type A:=class shared x:integer; end; var a:A; begin a.x:=1; end;' '--clp' "$@"
check 'cannot assign to a constant' 'type A:=class shared x:integer; end; var a:A; begin if a.x <- 1 then ; end;' '--clp' "$@"
check 'Arguments do not match function declaration' 'type A:=class shared x:integer; end; var a:A; function f(var n:integer); begin n:=1; end; begin f(a.x); end;' '--clp' "$@"
check 'inherited shared variable requires its declaring class' 'type A:=class shared x:integer; end; B:=class of A end; begin B.x:=1; end;' '--clp' "$@"
check 'cannot assign to a constant' 'type A:=class shared x:integer; f:method(); end; method A.f(); begin x:=1; end; begin ; end;' '--clp' "$@"
check 'assignment types are not conformable' 'type A:=class shared x:integer; end; begin A.x:="bad"; end;' '--clp' "$@"
check 'duplicate type parameter' 'type G:=class:(T,T) end; begin ; end;' '--clp' "$@"
check 'wrong number of qualifiers' 'type G:=class:(T) end; var g:G:(integer,string); begin ; end;' '--clp' "$@"
check 'revised generic class requires type arguments' 'type G:=class:(T) end; var g:G; begin ; end;' '--clp' "$@"
check 'revised generic constructor requires type arguments' 'type G:=class:(T) end; var g:G:(integer); begin g:=G(); end;' '--clp' "$@"
check 'invalid type parameterization' 'type G:=class:(T < integer) x:T; end; var g:G:(string); begin ; end;' '--clp' "$@"
check 'assignment types are not conformable' 'type G:=class:(T) x:T; end; var a:G:(integer); b:G:(string); begin a:=b; end;' '--clp' "$@"
check 'assignment types are not conformable' 'type G:=class:(T) x:T; end; var a:G:(object); b:G:(integer); begin a:=b; end;' '--clp' "$@"
check 'revised constructor argument type mismatch' 'type G:=class:(T) x:T; end; var g:G:(integer); begin g:=G:(integer)("wrong"); end;' '--clp' "$@"
check 'wrong number of revised constructor arguments' 'type G:=class:(T) x,y:T; end; var g:G:(integer); begin g:=G:(integer)(1); end;' '--clp' "$@"
check 'assignment types are not conformable' 'type G:=class:(T) x:T; end; var g:G:(integer); begin g.x:="wrong"; end;' '--clp' "$@"
check 'assignment types are not conformable' 'type G:=class:(T < integer) x:T; shared f:method(); end; method G.f(); begin x:=1; end; begin ; end;' '--clp' "$@"
check 'shared variable cannot depend on a type parameter' 'type G:=class:(T) shared x:T; end; begin ; end;' '--clp' "$@"
check 'cannot override a type-parameter-dependent method' 'type G:=class:(T) shared f:method(T); end; H:=class of G:(integer) shared f:method(integer); end; begin ; end;' '--clp' "$@"
check 'Arguments do not match function declaration' 'type G:=class:(T) shared f:method(T); end; var g:G:(integer); method G.f(x:T); begin ; end; begin g.f("wrong"); end;' '--clp' "$@"
check 'Arguments do not match function declaration' 'type G:=class:(T) shared f:method(function(T)); end; var g:G:(object); method G.f(fn:function(T)); begin ; end; begin g.f(function(x:integer); begin ; end); end;' '--clp' "$@"
check 'method definition does not match declaration' 'type G:=class:(T) shared f:method(T); end; method G.f(x:object); begin ; end; begin ; end;' '--clp' "$@"
check 'class patterns on revised generic classes are not supported' 'type G:=class:(T) x:T; end; var g:G:(integer); begin if g is G then ; end;' '--clp' "$@"
check 'class cannot inherit from itself' 'type G:=class:(T) of G:(T) end; begin ; end;' '--clp' "$@"
