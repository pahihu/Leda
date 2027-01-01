#!/usr/bin/env python3
"""Independent exhaustive domain-projection and labeling oracle.
Run from Test/, passing lc or native-run.sh and its usual environment."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(63170)
libs = ("std", "clp-fd", "clp-fd-global", "clp-fd-cardinality",
        "clp-fd-expr", "clp-fd-graph", "clp-fd-nonlinear")
src = [f'include "{lib}.led";' for lib in libs]
src += ["var s : FDStore; a,b,c,d,e : FDInt; vars : FDVars;", "begin"]
names = "abcde"
expected = []
models = 64
assignments = 0


def linked(vals, cl):
    result = "NIL"
    for v in reversed(vals):
        result = f"{cl}({v},{result})"
    return result


def view(spec):
    i, off = spec
    return f"{names[i]}+({off})"


def valspec(values, spec):
    i, off = spec
    return values[i] + off


def rem(a, b):
    r = a - int(a / b) * b
    return r + b if r < 0 else r


for case in range(models):
    kind = case // 16
    domains = [sorted(rng.sample(range(-1, 4), rng.randint(1, 4)))
               for _ in names]
    if case % 4 == 1:
        domains = [[0, 1, 2, 3] for _ in names]
    inputs = [(0, 0), (1, 0), (2, 0)]
    if case % 4 == 0:
        inputs[-1] = (1, rng.choice([-1, 0, 1]))
    args = linked([view(x) for x in inputs], "FDVars")
    if kind == 0:
        keys = [0, 1, 2]
        low = [rng.randrange(2) for _ in keys]
        high = [rng.randint(l, 4) for l in low]
        goal = f"fdCardinalityBounds(s,{args},{linked(keys,'FDValue')}," \
               f"{linked(low,'FDValue')},{linked(high,'FDValue')})"

        def accepts(base):
            v = [valspec(base, spec) for spec in inputs]
            return all(x in keys for x in v) and all(
                l <= v.count(k) <= h for k, l, h in zip(keys, low, high))
    elif kind == 1:
        keys = [1, 2]
        counts = [(3, 0), (4, 0)]
        if case % 4 == 2:
            counts[1] = (0, rng.choice([-1, 0, 1]))
        if case % 4 == 3:
            counts[1] = (3, rng.choice([-1, 0, 1]))
        domains[:3] = [sorted(rng.sample(range(0, 4), rng.randint(1, 4)))
                       for _ in range(3)]
        if case % 4 == 1:
            domains[:3] = [[1, 2]] * 3
            domains[3:] = [[0, 2, 3], [0, 1, 3]]
        goal = f"fdCardinalityVars(s,{args},{linked(keys,'FDValue')}," \
               f"{linked([view(x) for x in counts],'FDVars')})"

        def accepts(base):
            v = [valspec(base, spec) for spec in inputs]
            return all(x in keys for x in v) and all(
                v.count(k) == valspec(base, spec) for k, spec in zip(keys, counts))
    elif kind == 2:
        states = [-3, 0, 5]
        transitions = {(state, sym): rng.choice(states)
                       for state in states for sym in range(-2, 5)
                       if rng.randrange(4)}
        finals = rng.sample(states, rng.randint(1, 3))
        trans = linked([f"{a},{b},{c}" for (a, b), c in transitions.items()],
                       "FDTransition")
        goal = f"fdRegular(s,{args},-3,{linked(finals,'FDValue')},{trans})"

        def accepts(base):
            state = -3
            for spec in inputs:
                state = transitions.get((state, valspec(base, spec)))
                if state is None:
                    return False
            return state in finals
    else:
        op = case % 4
        a, b, c = inputs
        x, y, z = [f"fdNonlinear({view(spec)})" for spec in inputs]
        dest = "fdNonlinear(d)"
        truth = case % 2 == 0
        truth_spec = (1, 0) if case % 4 == 0 else (4, 0)
        if op == 0:
            expr = f"({x}.square()+{y}*{z})"
        elif op == 1:
            expr = f"(({x}-{y})/{z})"
        elif op == 2:
            expr = f"({x}.remainder({y})+{z})"
        else:
            expr = f"(({x}+{y})*({z}-{x}))"
        rel = rng.choice([-2, -1, 0, 1, 2, 3])
        goal = (f"{expr}.reify({dest},{rel},{view(truth_spec)})"
                if truth else f"{expr}.post({dest},{rel})")

        def accepts(base):
            a, b, c = [valspec(base, spec) for spec in inputs]
            if op == 0:
                v = a*a + b*c
            elif op == 1:
                if not c:
                    return False
                v = int((a-b)/c)
            elif op == 2:
                if not b:
                    return False
                v = rem(a, b) + c
            else:
                v = (a+b)*(c-a)
            d = base[3]
            ok = {-2: v < d, -1: v <= d, 0: v == d, 1: v >= d,
                  2: v > d, 3: v != d}[rel]
            return valspec(base, truth_spec) == int(ok) if truth else ok

    solutions = [base for base in itertools.product(*domains) if accepts(base)]
    assignments += len(solutions)
    if solutions:
        projections = [" or ".join(map(str, sorted({v[i] for v in solutions})))
                       for i in range(len(names))]
        expected.append(f"model {case} domains " + " : ".join(projections))
    for base in solutions:
        expected.append(f"model {case} solution " + " ".join(map(str, base)))
    src.append("s := newFDStore();")
    for name, dom in zip(names, domains):
        src.append(f"{name} := fdFromValues(s,{linked(dom,'FDValue')});")
    src.append(f"vars := {linked(names,'FDVars')};")
    domain_expr = ' + " : " + '.join(f"{name}.asString()" for name in names)
    solution_expr = ' + " " + '.join(f"{name}.value()" for name in names)
    src += [f"for {goal} do begin",
            f'print("model {case} domains " + {domain_expr} + "\\n");',
            f"for fdLabel(s,vars,true,false) do",
            f'print("model {case} solution " + {solution_expr} + "\\n");',
            "end;",
            f'if defined(s.hooks) then print("model {case} residual hook\\n");']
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
print(f"{models} exhaustive propagation/labeling models ({assignments} assignments): PASS")
