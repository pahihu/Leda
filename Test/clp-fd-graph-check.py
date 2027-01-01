#!/usr/bin/env python3
"""Exhaustive oracle for graph, flow, nonlinear and scheduling constraints.
Run from Test/, passing lc or native-run.sh and its usual environment."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(34917)
src = [f'include "{lib}.led";' for lib in (
    "std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-graph",
    "clp-fd-nonlinear", "clp-fd-schedule")]
src += ["var s : FDStore; a,b,c,d : FDInt; vars : FDVars;", "begin"]
names = "abcd"
expected = []


def linked(vals, cl):
    result = "NIL"
    for v in reversed(vals):
        result = f"{cl}({v},{result})"
    return result


def circuit(seq, optional):
    n = len(seq)
    if sorted(seq) != list(range(1, n + 1)):
        return False
    active = {i for i in range(1, n + 1) if seq[i-1] != i}
    if not optional:
        active = set(range(1, n + 1))
    if not active:
        return optional
    start = min(active)
    seen, node = set(), start
    while node not in seen:
        seen.add(node)
        node = seq[node - 1]
    return node == start and seen == active


for case in range(60):
    kind = case // 12
    views = [(i, 0) for i in range(4)]
    if case % 3 == 0:
        views[3] = (1, rng.choice([-1, 0, 1]))
    domain_range = range(0, 6) if kind in (0, 2) else range(-2, 4)
    domains = [sorted(rng.sample(domain_range, rng.randint(1, 4))) for _ in names]
    if case % 6 == 1:
        domains = [[1, 2, 3, 4] if kind in (0, 2) else [0, 1, 2] for _ in names]
    src.append("s := newFDStore();")
    for name, dom in zip(names, domains):
        src.append(f"{name} := fdFromValues(s,{linked(dom,'FDValue')});")
    src.append(f"vars := {linked(names,'FDVars')};")
    argv = linked([f"{names[i]}+({off})" for i, off in views], "FDVars")
    if kind == 0:
        optional = case % 2 == 0
        goal = f'fd{"Subcircuit" if optional else "Circuit"}(s,{argv})'

        def accepts(values):
            return circuit(values, optional)
    elif kind == 1:
        transitions = {(state, sym): rng.randrange(3)
                       for state in range(3) for sym in range(-2, 4)
                       if rng.randrange(4)}
        finals = rng.sample(range(3), rng.randint(1, 3))
        trans = linked([f"{a},{b},{c}" for (a, b), c in transitions.items()],
                       "FDTransition")
        goal = f"fdRegular(s,{argv},0,{linked(finals,'FDValue')},{trans})"

        def accepts(values):
            state = 0
            for v in values:
                state = transitions.get((state, v))
                if state is None:
                    return False
            return state in finals
    elif kind == 2:
        keys = [1, 2, 3, 4]
        draws = rng.choices(keys, k=4)
        counts = [draws.count(k) for k in keys]
        goal = f"fdCardinality(s,{argv},{linked(keys,'FDValue')},{linked(counts,'FDValue')})"

        def accepts(values):
            return [values.count(k) for k in keys] == counts
    elif kind == 3:
        op = case % 3
        lhs = f"fdNonlinear({names[views[0][0]]}+({views[0][1]}))"
        rhs = f"fdNonlinear({names[views[1][0]]}+({views[1][1]}))"
        dest = f"fdNonlinear({names[views[2][0]]}+({views[2][1]}))"
        expr = f"({lhs}*{rhs})" if op == 0 else (
            f"({lhs}/{rhs})" if op == 1 else f"{lhs}.remainder({rhs})")
        truth = case % 2 == 0
        goal = (f"{expr}.reify({dest},0,{names[views[3][0]]}+({views[3][1]}))"
                if truth else f"{expr}.post({dest},0)")

        def accepts(values):
            a, b, c, t = values
            if op and not b:
                return False
            if op == 0:
                result = a*b
            elif op == 1:
                result = int(a/b)
            else:
                result = a-int(a/b)*b
                if result < 0:  # std.led's integer remainder convention
                    result += b
            return t == int(result == c) if truth else result == c
    else:
        durations = [rng.randrange(4) for _ in views]
        demands = [rng.randrange(4) for _ in views]
        cap = rng.randrange(5)
        tasks = linked([f"{names[i]}+({off}),{dur},{dem}"
                        for (i, off), dur, dem in zip(views, durations, demands)], "FDTask")
        goal = f"fdCumulative(s,{tasks},{cap})"

        def accepts(values):
            return all(sum(dem for start, dur, dem in zip(values, durations, demands)
                           if start <= t < start+dur) <= cap for t in range(-4, 9))

    for base in itertools.product(*domains):
        if accepts(tuple(base[i]+off for i, off in views)):
            expected.append(f"model {case} " + " ".join(map(str, base)))
    src += [f"for {goal} & fdLabel(s,vars,true,false) do",
            f'print("model {case} " + a.value() + " " + b.value() + " " + c.value() + " " + d.value() + "\\n");',
            f'if defined(s.hooks) then print("model {case} residual hook\\n");']
src.append("end;")
with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
    f.write("\n".join(src) + "\n")
    path = pathlib.Path(f.name)
try:
    proc = subprocess.run(sys.argv[1:] + ["--clp", "-s", "10000", "-m", "100000", str(path)],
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
print(f"60 exhaustive graph/flow/nonlinear/scheduling models ({len(expected)} assignments): PASS")
