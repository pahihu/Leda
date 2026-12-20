# Leda development guide

## Build and verification

- Work with the repository's existing C99 frontend and build system. The
  supported host targets are Linux, macOS (Darwin), and MSYS; preserve the
  configured compiler and executable suffix. Leda integers and reals occupy one native pointer word: 32-bit
  signed integers and floats on 32-bit hosts, 64-bit signed integers
  and doubles on 64-bit hosts. Use the shared numeric.h types, never
  C long for word-sized integers (Windows LLP64).
- Dependencies: C compiler, make, flex, bison, m4. Run `make`, `make test`,
  `make test-native`, `make test-sanitize` and
  `make test-native-sanitize` when changing the frontend, runtime or backend.
  Use `make BUILDENV=msys` (and the same setting for tests) on MSYS.
- Keep generated parsers, C output, object files, executables and test logs
  out of commits. Build products belong under `platforms/<os>/<target>/`.
  Do not claim native macOS/MSYS tests unless actually run on those hosts.

## Architecture

- `Src/gram.y`, `lexer.l`, `lc.c`, `types.c`, and `gen.c` form the
  frontend. Both backends consume the typed expression/statement graph
  defined in `interp.h`; do not introduce a separate Leda parser.
- `lc SOURCE.led` interprets the program. `lc -C OUTPUT.c SOURCE.led`
  emits C99 source without executing it. Link generated C against
  `libleda.a` and include `Src/native_runtime.h`; the executable does not
  need lc or the original source files.
- `Src/native.c` lowers expression graphs to C functions and statement
  graphs to C labels/branches. Static native code descriptors are used by
  closures and method tables. Tail calls use a trampoline, not recursion.
  Emit exact real literal bit patterns (native_real_bits), not C floating
  literals or printf %a output; this avoids CRT and target compiler
  differences, including TDM-GCC on Windows.
- Numeric fast paths in `Src/native.c` recognize the exact primitive
  wrapper graph and guard the receiver class and method descriptor before
  evaluating arguments. Keep left-to-right evaluation and use the boxed
  fallback on guard failure. NativeNumber is a transient expression
  representation, not a heap layout or function ABI. Root and reload any
  boxed operand across allocating evaluations; preserve cached integer
  identity, modular integer arithmetic and per-operation real rounding.
- `Src/interp.c` shares value constructors and C primitives between the
  interpreter and the parser-free runtime (compiled with
  `LEDA_NATIVE_RUNTIME`). `Src/memory.c` is the common moving collector.
  Values that survive allocating calls must be rooted; reload moved
  pointers after allocation. Preserve argument evaluation order and
  by-name/by-reference semantics. Never cast C function pointers to
  object pointers: use the static descriptor objects.
- Add focused tests for new behavior and compare native and interpreter
  output against independent reference files. Select width-specific tests
  using lc --word-size; test both 32- and 64-bit builds, using RUNNER
  for emulated executables when needed. Retain the small-heap
  regression and verify that GC actually ran. Document unsupported
  behavior rather than silently falling back to interpreting the program.
