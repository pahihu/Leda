#!/usr/bin/env python3
"""Exhaustive oracle for bounds, reification, scheduling and optimization.

From Test/: python3 clp-fd-advanced-check.py ../platforms/linux/opt/lc -I../Lib
A native-run.sh command with its usual environment is also accepted.
"""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(12791)
source = [
    'include "std.led";',
    'include "clp-fd.led";',
    'include "clp-fd-global.led";',
    'include "clp-fd-expr.led";',
    'include "clp-fd-schedule.led";',
    'include "clp-fd-search.led";',
    'var s : FDStore; a,b,c : FDInt; vars : FDVars; best : integer;',
    'begin',
]
names = "abc"
expected = []
relations = {-2: lambda a, b: a < b, -1: lambda a, b: a <= b,
             0: lambda a, b: a == b, 1: lambda a, b: a >= b,
             2: lambda a, b: a > b, 3: lambda a, b: a != b}


def linked(items, cl):
    out = "NIL"
    for item in reversed(items):
        out = f"{cl}({item},{out})"
    return out


def expression(terms, bias):
    return "(" + "+".join(
        [f"fdConst(s,({bias}))"] +
        [f"(fdExpr({names[i]}).shift({o})*({k}))" for i, o, k in terms]
    ) + ")"


def evaluate(terms, bias, values):
    return bias + sum((values[i] + o) * k for i, o, k in terms)


for case in range(48):
    domains = [sorted(rng.sample(range(-2, 4), rng.randint(1, 4)))
               for _ in names]
    # Some truth values are affine aliases of variables in the expression.
    truth = (case % 3, 0) if case % 2 == 0 else None
    if truth is not None:
        domains[truth[0]] = [-1, 0, 1, 2]
    choices = list(itertools.product(*domains))
    source.append("s := newFDStore();")
    for name, domain in zip(names, domains):
        source.append(f"{name} := fdFromValues(s,{linked(domain, 'FDValue')});")
    source.append(f"vars := {linked(names, 'FDVars')};")
    if case < 30:
        p = [(rng.randrange(3), rng.randint(-1, 1), rng.randint(-3, 3))
             for _ in range(3)]
        q = [(rng.randrange(3), rng.randint(-1, 1), rng.randint(-3, 3))
             for _ in range(2)]
        u, v, rel = rng.randint(-3, 3), rng.randint(-3, 3), rng.choice(list(relations))
        lhs, rhs = expression(p, u), expression(q, v)
        if truth is None:
            goal = f"{lhs}.post({rhs},{rel})"
        else:
            goal = f"{lhs}.reify({rhs},{rel},{names[truth[0]]})"

        def accepts(values):
            r = relations[rel](evaluate(p, u, values), evaluate(q, v, values))
            return r if truth is None else values[truth[0]] == int(r)

    else:
        tasks = [(rng.randrange(3), rng.randint(-1, 1),
                  rng.randrange(4), rng.randrange(4)) for _ in range(4)]
        cap = rng.randrange(5)
        tasklist = "NIL"
        for i, offset, duration, demand in reversed(tasks):
            tasklist = f"FDTask({names[i]}+({offset}),{duration},{demand},{tasklist})"
        goal = f"fdCumulative(s,{tasklist},{cap})"

        def accepts(values):
            actual = [(values[i] + off, dur, dem) for i, off, dur, dem in tasks]
            return all(sum(dem for start, dur, dem in actual
                           if start <= t < start + dur) <= cap
                       for t in range(-4, 8))

    solutions = [values for values in choices if accepts(values)]
    caseprefix = f"model {case} "
    source.append(f'if {goal} then begin')
    source.append("for fdLabel(s,vars,true,false) do")
    source.append(f'print("{caseprefix}" + a.value() + " " + b.value() + " " + c.value() + "\\n");')
    # Non-mutating incumbent search should agree even when propagation
    # accepts a model with no feasible completion.
    for minimize, label, f in [(True, "min", min), (False, "max", max)]:
        source.append(f"best := fdBranchBoundValue(s,vars,c,{str(minimize).lower()});")
        source.append(f'if defined(best) then print("{caseprefix}{label} " + best + "\\n");')
        if solutions:
            expected.append(f"{caseprefix}{label} {f(x[2] for x in solutions)}")
    source.append("end;")
    expected.extend(caseprefix + " ".join(map(str, v)) for v in solutions)
source.append("end;")

with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
    f.write("\n".join(source) + "\n")
    path = pathlib.Path(f.name)
try:
    output = subprocess.run(sys.argv[1:] + ["--clp", "-s", "10000", "-m", "100000", str(path)],
                            text=True, capture_output=True, check=True).stdout
finally:
    path.unlink()
actual = [line for line in output.splitlines() if line.startswith("model ")]
if sorted(actual) != sorted(expected):
    import difflib
    sys.stderr.write("\n".join(difflib.unified_diff(sorted(expected), sorted(actual),
                                                  fromfile="oracle", tofile="Leda")) + "\n")
    sys.exit(1)
print("48 exhaustive expression/reification/scheduling/optimization models: PASS")
