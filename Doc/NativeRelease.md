# Native C backend: performance and release checklist

## Release candidate

The C99 backend now supports numeric expressions, private numeric locals, guarded numeric
parameters and results, adaptive array backing, numeric object fields and interprocedural scalar
transfers. All optimizations retain the boxed calling convention and support the default moving
collector for general objects. The array and field sidecars are private implementation details.
The interpreter remains available; generated C is not an interpreter.

The tuned backend exposes small scalar operations and method guards to the C optimizer and
avoids repeated sidecar classification. No new optimization assumptions, unsafe floating-point
flags or compiler-specific link-time optimization flags are required. Re-emit C with the
matching lc and runtime headers to benefit from the tuning.

## Reproducible benchmarks

From the repository root, build the compiler and runtime and run:

``` bash
make benchmark-native
make benchmark-native BENCH_ARGS='--repeats 7 --warmups 2 --batch 2 --csv ../benchmark.csv'
```

Python 3 (standard library only) is required for benchmarking, not for building or testing Leda.
On MSYS use the same BUILDENV and CC settings as for the normal build; if necessary set
PYTHON=python. Use TARGET and RUNNER for alternate targets, as with the regression suite. The
default workloads exercise numeric locals, dense and sparse arrays, object fields, calls and
ordinary boxed object allocations. Select a workload with –case and select heap sizes with
–heaps. The heap size is the number of native words per semispace, not bytes.

To compare earlier revisions, build them in separate checkouts using the same compiler, flags,
architecture and target. For example:

``` bash
make benchmark-native BENCH_ARGS='--compare before=/absolute/path/to/old/platforms/linux/opt --batch 2 --csv ../benchmark.csv'
```

The harness uses each checkout's matching runtime and headers, verifies the target word widths,
compiles each workload once per backend and heap, discards warm-up samples and rotates the
execution order. Each timed run must match the current interpreter's complete output. It
includes process startup but excludes C generation/linking and GC tracing. The CSV records
median, minimum, maximum, per-sample times, generation/link times, executable bytes, output hash
and completed garbage collections. Collection counts come from separate untimed runs. A zero
count is valid; a lower count does not necessarily mean less memory use or shorter execution
time. Use an otherwise idle machine and report the architecture, compiler/flags, heap size and
sample count when comparing measurements. No absolute timing thresholds are used in correctness
tests.

## Linux AMD64 reference measurements

GCC 14.2.0, -O2, 7 retained samples after 2 warm-ups, 2 executions per sample, 8-byte target
words. Runtime and generated program are built with the same optimization level. Before is
d48e7ea (all six unboxing stages), boxed is 8a0f510 (before numeric unboxing). Results are
illustrative wall times from a shared AMD EPYC 9V74 Linux host, not release thresholds.

| Heap   | Workload     | Interpreter ms | Boxed ms | Before ms | Tuned ms | Boxed GC | Tuned GC |
|--------|--------------|----------------|----------|-----------|----------|----------|----------|
| 1000   | locals       | 83.38          | 54.24    | 52.72     | 34.07    | 20339    | 9375     |
| 1000   | dense-array  | 40.82          | 26.90    | 36.14     | 28.89    | 9995     | 6832     |
| 1000   | sparse-array | 23.76          | 15.25    | 25.31     | 17.65    | 5384     | 4545     |
| 1000   | fields       | 7.81           | 5.55     | 6.78      | 5.17     | 1363     | 634      |
| 1000   | calls        | 6.83           | 4.25     | 4.63      | 3.20     | 1282     | 545      |
| 1000   | boxed        | 33.81          | 23.59    | 28.56     | 23.66    | 7546     | 5555     |
| 200000 | locals       | 77.44          | 49.81    | 52.15     | 32.77    | 93       | 43       |
| 200000 | dense-array  | 33.79          | 22.90    | 34.08     | 25.34    | 36       | 27       |
| 200000 | sparse-array | 23.18          | 14.90    | 24.08     | 17.51    | 23       | 18       |
| 200000 | fields       | 9.59           | 7.36     | 7.17      | 6.24     | 6        | 2        |
| 200000 | calls        | 8.18           | 6.26     | 5.03      | 4.87     | 5        | 2        |
| 200000 | boxed        | 33.08          | 23.27    | 29.22     | 21.92    | 33       | 24       |

The tuned backend is faster than the preceding unboxed version in each measured workload, with
unchanged collection counts. Locals and calls show clear gains relative to the fully boxed
backend; array workloads still exhibit extra dynamic-dispatch/sidecar overhead, despite fewer
collections. Generated executables are larger (about 4-11% compared with the preceding unboxed
version on these workloads); these sizes include the static runtime and linker overhead.

## Further array and virtual dispatch tuning

Standard array wrappers retain their original bounds conditions but can pass a computed index to
the primitive without boxing. Reads that expose object identity materialize the original backing
slot; arithmetic-only peeks still check the receiver method. Boxed indices remain rooted over
value evaluation. The benchmark includes `array-offset` to exercise offsets outside the
small-integer cache.

Static code descriptors also record an optional numeric entry and its argument-representation
signature. A compatible override can enter the numeric calling convention directly (including
tail transfers); incompatible or unavailable entries retain the boxed calling convention.
Ordinary method lookup resolves the descriptor once, before evaluating arguments. The `dispatch`
benchmark alternates two implementations. Recompile generated C against the matching runtime
header and library; previously compiled objects with the old descriptor layout must not be
linked into the new runtime.

Linux AMD64/GCC 14.2, -O2, seven retained samples, two warmups and two executions per sample,
compared with ff25a89. These measurements were taken on a shared host while verification was
running; small timing differences are not conclusive. All benchmark outputs agreed.

| Heap   | Workload     | Before ms | After ms | Before GC | After GC |
|--------|--------------|-----------|----------|-----------|----------|
| 1000   | dense-array  | 35.693    | 30.066   | 6832      | 6832     |
| 1000   | sparse-array | 21.889    | 22.924   | 4545      | 4545     |
| 1000   | array-offset | 23.328    | 21.637   | 6250      | 5999     |
| 1000   | dispatch     | 4.342     | 4.136    | 740       | 645      |
| 1000   | calls        | 4.072     | 3.624    | 545       | 545      |
| 200000 | dense-array  | 31.953    | 28.064   | 27        | 27       |
| 200000 | sparse-array | 19.085    | 16.071   | 18        | 18       |
| 200000 | array-offset | 18.292    | 14.759   | 18        | 17       |
| 200000 | dispatch     | 5.795     | 5.501    | 3         | 2        |
| 200000 | calls        | 4.178     | 4.376    | 2         | 2        |

Noncached array offsets and compatible virtual calls reduce collection counts. Timing gains are
workload-dependent; sparse access at the small heap and calls at the large heap were slower in
these runs. The generated executables grew roughly 13-18 percent due to the expanded descriptors
and the inlined boxed offset fast path.

## Array bounds and nonescaping activation frames

Recognize the standard array wrapper's actual comparison graph: between calls lessEqual twice
using short-circuit boolean and; lessEqual calls primitive less and equals through boolean or.
Guard canonical integer operands, the four integer descriptors, both boolean classes and their
and/or descriptors. Otherwise evaluate the original condition exactly once, preserving overrides
and diagnostics. The underlying primitive still checks the backing object's logical bounds.

Non-tail numeric entries already proven nonescaping, and the verified array peek entry, can use
bounded C-stack activation storage with GCC and Clang. A linked GC root list scans those
nonmoving frames and updates all moving references. Heap dynamic links skip stack frames; call
wrappers restore the actual stack caller separately. Tail transfers allocate heap frames as
before and release dead stack-frame roots after transferring arguments. Locals objects remain
managed because references to them may escape. Other compilers and oversized frames use the heap
fallback. The extended static NativeCode descriptor requires a clean rebuild.

Linux AMD64/GCC 14.2, -O2, five samples, one warmup, two executions per sample; shared host
while validation was running. Compared with 076979e. All benchmark outputs agreed with the
interpreter.

| Heap   | Workload     | Before ms | After ms | Before GC | After GC |
|--------|--------------|-----------|----------|-----------|----------|
| 1000   | dense-array  | 28.954    | 10.408   | 6832      | 720      |
| 1000   | array-offset | 19.161    | 8.652    | 5999      | 721      |
| 1000   | dispatch     | 4.242     | 3.361    | 645       | 468      |
| 1000   | calls        | 3.262     | 3.391    | 545       | 312      |
| 200000 | dense-array  | 26.056    | 10.488   | 27        | 2        |
| 200000 | array-offset | 17.198    | 6.716    | 17        | 2        |
| 200000 | dispatch     | 4.632     | 5.053    | 2         | 2        |
| 200000 | calls        | 3.702     | 4.438    | 2         | 1        |

Array workloads show clear gains. Ordinary calls reduce collection counts at small heaps but do
not yet show consistent wall-time gains. The next allocation opportunity is reuse of
tail-transfer frames, not unbounded alloca in a trampoline loop.

## Release checklist

- [ ] Linux AMD64: make release-check
- [ ] Linux AMD64: make test-sanitize; make test-native-sanitize
- [ ] 32-bit target: make release-check with matching compiler and RUNNER
- [ ] macOS: make release-check; make benchmark-native
- [ ] MSYS: make BUILDENV=msys release-check; make BUILDENV=msys benchmark-native
- [ ] make pack; extract leda.tar.gz to a fresh directory, build it, run make release-check and
  a benchmark smoke test.
- [ ] Review benchmark changes; record platform-specific results and any performance regressions
  without treating benchmarks as a promise.
- [ ] Choose release version and tag only after host validation.

Existing platform support and historical Leda version numbering are retained. This checklist
describes a candidate, not an already tagged release. The source archive includes the licence,
source README, build files, regression inputs and benchmark driver; it excludes build products.

## Optional Boehm-Demers-Weiser collector

The original exact two-space collector remains the default. Build an independent nonmoving
conservative collector variant with `make GC=boehm`. It requires the BDWGC development package
(e.g. `libgc-dev` on Debian, `brew install bdw-gc` on macOS, or the appropriate `gc` package for
the MSYS/MinGW compiler's architecture). The build uses `pkg-config bdw-gc` if available;
override `BOEHM_CFLAGS` and `BOEHM_LIBS` for custom installs.

``` bash
make GC=copying
make GC=boehm
make GC=boehm test
make GC=boehm test-native
make GC=boehm test-gc
```

The Boehm objects, compiler and runtime archive reside in `platforms/<host>/opt-boehm`, or
`<target>-boehm` for other targets. Native applications must link the matching archive with the
Boehm library, after the generated C and archive (e.g. `-lgc`). On MSYS, use the same BUILDENV,
compiler, word width and compatible GC library for every step.

Boehm scans the native stack and registers and uses traced uncollectable storage for the static
arena. Binary objects use a typed allocation that traces only their class/reference-target slot,
not numerical words or sidecar data. Explicit roots and activation-frame lifetime checks remain
in place for compatibility with the copying collector; inactive root slots are cleared for
Boehm. Nonmoving collection does not make an escaping C-stack activation valid after return.
Existing escape analysis and stack-frame size bounds remain necessary.

`-m` specifies words per semispace for copying, but only a minimum initial heap reservation for
Boehm, which can expand its heap. The static Leda arena remains fixed-size (1600 slots by default; set with `-s`). Boehm's
free-byte estimate controls opportunistic numeric sidecars; it is not a guarantee of allocation
without collection. Thus equal `-m` values do not impose equal memory limits. `LEDA_GC_STRESS=1`
forces a collection every 32 managed allocations in Boehm for testing (not for performance
runs). `LEDA_GC_TRACE=1` prints collection events and the final total heap/arena reservation,
including static storage. This is not live bytes or RSS.

Example comparison from the repository root (adjust paths for MSYS/macOS):

``` bash
make benchmark-native BENCH_ARGS="--compare boehm=$PWD/platforms/linux/opt-boehm --compare-ldflags boehm=-lgc --compare-interpreters --repeats 7 --warmups 2 --batch 2 --csv ../../boehm-benchmark.csv"
```

If linking needs multiple flags, quote the entire NAME=FLAGS argument within
`BENCH_ARGS`. The CSV includes all four execution modes, GC counts, final reserved
heap/arena bytes, sample timings and output digests. Collection tracing is separate from timing;
forced-GC stress is disabled in both measurement modes.

### Linux AMD64 collector comparison (BDWGC 8.2.8)

GCC 14.2.0, -O2, AMD EPYC 9V74 shared Linux host, 64-bit words, 7 samples after 2 warm-ups, 2
executions per sample. All 64 rows (eight workloads, two requests, four execution modes) matched
the copying interpreter's output, including separate trace runs. The full timings, counts,
reservations and hashes are in [BoehmBenchmark.csv](BoehmBenchmark.csv).

| Request words | Workload     | Copy native ms | Boehm native ms | Copy interp ms | Boehm interp ms | Copy native GC | Boehm native GC |
|---------------|--------------|----------------|-----------------|----------------|-----------------|----------------|-----------------|
| 1000          | locals       | 30.42          | 59.39           | 78.05          | 142.67          | 9374           | 503             |
| 1000          | dense-array  | 7.84           | 10.36           | 39.91          | 59.94           | 720            | 35              |
| 1000          | sparse-array | 5.55           | 6.89            | 24.45          | 39.44           | 444            | 23              |
| 1000          | array-offset | 5.35           | 8.65            | 23.88          | 40.11           | 721            | 29              |
| 1000          | fields       | 4.08           | 7.64            | 9.01           | 13.33           | 625            | 34              |
| 1000          | calls        | 2.97           | 4.19            | 6.08           | 10.89           | 312            | 17              |
| 1000          | dispatch     | 3.54           | 5.91            | 8.23           | 12.65           | 468            | 24              |
| 1000          | boxed        | 22.79          | 44.23           | 37.53          | 68.36           | 5454           | 294             |
| 200000        | locals       | 33.35          | 58.27           | 81.28          | 135.94          | 43             | 54              |
| 200000        | dense-array  | 10.23          | 11.21           | 36.13          | 55.69           | 2              | 3               |
| 200000        | sparse-array | 5.55           | 7.08            | 22.11          | 34.45           | 1              | 2               |
| 200000        | array-offset | 5.79           | 7.32            | 20.73          | 34.23           | 2              | 3               |
| 200000        | fields       | 4.86           | 7.42            | 10.46          | 13.69           | 2              | 3               |
| 200000        | calls        | 3.50           | 4.64            | 6.94           | 10.20           | 1              | 1               |
| 200000        | dispatch     | 4.45           | 5.54            | 8.10           | 11.83           | 2              | 2               |
| 200000        | boxed        | 19.59          | 38.69           | 35.74          | 58.50           | 24             | 32              |

Native Boehm elapsed time is 1.61x and 1.41x copying (geometric mean over the eight workloads
for the 1000 and 200000 word requests), respectively. Interpreter ratios are 1.65x and 1.53x.
Boehm is slower in every measured workload despite many fewer collections with the small heap
request. For the larger request the collection counts generally converge; the local/boxed
allocation workloads remain slower.

The final native copying arena reservation is 22,400 bytes for the small request versus 196,608
bytes for Boehm (about 8.8x). For the larger request the corresponding reservations are
3,206,400 and 1,597,440 bytes. These values include static Leda storage and are not peak RSS,
live bytes, or equal memory caps; Boehm uses one growable heap while the copying collector
reserves two fixed spaces. Timings include process startup and DLL/shared-library
initialization. Retain copying as the default. Boehm is useful for experimentation, nonmoving
references and heap growth, but this implementation is not a performance upgrade for the tested
workloads.
