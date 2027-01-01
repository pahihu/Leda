#!/usr/bin/env python3
"""Compare propagation-only workloads; run from Test with lc or native-run.
Timing includes frontend/compilation when the supplied command does."""
import os
import pathlib
import subprocess
import sys
import tempfile
import time

header = [f'include "{lib}.led";' for lib in
          ("std", "clp-fd", "clp-fd-global", "clp-fd-expr",
           "clp-fd-schedule", "clp-fd-graph")]
cases = [
    ("dense circuit", 10, "dense", 90),
    ("sparse circuit", 16, "sparse", 32),
    ("cumulative", 10, "schedule", 80),
    ("large cumulative", 6, "wide_schedule", 1200),
    ("wide flexible", 6, "wide_resource", 1200),
    ("energy sweep", 32, "energy", 32),
    ("energy sweep", 64, "energy", 64),
    ("partial sweep", 32, "partial", 32),
    ("partial sweep", 64, "partial", 64),
    ("partial sweep", 128, "partial", 128),
    ("partial sweep", 256, "partial", 256),
]
for label, n, kind, expected in cases:
    if os.environ.get("LEDA_BENCH_CASE", "") not in label:
        continue
    src = header + ["var s : FDStore; vars,q : FDVars; x : FDInt;",
                    "    tasks : FDTask; resources : FDResourceTask; energy,t : FDEnergyTask;",
                    "    fields,f : FDEnergyField; changed : boolean;",
                    "    i,total : integer;", "begin",
                    "    s := newFDStore();"]
    if kind == "dense":
        src += [f"for i := {n} downto 1 do vars := FDVars(fdInt(s,1,{n}),vars);"]
    elif kind == "sparse":
        for i in reversed(range(1, n+1)):
            a, b = (i-2) % n + 1, i % n + 1
            src += [f"vars := FDVars(fdFromValues(s,FDValue({a},FDValue({b},NIL))),vars);"]
    elif kind == "energy":
        # Distinct dates exercise the quadratic window sweep without
        # unary edge packing or per-value candidate propagation.
        src += [f"for i := 1 to {n} do energy := FDEnergyTask(i,i+20,3,1,energy);"]
    elif kind == "partial":
        # Distinct dates and a known feasible witness (start i). Isolate
        # the new common sweep, not unary packing or candidate probes.
        src += [f"for i := 1 to {n} do begin x := fdInt(s,i,i+20);",
                "fields := FDEnergyField(FDEnergyTask(i,i+20,3,1,NIL),x,NIL,NIL,NIL,fields); end;"]
    else:
        horizon = 199 if kind in ("wide_schedule", "wide_resource") else 7
        src += [f"for i := 1 to {n} do begin x := fdInt(s,0,{horizon});",
                "vars := FDVars(x,vars);"]
        if kind == "wide_resource":
            src += ["resources := FDResourceTask(x,fdInt(s,2,3),fdInt(s,1,2),NIL,NIL,resources); end;"]
        else:
            src += ["tasks := FDTask(x,3,1,tasks); end;"]
    if kind == "energy":
        src += ["if fdTimeTableEdgeBounds(energy,4) then begin total := 0; t := energy;",
                "while defined(t) do begin if t.earliest+20 = t.latest then total := total+1; t := t.next; end;",
                'print("domain values "+total+"\\n"); end;', "end;"]
    elif kind == "partial":
        src += ["changed := false; if fdEnergyLargePartial(fields,NIL,4,changed) then begin",
                "total := 0; f := fields; while defined(f) do begin",
                "if f.start.contains(f.range.earliest) then total := total+1; f := f.next; end;",
                'print("domain values "+total+"\\n"); end;', "end;"]
    else:
        goal = "fdCumulative(s,tasks,4)" if kind in ("schedule", "wide_schedule") else "fdCircuit(s,vars)"
        if kind == "wide_resource":
            goal = "fdCumulativeResource(s,resources,fdInt(s,4,4))"
        src += [f"if {goal} then begin total := 0; q := vars;",
                "while defined(q) do begin total := total+q.item.size(); q := q.next; end;",
                'print("domain values "+total+"\\n"); end;', "end;"]
    with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
        f.write("\n".join(src)+"\n")
        path = pathlib.Path(f.name)
    try:
        start = time.monotonic()
        result = subprocess.run(sys.argv[1:]+["--clp","-s","12000","-m","100000",str(path)],
                                capture_output=True, text=True, check=True)
        elapsed = time.monotonic()-start
        if f"domain values {expected}\n" not in result.stdout or "execution ended normally" not in result.stdout:
            raise RuntimeError(result.stdout+result.stderr)
        print(f"{label:16} {n:2} tasks/vertices  {expected:3} domain values  {elapsed:.3f}s", flush=True)
    finally:
        path.unlink()
