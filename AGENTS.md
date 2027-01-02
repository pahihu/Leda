# Leda development guide

## Development workflow

- When continuing a development roadmap, implement a batch of several
  compatible steps (normally two to four) before returning a patch. Do not
  stop for intermediate approval between steps unless a genuine blocker
  or a decision requiring the maintainer arises. Test the steps together,
  update the documentation and supply a single `git format-patch` series
  against the current upstream branch. Do not push without authorization.

## Build and verification

- Work with the repository's existing C99 frontend and build system. The
  supported host targets are Linux, macOS (Darwin), and MSYS; preserve the
  configured compiler and executable suffix. Leda integers and reals occupy one native pointer word: 32-bit
  signed integers and floats on 32-bit hosts, 64-bit signed integers
  and doubles on 64-bit hosts. Use the shared numeric.h types, never
  C long for word-sized integers (Windows LLP64).
- Dependencies: C compiler, make, flex, bison, m4. Check `command -v cc make
  flex bison m4` before building. Install missing parser tools first, rather
  than skipping tests. On Debian/Ubuntu use `apt-get install flex bison m4`
  (with administrative privileges); on macOS use `brew install flex bison m4`
  and put their Homebrew `bin` directories on `PATH` when necessary. On MSYS2
  use `pacman -S --needed flex bison m4`.
- In a non-root Debian development sandbox, use a writable APT configuration
  and signed distribution package indexes, then `apt-get download flex bison
  m4` and `dpkg-deb -x` each package into a private prefix (for example,
  `$HOME/.local/leda-tools`). Add its `usr/bin` to `PATH`, set
  `BISON_PKGDATADIR` to its `usr/share/bison` and `M4` to its `usr/bin/m4`.
  This was verified on Debian 13.7 amd64 with Flex 2.6.4, Bison 3.8.2 and
  M4 1.4.19. Tools may need reinstalling in a fresh sandbox.
- Run `make`, `make test`,
  `make test-native`, `make test-sanitize` and
  `make test-native-sanitize` when changing the frontend, runtime or backend.
  Use `make BUILDENV=msys` (and the same setting for tests) on MSYS.
- Keep generated parsers, C output, object files, executables and test logs
  out of commits. Build products belong under `platforms/<os>/<target>/`.
  Do not claim native macOS/MSYS tests unless actually run on those hosts.

## Repository layout and documentation

- Reusable Leda source modules live in `Lib/`; regression programs, book
  examples, oracles and reference outputs live in `Test/`. Keep new reusable
  CLP modules out of Test. Include `std.led` first; pass `-ILib` from the
  root or `-I../Lib` from Test. Test Makefiles supply the latter automatically.
- Use Markdown for structured documentation and .txt for plain text; do
  not use .org as an "original" suffix. `Doc/CLEDA.md` documents the dialect
  and branch-specific compiler behavior; `Doc/CLP.md` is the library reference.
  Update the typed API catalogue and example links when adding CLP interfaces.
  Keep README.md and index.md in sync; Pandoc generates the HTML pages.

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
  evaluating arguments. Preserve the primitive wrapper's evaluation order
  and use the boxed fallback on guard failure. NativeNumber is a transient
  representation, not a heap layout or the ordinary boxed function ABI. Root and reload any
  boxed operand across allocating evaluations; preserve cached integer
  identity, modular integer arithmetic and per-operation real rounding.
- Private numeric locals may use a dense C-stack NativeNumber array. Keep
  frames that escape via closures/by-name thunks boxed and exclude address-
  taken slots and shared IR helpers. Materialize a scalar local at most once
  per assignment in the original GC-traced frame slot; a boxed pointer must
  not live in the C local array. Assignment from another local must preserve
  aliasing, and a left operand must be boxed before a right operand that
  can expose the same local. Restore the active local array on every exit,
  including tail calls. Globals and the ordinary boxed calling ABI are unchanged.
- Direct calls to eligible declared global functions and guarded methods
  may use a parallel numeric entry. Require by-value parameters, a numeric
  result (or a procedure with numeric inputs), and a non-escaping frame;
  do not promote shared parameter helpers. Compatible overrides may use
  the numeric entry recorded on their static descriptor only when the
  full argument-representation signature matches; otherwise use the boxed
  callbacks. Resolve the actual descriptor before argument evaluation.
  Other by-value arguments are
  boxed using distinct callbacks. Preserve the existing boxed entry,
  traced argument slots and method guard before evaluating arguments.
  Parameter forwarding at ordinary calls/stores requires exactly one
  syntactic read and an acyclic control-flow graph; tail transfer may move
  a private scalar only if no other argument or receiver mentions its
  slot. Otherwise materialize the original object. Both boxed and numeric
  transfers use the trampoline; numeric transfers use alternating
  per-dispatch payload buffers and keep boxed roots in the incoming frame.
  Nested dispatches restore the outer dispatch, and all exits restore
  active parameter/local arrays. Do not retain moving pointers in the
  numeric buffers or change closure layout. Static descriptor extensions
  require rebuilding generated C with the matching runtime.
- Non-tail numeric calls with a proven nonescaping activation, and the
  verified array peek entry, may use bounded C-stack frame storage. Register
  each external frame with the collector before evaluating the first argument
  and relocate every slot in place. Never store a stack address in a heap
  frame's dynamic link: skip stack parents there and restore the actual caller
  in the C call wrapper. Clear retired stack roots after tail arguments are
  transferred. Tail transfers themselves still allocate heap frames, so no
  alloca occurs inside the trampoline. Keep escaping frames, locals objects
  potentially referenced by by-reference values, and oversized frames on
  the heap. Match descriptor eligibility for dynamic overrides.
- Standard array backing can hold contiguous native payloads and byte tags
  in an ordinary GC-managed binary sidecar. The two private backing slots
  must not change the logical primitive index range; the generic array
  instance and boxed element slots remain ordinary traced objects.
  Only transfer fresh numeric values or a proven terminal parameter;
  copy existing variables/elements as boxes to preserve aliases and NIL.
  Guard actual at/atPut descriptors and run their original bounds checks.
  Computed wrapper indices may use the transient numeric representation;
  root any boxed index across RHS evaluation and materialize the original
  slot for identity-observing reads. A bounds fast path is permitted only
  after recognizing the exact between/lessEqual/less/equals/boolean
  short-circuit graph and guarding the canonical integer operands plus all
  participating descriptors. On any mismatch run the original condition
  exactly once, including its dynamic dispatch and diagnostics.
  Peek without materializing only when the scalar is immediately consumed,
  with the receiver-method guard checked before exposing a scalar; box
  the original slot on failure. Root the backing during materialization,
  and let the existing collector trace boxes and relocate the binary sidecar.
- Explicitly declared integer/real fields (including inherited offsets)
  may use a dense GC-managed binary sidecar and a static layout descriptor.
  Preserve normal class/context and logical field offsets; hide the three
  trailer slots from primitive bounds. Generic parameters and other
  fields stay boxed, as do reference writes. Direct fresh stores and
  arithmetic-only reads may use the sidecar; guard receiver methods
  and preserve evaluation order. General reads and pattern bindings
  materialize the original slot, rooting the receiver and any live
  reference across allocation. Do not retain moving pointers in the
  binary payload or expose static metadata as Leda objects.
- `Src/interp.c` shares value constructors and C primitives between the
  interpreter and the parser-free runtime (compiled with
  `LEDA_NATIVE_RUNTIME`). `Src/memory.c` is the default common moving collector.
  `Src/memory_boehm.c` is an optional nonmoving collector; keep it in
  a separate build directory, trace the static arena and binary reference
  targets, and clear inactive explicit root slots. Keep moving-collector
  root discipline and frame escape checks in shared runtime code.
  Values that survive allocating calls must be rooted; reload moved
  pointers after allocation. Preserve argument evaluation order and
  by-name/by-reference semantics. Runtime strings own NUL-terminated bytes
  inline in binary objects; never intern runtime results or retain a text
  pointer across allocation. Root the string value and reacquire its text
  after any allocation. Never cast C function pointers to
  object pointers: use the static descriptor objects.
- Add focused tests for new behavior and compare native and interpreter
  output against independent reference files. Select width-specific tests
  using lc --word-size; test both 32- and 64-bit builds, using RUNNER
  for emulated executables when needed. Retain the small-heap
  regression and verify that GC actually ran. Document unsupported
  behavior rather than silently falling back to interpreting the program.

## Text network libraries

- `Lib/json.led`, `tcp.led`, and `http.led` are independent of CLP and DB
  build options. `Src/json.c` and `net.c` are shared primitives in both
  backends; do not retain managed pointers in C, and use explicit socket
  close with monotonic handles. Keep JSON number text lossless and never
  silently truncate NUL-containing input.
- Keep HTTP simple: synchronous, bounded text messages, one request per
  connection. The test server belongs in Test and must remain loopback-only.
  The independent Python peers in `make test-net` and
  `make test-net-native` run without external services. See Doc/NET.md.
