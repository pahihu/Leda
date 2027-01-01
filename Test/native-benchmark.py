#!/usr/bin/env python3
"""Compare interpreter and compiled Leda programs, without timing compilation.

Only the Python standard library is needed. Native GC counts are obtained
in separate, untimed runs; program output must agree in every run.
"""
import argparse
import csv
import hashlib
import os
from pathlib import Path
import platform
import shlex
import statistics
import subprocess
import tempfile
import time

CASES = {
    "locals": "native-bench-locals.led",
    "dense-array": "native-array-dense.led",
    "sparse-array": "native-array-sparse.led",
    "array-offset": "native-array-offset.led",
    "fields": "native-field-loop.led",
    "calls": "native-interproc-loop.led",
    "dispatch": "native-dispatch-loop.led",
    "boxed": "native-bench-boxed.led",
}
TEST = Path(__file__).resolve().parent


def positive(value):
    n = int(value)
    if n < 1:
        raise argparse.ArgumentTypeError("must be positive")
    return n


def nonnegative(value):
    n = int(value)
    if n < 0:
        raise argparse.ArgumentTypeError("must not be negative")
    return n


def execute(command, env, timeout):
    start = time.perf_counter()
    result = subprocess.run(command, cwd=TEST, env=env, stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            timeout=timeout, check=False)
    elapsed = time.perf_counter() - start
    if result.returncode:
        raise RuntimeError(f"command failed ({result.returncode}): {command!r}\n"
                           + result.stderr.decode(errors="replace")
                           + result.stdout.decode(errors="replace")[-2000:])
    return result.stdout.replace(b"\r\n", b"\n"), elapsed


def verify(actual, expected, label):
    if actual != expected:
        raise RuntimeError(f"output mismatch in {label}:\nexpected {expected!r}\n"
                           f"actual   {actual!r}")


def trace_output(output):
    # The historical runtime writes GC messages to stdout, possibly
    # immediately after a printed value without a trailing newline.
    count = output.count(b"finished gc\n")
    filtered = output.replace(b"doing gc\n", b"").replace(b"finished gc\n", b"")
    reserved = next((int(line.split()[-1]) for line in filtered.splitlines()
                     if line.startswith(b"gc reserved bytes ")), None)
    filtered = b"".join(line for line in filtered.splitlines(keepends=True)
                        if not line.startswith((b"space one ", b"boehm heap ", b"gc reserved bytes ")))
    return count, reserved, filtered


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", required=True, type=Path,
                        help="current platforms/<host>/<target> directory")
    parser.add_argument("--compare", action="append", default=[], metavar="NAME=BUILD_DIR",
                        help="additional built checkout, same host/word width")
    parser.add_argument("--compare-ldflags", action="append", default=[],
                        metavar="NAME=FLAGS",
                        help="override linker flags for a comparison build")
    parser.add_argument("--compare-interpreters", action="store_true",
                        help="also time the interpreter of each comparison build")
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--cflags", default="-O2")
    parser.add_argument("--ldflags", default="")
    parser.add_argument("--runner", default="")
    parser.add_argument("--exe", default="")
    parser.add_argument("--heaps", nargs="+", type=positive, default=[1000, 200000])
    parser.add_argument("--case", action="append", choices=CASES,
                        help="select cases (default: all)")
    parser.add_argument("--repeats", type=positive, default=7)
    parser.add_argument("--warmups", type=nonnegative, default=2)
    parser.add_argument("--batch", type=positive, default=1,
                        help="executions per timing sample (average wall time)")
    parser.add_argument("--timeout", type=positive, default=180,
                        help="per-command timeout in seconds")
    parser.add_argument("--csv", type=Path, help="write raw summary as a CSV")
    parser.add_argument("--interpreter-gc", action="store_true",
                        help="also count interpreter GC using the shared trace option")
    args = parser.parse_args()
    runner = shlex.split(args.runner)
    cc, cflags, ldflags = map(shlex.split, (args.cc, args.cflags, args.ldflags))
    env = os.environ.copy()
    env.pop("LEDA_GC_TRACE", None)
    env.pop("LEDA_GC_STRESS", None)
    trace_env = dict(env, LEDA_GC_TRACE="1")
    builds = {"native": (args.build_dir.resolve(), TEST.parent / "Src")}
    for item in args.compare:
        name, sep, path = item.partition("=")
        if not sep or not name or not path or name in builds or name.startswith("interp"):
            parser.error("--compare must be a unique NAME=BUILD_DIR")
        build = Path(path).resolve()
        builds[name] = (build, build.parents[2] / "Src")
    compare_flags = {}
    for item in args.compare_ldflags:
        name, sep, flags = item.partition("=")
        if not sep or name == "native" or name not in builds or name in compare_flags:
            parser.error("--compare-ldflags must name a unique comparison build")
        compare_flags[name] = shlex.split(flags)
    widths = {}
    for name, (build, include) in builds.items():
        lc = build / ("lc" + args.exe)
        if not lc.is_file() or not (build / "libleda.a").is_file() or not include.is_dir():
            parser.error(f"{name}: expected lc, libleda.a and checkout Src at {build}")
        widths[name] = execute(runner + [str(lc), "--word-size"], env, args.timeout)[0].strip()
    if len(set(widths.values())) != 1 or widths["native"] not in (b"4", b"8"):
        parser.error(f"incompatible target word widths: {widths}")

    print(f"Host: {platform.platform()}  word bytes: {widths['native'].decode()}", flush=True)
    print(f"CC: {args.cc} {args.cflags} {args.ldflags}", flush=True)
    print(f"repeats={args.repeats}, warmups={args.warmups}, batch={args.batch}, "
          "timing excludes C generation/linking and GC tracing", flush=True)
    print(f"{'heap':>7} {'workload':<13} {'mode':<12} {'median ms':>10} "
          f"{'min ms':>9} {'max ms':>9} {'GC':>8} {'heap bytes':>11} {'exe bytes':>10}", flush=True)
    records = []
    with tempfile.TemporaryDirectory(prefix="leda-bench-") as directory:
        temp = Path(directory)
        for heap in args.heaps:
            for case in args.case or CASES:
                source = CASES[case]
                interpreter = runner + [str(builds["native"][0] / ("lc" + args.exe)), "-I../Lib",
                                         "-m", str(heap), source]
                expected, _ = execute(interpreter, env, args.timeout)
                if not expected.endswith(b"execution ended normally\n"):
                    raise RuntimeError(f"interpreter did not finish normally: {case}")
                commands = {"interp": interpreter}
                measures = {"interp": (None, None, None)}
                for index, (name, (build, include)) in enumerate(builds.items()):
                    if args.compare_interpreters and name != "native":
                        interp_name = "interp-" + name
                        commands[interp_name] = runner + [str(build / ("lc" + args.exe)), "-I../Lib",
                                                           "-m", str(heap), source]
                        measures[interp_name] = (None, None, None)
                    generated = temp / f"case{index}.c"
                    binary = temp / f"case{index}{args.exe}"
                    lc = build / ("lc" + args.exe)
                    _, gen_time = execute(runner + [str(lc), "-I../Lib", "-m", str(heap), "-C",
                                                  str(generated), source], env, args.timeout)
                    _, link_time = execute(cc + ["-std=c99", "-I" + str(include)] + cflags +
                                           [str(generated), str(build / "libleda.a")] +
                                           compare_flags.get(name, ldflags) + ["-o", str(binary)], env, args.timeout)
                    commands[name] = runner + [str(binary)]
                    measures[name] = (gen_time, link_time, binary.stat().st_size)
                samples = {name: [] for name in commands}
                # Rotate variant order each round to reduce systematic drift.
                names = list(commands)
                for round_no in range(args.warmups + args.repeats):
                    offset = round_no % len(names)
                    for name in names[offset:] + names[:offset]:
                        total = 0.0
                        for _ in range(args.batch):
                            actual, elapsed = execute(commands[name], env, args.timeout)
                            verify(actual, expected, f"{case}/{name}")
                            total += elapsed
                        if round_no >= args.warmups:
                            samples[name].append(total * 1000 / args.batch)
                for name in commands:
                    gc = reserved = None
                    if not name.startswith("interp") or args.interpreter_gc:
                        trace, _ = execute(commands[name], trace_env, args.timeout)
                        gc, reserved, clean = trace_output(trace)
                        verify(clean, expected, f"{case}/{name}/trace")
                    timings = samples[name]
                    gen_time, link_time, size = measures[name]
                    median = statistics.median(timings)
                    print(f"{heap:7d} {case:<13} {name:<12} {median:10.3f} "
                          f"{min(timings):9.3f} {max(timings):9.3f} "
                          f"{str(gc) if gc is not None else '-':>8} "
                          f"{str(reserved) if reserved is not None else '-':>11} "
                          f"{str(size) if size is not None else '-':>10}", flush=True)
                    records.append(dict(heap_words=heap, workload=case, mode=name,
                                        median_ms=median, min_ms=min(timings), max_ms=max(timings),
                                        gc_collections=gc, gc_reserved_bytes=reserved, executable_bytes=size,
                                        generate_ms=None if gen_time is None else gen_time * 1000,
                                        link_ms=None if link_time is None else link_time * 1000,
                                        samples_ms=";".join(f"{n:.6f}" for n in timings),
                                        word_bytes=widths["native"].decode(),
                                        output_sha256=hashlib.sha256(expected).hexdigest()))
    if args.csv:
        with args.csv.open("w", newline="", encoding="utf-8") as file:
            writer = csv.DictWriter(file, records[0])
            writer.writeheader()
            writer.writerows(records)
    print("All benchmark outputs match the interpreter.", flush=True)


if __name__ == "__main__":
    main()
