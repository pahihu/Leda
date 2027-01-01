#!/usr/bin/env python3
"""Exhaustive solution and rollback oracle for strengthened circuits
and fixed, variable and optional cumulative scheduling.
Run from Test/, passing lc or native-run.sh and its usual environment."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(39173)
libs = ("std", "clp-fd", "clp-fd-global", "clp-fd-expr",
        "clp-fd-schedule", "clp-fd-graph")
src = [f'include "{lib}.led";' for lib in libs]
src += ["var s : FDStore; a,b,c,d,e : FDInt; vars : FDVars;", "begin"]
names = "abcde"
expected = []
models = 84
assignments = 0


def linked(vals, cl):
    result = "NIL"
    for v in reversed(vals):
        result = f"{cl}({v},{result})"
    return result


def view(spec):
    i, off = spec
    return f"fdInt(s,({off}),({off}))" if i is None else f"{names[i]}+({off})"


def actual(base, spec):
    i, off = spec
    return off if i is None else base[i] + off


def circuit(seq, optional):
    n = len(seq)
    if sorted(seq) != list(range(1, n+1)):
        return False
    active = {i for i in range(1, n+1) if seq[i-1] != i}
    if not optional:
        active = set(range(1, n+1))
    if not active:
        return optional
    start = min(active)
    node, seen = start, set()
    while node not in seen:
        seen.add(node)
        node = seq[node-1]
    return node == start and seen == active


def feasible(tasks, cap):
    # All times in these randomized instances are small; the focused
    # regression separately checks native-word overflow and zero length.
    if any(dur < 0 or dem < 0 or pres not in (0, 1)
           for _, dur, dem, pres in tasks):
        return False
    tasks = [(s, d, h) for s, d, h, p in tasks if p]
    return all(sum(h for s, d, h in tasks if s <= t < s+d) <= cap
               for t in range(-5, 12))


for case in range(models):
    domains = [sorted(rng.sample(range(-1, 4), rng.randint(1, 4)))
               for _ in names]
    if case % 5 == 1:
        domains = [[0, 1, 2] for _ in names]
    if case < 24:
        # Fixed durations, with affine start aliases and >half-capacity
        # cliques. Some models are disjunctive and others cumulative.
        cap = rng.randint(1, 4)
        tasks = [((rng.randrange(5), rng.randint(-1, 1)),
                  rng.randint(0, 4), rng.randint(0, cap+1))
                 for _ in range(rng.randint(2, 5))]
        goal = f"fdCumulative(s,{linked([f'{view(st)},{du},{de}' for st,du,de in tasks],'FDTask')},{cap})"

        def accepts(base):
            return feasible([(actual(base, st), du, de, 1)
                             for st, du, de in tasks], cap)
    elif case < 56:
        cap = rng.randrange(4)
        tasks = []
        for i in range(rng.randint(2, 4)):
            st = (rng.randrange(5), rng.randint(-1, 1))
            du = (rng.randrange(5), rng.randint(-1, 1)) if rng.randrange(2) else (None, rng.randrange(4))
            de = (rng.randrange(5), rng.randint(-1, 1)) if rng.randrange(2) else (None, rng.randrange(4))
            pr = None if rng.randrange(3) == 0 else (rng.randrange(5), rng.randint(-1, 1))
            tasks.append((st, du, de, pr))
        args = [f"{view(st)},{view(du)},{view(de)},{'NIL' if pr is None else view(pr)}"
                for st, du, de, pr in tasks]
        goal = f"fdCumulativeVars(s,{linked(args,'FDVarTask')},{cap})"

        def accepts(base):
            return feasible([(actual(base, st), actual(base, du), actual(base, de),
                              1 if pr is None else actual(base, pr))
                             for st, du, de, pr in tasks], cap)
    else:
        n = 4 if case % 2 == 0 else 5
        optional = case % 3 != 0
        domains = [sorted(rng.sample(range(0, n+2), rng.randint(1, 4))) for _ in names]
        if case % 5 == 1:
            domains = [list(range(1, n+1)) for _ in names]
        views = [(i, 0) for i in range(n)]
        if case % 4 == 0:
            views[-1] = (1, rng.randint(-1, 1))
        args = linked([view(x) for x in views], "FDVars")
        goal = f'fd{"Subcircuit" if optional else "Circuit"}(s,{args})'

        def accepts(base):
            return circuit([actual(base, x) for x in views], optional)

    solutions = [base for base in itertools.product(*domains) if accepts(base)]
    assignments += len(solutions)
    expected.extend(f"model {case} solution " + " ".join(map(str, base))
                    for base in solutions)
    src.append("s := newFDStore();")
    for name, dom in zip(names, domains):
        src.append(f"{name} := fdFromValues(s,{linked(dom,'FDValue')});")
    src.append(f"vars := {linked(names,'FDVars')};")
    solution_expr = ' + " " + '.join(f"{name}.value()" for name in names)
    src += [f"for {goal} & fdLabel(s,vars,true,false) do",
            f'print("model {case} solution " + {solution_expr} + "\\n");',
            f'if defined(s.hooks) then print("model {case} residual hook\\n");']
    # Untrailed domain changes on a failed or exhausted branch are bugs.
    for name, dom in zip(names, domains):
        src.append(f'if {name}.size() <> {len(dom)} then print("model {case} restored size {name}\\n");')
src.append("end;")
with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
    f.write("\n".join(src) + "\n")
    path = pathlib.Path(f.name)
try:
    proc = subprocess.run(sys.argv[1:] + ["--clp", "-s", "12000", "-m", "100000", str(path)],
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
print(f"{models} exhaustive flexible scheduling/circuit models ({assignments} assignments): PASS")
