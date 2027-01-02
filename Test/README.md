# Leda tests

## Leda Tests

This directory contains test files for the Leda Interpreter.

Tests correspond to chapters in the book \`\`Multiparadigm Programming in Leda''.

The `amd64.led` regression checks negative integers, native-width arithmetic, real values,
strings, array access and by-reference calls, with repeated garbage collections in a 1000-word
dynamic heap. Its output is compared with `amd64.ref` (32-bit) or `amd64-64.ref` (64-bit). The
chapter reference is `ref` on 32-bit or `ref64` on 64-bit; the latter reflects double precision
formatting.

## Standard collections

`std-collections.led` tests array bounds and traversal, linked list operations,
hash collision and growth behavior, ordered tree traversal/deletion, composed
structures and retained data. It runs in both dialects and both backends;
`std-collections-characters.led` additionally checks CLEDA character arrays.
The [standard collections reference](../Doc/STD.md) describes the API.
After building, `make -C Test std-collections` runs the focused interpreter
suite; `make -C Test std-collections-gc` checks forced collection.

## Picat-derived CLEDA examples

See [Picat/README.md](Picat/README.md) for a chapter-by-chapter port inventory,
limitations and model descriptions. Run `make test-picat` or
`make test-picat-native` from the repository root.

## Sanitizer checks

From the repository root, run `make test-sanitize` to build with ASan and UBSan, compare all
regression outputs, and run `amd64.led` with GC diagnostics. The GC trace is in
`Test/gc-sanitize.log`. The test fails if no collection completes, the interpreter fails, or a
sanitizer reports an error (the default UBSan configuration halts on error).
`make test-gc TARGET=sanitize` repeats only the GC trace test. The normal optimized executable
is not replaced. `ASAN_OPTIONS` and `UBSAN_OPTIONS` may be overridden in the environment.

## Native C checks

From the repository root, `make test-native` runs the same regression suite through generated
C99 executables. It also checks `native-semantics.led` against `native-semantics.ref` and
verifies that the 1000-word heap forces collection in the generated executable.
`make test-native-sanitize` instruments the compiler, generated code and runtime with ASan and
UBSan.

## Native numeric width checks

`numeric4.led` and `numeric8.led` verify integer limits, wraparound, bitwise operations,
conversion, real precision and persistence across garbage collection, including native-width
array payloads. `numeric-errors.sh` checks diagnostic paths and the array backing's logical
primitive bounds, including private field trailers. `native-arrays.led` covers scalar and boxed
elements, aliases, lazy materialization, overrides, indirect calls, argument ordering,
arithmetic reads, lower bounds and repeated collections; `native-arrays.sh` checks that the
generated C uses the specialized paths, and `native-array-storage.c` directly verifies scalar
tags, full-width payloads, materialization, object identity, and collector relocation.
`native-fields.led` covers inherited and generic fields, guarded arithmetic, direct and
reference writes, ordinary alias identity, pattern binding, raw primitive access and repeated
collections. `native-fields.sh` checks the emitted layout and scalar operations;
`native-field-storage.c` directly checks native-width payloads, lazy materialization, reference
aliases, GC relocation and the heap-pressure fallback. `native-interproc.led` compares mixed
arguments, single-use forwarding, duplicate references, method overrides, indirect calls and
transitions between numeric and boxed tail calls. `native-interproc.sh` inspects generated
adapters and guarded transfers; `native-interproc-runtime.c` tests unboxed native-width
payloads, varying argument counts, nested dispatches and GC roots through 12,000 transfers.
`native-interproc-deep.led` is native-only: it performs 20,000-step direct and method tail
transfers with a small heap, beyond the interpreter's limited tail-call recognition. Both
interpreter and C tests select the suite using `lc --word-size`. For an emulator, set
`RUNNER=qemu-i386` when running the tests for an actual 32-bit build.

Native tests also verify IEEE real literal bit patterns in the emitted C, avoiding any
dependence on the host's printf %a or the target C compiler's floating-literal precision. When
using GCC, the generated code can additionally be tested with
`make -C Test native-regression CFLAGS_all=-fsingle-precision-constant` after a normal build.

## Numeric array allocation benchmarks

`native-array-dense.led` fills all elements of two numeric arrays; `native-array-sparse.led`
repeatedly writes only one element of each. Compile either using
`lc -I../Lib -m 1000 -C program.c SOURCE.led` from this directory, link against the native runtime, and
run with `LEDA_GC_TRACE=1` to count completed collections. A dense workload avoids building many
boxes; a sparse workload can incur additional live heap overhead from allocating the contiguous
payload sidecar. Collection counts depend on program behavior and heap size, and are not timing
measurements.

## Numeric field allocation benchmark

`native-field-loop.led` repeatedly updates two numeric fields, without observing their boxed
identities in the loop. Compile and run it with the same small-heap and `LEDA_GC_TRACE=1`
commands as the array benchmarks to compare collection counts against the prior backend.

## Interprocedural allocation benchmark

`native-interproc-loop.led` transfers freshly computed numbers through two declared functions
and a guarded numeric method. Compile and run with `-m 1000` and `LEDA_GC_TRACE=1` as above to
compare collection counts with the previous backend. This is an allocation benchmark, not a
wall-clock performance measurement.

## Library includes and CLP examples

Reusable Leda code lives in [Lib/](../Lib/README.md). The Makefile passes `-I../Lib` automatically to both backends. For manual interpreter runs and Python oracles from this directory, pass `../platforms/linux/opt/lc -I../Lib` as the compiler command. See the [CLP reference](../Doc/CLP.md) for a guide to the regression models.

## SQL and ORM

`db-disabled.led` checks the optional binding's disabled path.
`db-orm.led` tests both SQL drivers, joined inheritance, embedded objects,
cycle-safe graph writes, rollback, hooks and single-level reads.
Use `make DB=1 test-db` and `make DB=1 test-db-native` from the root
for SQLite; see [DB.md](../Doc/DB.md) for running against a disposable
PostgreSQL database.

JSON, TCP and HTTP REST: `json-http.led` covers the source APIs;
`http-regression.py` checks `http-client.led` and the loopback-only
`http-test-server.led` using independent HTTP peers. Run `make test-net`
and `make test-net-native` from the root. See [NET.md](../Doc/NET.md).
