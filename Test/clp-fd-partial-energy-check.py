#!/usr/bin/env python3
"""Independent window and feasible-assignment oracle (run from Test/)."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(89021)
body = [f'include "{lib}.led";' for lib in
        ("std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule")]
body += ["var s : FDStore; fields,f : FDEnergyField; cap : FDInt;",
         "    changed : boolean; i,j : integer; line : string;", "begin"]
models = []


def domain(values):
    out = "NIL"
    for v in reversed(values):
        out = f"FDValue({v},{out})"
    return f"fdFromValues(s,{out})"


def overlap(start, duration, low, high):
    return max(0, min(start + duration, high) - max(start, low))


def windows(tasks):
    points = {x for starts, durations, demands in tasks for x in
              (min(starts), max(starts), min(starts)+min(durations), max(starts)+min(durations))}
    pairs = set(itertools.product(points, points))
    # For one fixed boundary use the point where earliest and latest
    # execution give equal overlap. Exhaustively find those integer
    # balance coordinates in the task's small endpoint interval.
    for starts, durations, _ in tasks:
        a, b, d = min(starts), max(starts), min(durations)
        for l in points:
            for h in range(b+1, b+d+1):
                if a <= l < a+d and a+d-l == h-b:
                    pairs.add((l,h))
        for h in points:
            for l in range(a, a+d):
                if b < h <= b+d and a+d-l == h-b:
                    pairs.add((l,h))
    return sorted((l,h) for l,h in pairs if l < h)


def oracle(tasks, caps):
    # Enumerate independently supported values per window; combine
    # restrictions from the original immutable domains, not mutated cuts.
    actual = [[set(v) for v in t] for t in tasks]
    capacities = set(caps)
    for low, high in windows(tasks):
        ens = []
        combos = []
        for t in tasks:
            choices = [(s,d,q, overlap(s,d,low,high)*q)
                       for s,d,q in itertools.product(*t)]
            combos.append(choices)
            ens.append(min(v[3] for v in choices))
        width = high-low
        capacities &= {c for c in caps if width*c >= sum(ens)}
        if not capacities:
            return None
        for i, choices in enumerate(combos):
            remaining = width*max(caps)-sum(ens)+ens[i]
            supports = [v for v in choices if v[3] <= remaining]
            for j in range(3):
                actual[i][j] &= {v[j] for v in supports}
                if not actual[i][j]:
                    return None
    return actual, capacities


for case in range(144):
    n = rng.randrange(2, 5)
    tasks = []
    caps = sorted(rng.sample(range(1,5), rng.randrange(2,5)))
    for i in range(n):
        low = rng.randrange(-4,5)
        starts = sorted(rng.sample(range(low,low+4), rng.randrange(1,5)))
        ds = sorted(rng.sample(range(1,4), rng.randrange(1,4)))
        qs = sorted(rng.sample(range(1,max(caps)+1), rng.randrange(1,max(caps)+1)))
        tasks.append((starts,ds,qs))
    models.append((tasks,caps))
    body += ["s := newFDStore(); fields := NIL;", f"cap := {domain(caps)};"]
    for starts,ds,qs in reversed(tasks):
        sc,dc,qc = [domain(v) for v in (starts,ds,qs)]
        # Use a shifted raw start view in alternating instances.
        if case % 2:
            sc = f"({domain([x-7 for x in starts])}+7)"
        e = f"fdInt(s,{min(starts)+min(ds)},{max(starts)+max(ds)})"
        body.append(f"fields := FDEnergyField(FDEnergyTask({min(starts)},{max(starts)},{min(ds)},{min(qs)},NIL),"
                    f"{sc},{dc},{qc},{e},fields);")
    body += ["changed := false;", f'line := "model {case}";',
             f"if fdEnergyPartial(fields,cap,{max(caps)},changed) then begin",
             "f := fields;", "while defined(f) do begin",
             'line := line+" ";',
             'for i := -4 to 7 do if f.start.contains(i) then line := line+"1" else line := line+"0";',
             'line := line+" ";',
             'for i := 1 to 3 do if f.duration.contains(i) then line := line+"1" else line := line+"0";',
             'line := line+" ";',
             'for i := 1 to 4 do if f.demand.contains(i) then line := line+"1" else line := line+"0";',
             'line := line+" ";',
             'for i := -3 to 10 do if f.finish.contains(i) then line := line+"1" else line := line+"0";',
             "f := f.next; end;",
             'line := line+" ";',
             'for i := 1 to 4 do if cap.contains(i) then line := line+"1" else line := line+"0";',
             "end;", 'print(line+"\\n");']

with tempfile.NamedTemporaryFile(mode="w",suffix=".led",dir=".",delete=False) as f:
    f.write("\n".join(body+["end;"])+"\n")
    path=pathlib.Path(f.name)
try:
    proc=subprocess.run(sys.argv[1:]+["--clp","-s","18000","-m","100000",str(path)],
                        text=True,capture_output=True,check=True)
    if "execution ended normally" not in proc.stdout:
        raise RuntimeError(proc.stdout+proc.stderr)
finally:
    path.unlink()

rows=[line.split() for line in proc.stdout.splitlines() if line.startswith("model ")]
assert len(rows)==len(models)
removed=conflicts=feasible=0
for case,((tasks,caps),row) in enumerate(zip(models,rows)):
    assert row[:2]==["model",str(case)]
    expected=oracle(tasks,caps)
    if expected is None:
        assert len(row)==2,(case,tasks,caps,row)
        conflicts+=1
        continue
    assert len(row)==3+4*len(tasks),(case,tasks,caps,row)
    decode=lambda bits,lo: {lo+i for i,b in enumerate(bits) if b=="1"}
    actual=[[decode(row[2+4*i+j],(-4,1,1,-3)[j]) for j in range(4)]
            for i in range(len(tasks))]
    actual_caps=decode(row[-1],1)
    assert [a[:3] for a in actual]==expected[0] and actual_caps==expected[1],(case,tasks,caps,actual,expected)
    removed+=sum(len(v)-len(w) for t,a in zip(tasks,actual) for v,w in zip(t,a))+len(caps)-len(actual_caps)
    # Check every legal small schedule, including explicit finishes.
    # This is independent of the window relaxation and checks that
    # the explicit-finish ceiling cannot discard a feasible witness.
    found=False
    for choices in itertools.product(*(list(itertools.product(*t)) for t in tasks)):
        peak=max(sum(q for s,d,q in choices if s<=time<s+d)
                 for time in range(min(s for s,d,q in choices),max(s+d for s,d,q in choices)))
        for cap in caps:
            if peak<=cap:
                found=True
                assert cap in actual_caps
                assert all(s in a[0] and d in a[1] and q in a[2] and s+d in a[3]
                           for (s,d,q),a in zip(choices,actual)),(case,choices,cap,actual)
    feasible+=found
assert removed>0 and conflicts>0 and feasible>0
print(f"{len(models)} partial-energy models: {removed} removed field values, "
      f"{conflicts} window conflicts, {feasible} feasible models: PASS")
