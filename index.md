# Leda: Multiparadigm Programming

## [Copyright](COPYING)

- Copyright (C) 1993-2015 Timothy A. Budd

## Overview of Leda

The Leda programming is a multi-paradigm language which spans the boundaries of the well known
programming language models: imperative, object-oriented, functional and logic.

Leda was developed in the early 1990's by Timothy A. Budd an associate professor at Oregon State
University Corvallis. The attempt to define a language that would support multiple programming
paradigms was inspired by Budd's excitement about OOP and other innovations occuring in the
development of programming languages at the time. The initial attempts at creating the new
language started with the development of compilers by students under Budd's direction as well as
other researchers at the University of Nice, in France. In 1993 Budd took a sabbatical leave
from his University post at Oregon State to teach in Europe and complete research on the new
programming language. During this year, he penned the definitive text on the Leda:
["Multiparadigm Programming in
Leda"](http://web.engr.oregonstate.edu/~budd/Books/leda/index.html).

The Leda syntax is influenced by the ALGOL-60 programming language and similar to many of the
other languages that are direct decedents of ALGOL-60 including Pascal, SIMULA, Modula, Oberon
and Ada.

## Original Sources

- [Leda Interpreter](http://web.engr.oregonstate.edu/~budd/Books/leda/info/ledainterp.tar)

## Documentation

- [Reference Manual](Papers/refmanual.pdf)
- [Leda (programming language)](https://en.wikipedia.org/wiki/Leda_(programming_language))
- [Multiparadigm Programming in Leda (out of
  print)](http://web.engr.oregonstate.edu/~budd/Books/leda/index.html)
- [A revised Leda language definition](http://hdl.handle.net/1957/28709)
- [Study of Leda Programming
  Language](http://courses.cs.vt.edu/~cs5314/Lang-Paper-Presentation/Papers/HoldPapers/LEDA.pdf)
- [Multiparadigm data structures in Leda](http://hdl.handle.net/1957/28613)
- [LEDA : a blending of imperative and relational programming](http://hdl.handle.net/1957/28610)
- [CLEDA - LEDA with constraint logic programming](http://hdl.handle.net/1957/28710)
- [Multiparadigm Programming in Leda
  (slides)](http://web.engr.oregonstate.edu/~budd/Books/leda/info/pldi95.ps)

- [SQL and object persistence](Doc/DB.md): optional PostgreSQL/SQLite binding,
  explicit joined-table ORM, serialization and transactional graph saves.

## Build and Test

On Linux, the default compiler is the system GCC and the executable uses the native architecture
(including AMD64). No 32-bit libraries are needed on a 64-bit host. Leda numeric values use the
native pointer width: signed 32-bit integers and single-precision reals on 32-bit targets,
signed 64-bit integers and double-precision reals on 64-bit targets.

On Debian or Ubuntu, install the build dependencies:
`sudo apt install build-essential bison flex m4 python3`

- Build the Leda interpreter: `make` (or `make lc`).
- Run the regression suite, including a small-heap GC test: `make test`.
- Run AddressSanitizer and UndefinedBehaviorSanitizer checks (Linux GCC or macOS Clang):
  `make test-sanitize`. This builds in `platforms/<os>/sanitize` and runs the regression suite
  and GC trace test. Leak detection is disabled by default; sanitizer errors fail the test.
- Repeat just the instrumented GC trace test: `make test-gc TARGET=sanitize`. See
  `Test/gc-sanitize.log` for the trace.
- Run a program: `cd Test && ../platforms/linux/opt/lc -I../Lib chap2a.led`.
- Build the documentation separately: `make doc` (requires the documentation tools, including
  Pandoc and LaTeX).
- To override the compiler, use e.g. `make CC="clang -std=c99 -D_GNU_SOURCE"`. Clean
  the previous build before changing compiler or architecture.

JSON, TCP/IP and HTTP REST are available without external runtime dependencies.
See [JSON, TCP and HTTP REST](Doc/NET.md) for APIs, limits and a loopback test server.
Run `make test-net` and `make test-net-native` (Python 3 for independent HTTP peers).

## Native C backend

The same Leda frontend can also translate programs to portable C99. The generated code
implements Leda functions and control flow directly, using a small runtime for boxed values,
method dispatch, closures, primitive operations and garbage collection. It does not contain an
interpreter for Leda syntax or intermediate code.

Build with `make`. For example, from the repository root on Linux:

``` bash
cd Test
../platforms/linux/opt/lc -I../Lib -C hello.c chap2a.led
cc -std=c99 -O2 -I../Src hello.c ../platforms/linux/opt/libleda.a -o hello
./hello
```

On macOS, substitute `darwin` for `linux`; on MSYS, use `make BUILDENV=msys`, substitute `msys`,
and use `lc.exe` and `hello.exe`. MinGW-targeting builds also link with `-lws2_32`. `-I directory`, `-m heap-words` and `-s static-words` retain
their normal meanings; the memory sizes are embedded in generated C. The executable needs
neither lc nor the source/includes at runtime. Generate C using an lc of the same word width as
the target runtime. `lc --word-size` reports 4 or 8 (bytes). Integer operations wrap at the
native width; decimal integer literals may specify any unsigned word-sized bit pattern
(including the magnitude of the signed minimum). Larger literals, division by zero and
out-of-range real-to-integer conversions are diagnosed. The 64-bit real formatter uses enough
significant digits to round-trip double values; 32-bit formatting is unchanged. It retains the
interpreter's execution banners for output compatibility. Set `LEDA_GC_TRACE=1` to diagnose
collections in a native executable.

Run `make test-native` to compile, link and execute the existing regression programs,
closure/argument tests and numeric unboxing tests; it also checks collection under a small heap.
Run `make test-native-sanitize` for the instrumented build. Numeric expression trees use
native-width scalar temporaries for integer and real literals, arithmetic, comparisons, bit
operations and conversions. The backend recognizes primitive method bodies and guards the
receiver class and method entry before bypassing a call frame. Other methods (including
overrides in subclasses) retain normal dynamic dispatch. Intermediate numeric results can remain
unboxed until a general object, argument or return boundary; small cached integers retain their
object identity. Private numeric locals can retain native scalar values across statements,
including loop counters and accumulators. The compiler analyzes frame and reference escapes. A
promoted local is lazily boxed in its original collector-traced slot when object identity or an
ordinary call requires it. Address-taken slots and frames captured by closures or by-name thunks
stay boxed; the analysis is intentionally conservative. Direct calls to declared global
functions and guarded methods with non-escaping frames, by-value parameters and a declared
numeric result may use a parallel numeric entry. Procedures with numeric by-value inputs may
also specialize. Other by-value parameters retain boxed frame slots; generic function
declarations, reference/name parameters and escaping frames keep the boxed entry. The compiler
checks the actual receiver method descriptor before evaluating arguments and falls back on a
mismatch. Fresh numeric arguments and results can traverse these entries without boxing. An
existing parameter can be transferred at its sole syntactic use in an acyclic frame; repeated or
potentially repeated uses materialize the original slot as needed. A private local or parameter
can also transfer in a terminal call when no other argument or receiver observes that slot.
Aliasing reads, indirect calls and general object boundaries retain ordinary boxing. The
trampoline accepts both boxed and numeric tail transfers, including multiargument direct or
guarded method returns from numeric entries, without growing the C call stack. The original
frame offsets, boxed calling ABI, globals, and collector remain unchanged. The optimization does
not remove call frames or specialize arbitrary polymorphic closures.

Standard array literals and `newArray` can use adaptive integer/real backing storage. Fresh
scalar values occupy contiguous native words in a GC-managed binary sidecar with per-element
tags; boxed elements (including subclasses, aliases, strings and NIL) stay in the original
traced slots. The generic array object and its public methods are unchanged. The backing has a
private two-slot trailer, excluded from the logical primitive index range. The guarded `atPut`
entry transfers fresh values, and guarded arithmetic-only `at` reads can consume scalar payloads
without allocating. Other reads materialize the exact object once in its original slot; dynamic
overrides and indirect calls retain normal dispatch. The optimizer falls back to boxing when a
shadow cannot be created without extra heap pressure.

Class instances with explicitly declared integer or real fields can retain freshly initialized
or assigned scalar payloads. A static class layout maps declared fields (including inherited
offsets) to dense entries in a lazily allocated, collector-managed binary sidecar. The original
class/context and field offsets are unchanged; three private trailing slots identify the
representation and are excluded from logical primitive bounds. Other fields, including generic
type parameters, remain boxed. Arithmetic-only reads may peek at the payload under the same
method-guard and evaluation-order rules as array reads. General reads, alias transfers,
by-reference access and pattern binding materialize the original slot as needed; writes through
references retain the boxed convention. Standard array instance layout remains unchanged.
Ordinary classes without eligible fields require no new storage. The private trailers and
sidecar can increase live heap usage for short-lived instances or sparse numeric fields; skip
the extra allocation when the heap has insufficient room. The backend does not provide an FFI
beyond the existing Leda primitives.

For performance measurement, run `make benchmark-native` (Python 3). It checks output against
the interpreter, reports execution timing separately from C compilation and measures garbage
collections. Run `make release-check` for the interpreter and native regressions, and
`make pack` to create the source archive. See `Doc/NativeRelease.md` for benchmark options and
the release checklist. Regenerate generated C with the matching compiler/runtime headers when
upgrading the native backend.

## Alternative garbage collector

The default copying collector requires no external GC library. With the Boehm GC development
package installed, `make GC=boehm` builds the optional conservative, nonmoving collector in a
separate `platforms/<host>/opt-boehm` directory. Run `make GC=boehm test`,
`make GC=boehm test-native` and `make GC=boehm test-gc`. A generated native program linked
against the Boehm runtime archive must also link libgc. See [Native C performance and release
notes](Doc/NativeRelease.md) for dependencies, linker overrides, memory-size semantics and
benchmarks.

## Standard collections

See the [standard collections reference](Doc/STD.md) for arrays, singly linked lists,
hash tables and binary search trees in `std.led` (both dialects).

## Constraint logic programming (CLEDA)

The opt-in `--clp` dialect supports Boolean predicates, reversible assignments and user-defined
constraint domains in both the interpreter and native C backend.

See [CLEDA language and branch documentation](Doc/CLEDA.md) and the [CLP library reference](Doc/CLP.md). Reusable modules are in [Lib/](Lib/README.md), tests and examples in
[Test/](Test/README.md). Pass `-ILib` from the repository root or
`-I../Lib` from Test.
