#!/usr/bin/env python3
"""Exhaustive independent variable-capacity/explicit-end scheduling oracle."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

flex_search = len(sys.argv) > 1 and sys.argv[1] == "--flex-search"
runner = sys.argv[2:] if flex_search else sys.argv[1:]
rng = random.Random(72917)
names = "abcde"
src = [f'include "{lib}.led";' for lib in
       ("std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule")]
if flex_search:
    src += ['include "clp-fd-search.led";', 'include "clp-fd-flex-search.led";']
src += ["var s : FDStore; a,b,c,d,e,capacity : FDInt; vars : FDVars;",
        "    jobs : FDResourceTask;", "begin"]
expected = []


def linked(vals, cls):
    result = "NIL"
    for item in reversed(vals):
        result = f"{cls}({item},{result})"
    return result


def view(spec):
    i, off = spec
    return f"fdInt(s,({off}),({off}))" if i is None else f"{names[i]}+({off})"


def actual(spec, base):
    i, off = spec
    return off if i is None else base[i] + off


def legal(tasks, capacity, base):
    cap = actual(capacity, base)
    if cap < 0:
        return False
    active = []
    for st, du, de, pr, en in tasks:
        start, duration, demand = (actual(x, base) for x in (st, du, de))
        present = 1 if pr is None else actual(pr, base)
        if duration < 0 or demand < 0 or present not in (0, 1):
            return False
        if present:
            if en is not None and actual(en, base) != start + duration:
                return False
            active.append((start, duration, demand))
    return all(sum(h for s, d, h in active if s <= t < s+d) <= cap
               for t in {s for s,d,h in active if d>0})


def variable():
    return (rng.randrange(len(names)), rng.randint(-1, 1))


def field(maximum):
    return variable() if rng.randrange(3) else (None, rng.randrange(maximum+1))


models = 90
for case in range(models):
    domains = [sorted(rng.sample(range(-1, 4), rng.randint(1, 4))) for _ in names]
    if case % 4 == 0:
        domains = [[0, 1, 2] for _ in names]
    cap = field(4)
    tasks = [(field(3), field(3), field(3),
              None if rng.randrange(3) == 0 else field(1),
              None if rng.randrange(3) == 0 else field(4))
             for _ in range(rng.randint(1, 3))]
    if case % 6 == 0:
        tasks = [((0, 0), (1, 0), (None, 1), (2, 0), (3, 0)),
                 ((None, 0), (None, 2), (None, 1), None, None)]
        cap = (4, 0)
    if 72 <= case < 84:
        # A wide raw cell crosses the candidate threshold; enumerate
        # only small auxiliary domains to keep the independent oracle cheap.
        domains = [list(range(-2,67)), [0,1,2], [0,1], [0], [1,2]]
        k = (case-72) % 6
        cap = (None,2)
        fixed = ((None,30),(None,3),(None,2),None,None)
        if k == 0:
            tasks = [((0,0),(1,1),(None,1),None,None),fixed]
        elif k == 1:
            tasks = [((0,0),(None,2),(None,2),(2,0),(0,2)),fixed]
        elif k == 2:
            tasks = [((None,0),(0,0),(None,1),None,None),fixed]
        elif k == 3:
            tasks = [((None,30),(None,3),(0,0),None,None),fixed]
            cap = (None,65)
        elif k == 4:
            tasks = [((None,30),(None,3),(1,1),None,None),fixed]
            cap = (0,0)
        else:
            tasks = [((0,0),(None,2),(None,1),None,None),
                     ((0,1 if case == 77 else 2),(None,2),(None,2),None,None)]
    if case >= 84:
        # Force the projected wide path with within-activity aliases,
        # explicit ends, and a narrow independent auxiliary product.
        domains = [list(range(-3,68)), [0,1,2], [0,1], [0], [1,2]]
        cap = (None,2)
        blocker = ((None,30),(None,3),(None,2),None,None)
        k = case-84
        if k == 0:
            tasks = [((0,0),(0,-1),(None,1),None,(None,65))]
        elif k == 1:
            tasks = [((0,0),(None,2),(None,2),None,(0,2)),blocker]
        elif k == 2:
            cap = (None,5)
            tasks = [((None,0),(0,0),(0,1),None,(0,0))]
        elif k == 3:
            tasks = [((None,0),(0,0),(0,1),(0,0),(None,2))]
        elif k == 4:
            cap = (0,0)
            tasks = [((None,0),(0,0),(None,1),None,(0,0)),blocker]
        else:
            tasks = [((0,0),(1,0),(2,0),None,(1,1))]
    args = [",".join("NIL" if x is None else view(x) for x in task) for task in tasks]
    goal = f'fdCumulativeResource(s,{linked(args,"FDResourceTask")},{view(cap)})'
    for base in itertools.product(*domains):
        if legal(tasks, cap, base):
            expected.append(f"model {case} solution " + " ".join(map(str, base)))
    src.append("s := newFDStore();")
    for name, dom in zip(names, domains):
        src.append(f"{name} := fdFromValues(s,{linked(dom,'FDValue')});")
    src.append(f"vars := {linked(names,'FDVars')};")
    output = ' + " " + '.join(f"{name}.value()" for name in names)
    search = "fdLabel(s,vars,true,false)"
    if flex_search:
        src += [f'jobs := {linked(args,"FDResourceTask")};', f"capacity := {view(cap)};"]
        goal = "fdCumulativeResource(s,jobs,capacity)"
        search = "fdFlexibleScheduleLabel(s,vars,FDSearchFlexResource(jobs,capacity,NIL))"
    src += [f"for {goal} & {search} do",
            f'print("model {case} solution " + {output} + "\\n");',
            f'if defined(s.hooks) then print("model {case} residual hook\\n");']
    for name, dom in zip(names, domains):
        src.append(f'if {name}.size() <> {len(dom)} then print("model {case} restored size {name}\\n");')
src.append("end;")
with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
    f.write("\n".join(src) + "\n")
    path = pathlib.Path(f.name)
try:
    proc = subprocess.run(runner + ["--clp", "-s", "16000", "-m", "100000", str(path)],
                          text=True, capture_output=True)
    if proc.returncode or "execution ended normally" not in proc.stdout:
        sys.stderr.write(proc.stdout + proc.stderr)
        sys.exit(1)
finally:
    path.unlink()
actual = [line for line in proc.stdout.splitlines() if line.startswith("model ")]
if sorted(actual) != sorted(expected):
    import difflib
    sys.stderr.write("\n".join(difflib.unified_diff(sorted(expected), sorted(actual),
                                                  fromfile="oracle", tofile="Leda")) + "\n")
    sys.exit(1)
kind = "flexible search" if flex_search else "resource activities"
print(f"{models} exhaustive {kind} ({len(expected)} assignments): PASS")
