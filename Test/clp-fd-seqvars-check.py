#!/usr/bin/env python3
"""Exhaustive tiny variable-setup and route-cost models (run from Test/)."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

search = "--sequence-search" in sys.argv
if search:
    sys.argv.remove("--sequence-search")
rng = random.Random(74019)
names = "a b c d e f g h j k".split()
body = [f'include "{lib}.led";' for lib in (
    "std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule",
    "clp-fd-graph", "clp-fd-sequence")]
if search:
    body += ['include "clp-fd-search.led";', 'include "clp-fd-sequence-search.led";']
body += ["var s : FDStore;", "    " + ",".join(names + ["z"]) + " : FDInt;",
         "    vars : FDVars;"]
if search:
    body += ["    route : FDSearchSequence;"]
body += ["begin"]


def linked(values, cls):
    result = "NIL"
    for v in reversed(list(values)):
        result = f"{cls}({v},{result})"
    return result


# Views are (raw index or None, offset or constant); None denotes a
# mandatory presence or disabled depot bound, not an integer constant.
def expr(view):
    if view is None:
        return "NIL"
    i, v = view
    if i is None:
        return f"fdInt(s,{v},{v})"
    return f"({names[i]}+({v}))" if v else names[i]


def evaluate(view, values):
    i, v = view
    return v if i is None else values[i] + v


expected = []
feasible_models = 0
for case in range(48):
    n = 2 if case % 3 == 0 else 3
    jobs = n - 1
    domains = [[0, 1, 2], [1, 2, 3], list(range(1, n+1)),
               list(range(1, n+1)), list(range(1, n+1)),
               [0, 1], [0, 1], [0, 1], [0, 1], [0, 1]]
    starts = [(i, 0) for i in range(jobs)]
    durations = [(5+i, 0) for i in range(jobs)]
    succ = [(2+i, 0) for i in range(n)]
    flags = [(7+i, 0) for i in range(jobs)]
    departure, deadline = (None, 0), (None, 4)
    delays = {(i, j): (None, rng.randrange(2))
              for i in range(1, n+1) for j in range(1, n+1) if i != j}
    if case % 4:
        # Some instances preserve the straightforward feasible baseline;
        # others combine arbitrary affine aliases and absent arcs.
        candidates = [(i, rng.choice((-1, 0, 1))) for i in range(len(names))]
        durations[0] = rng.choice(candidates)
        flags[-1] = rng.choice([None] + candidates)
        if jobs == 2 and case % 5 == 0:
            starts[1] = rng.choice(candidates)
        if case % 7 == 0:
            succ[-1] = rng.choice(candidates)
        if case % 6 == 0:
            departure = rng.choice([None] + candidates)
        if case % 5 == 0:
            deadline = rng.choice([None] + [(9, 3), (0, 2)])
        for edge in list(delays):
            if rng.random() < 0.18:
                del delays[edge]
            elif rng.random() < 0.5:
                delays[edge] = rng.choice(candidates)
    costs = [[0 if i == j else rng.randrange(1, 4)
              for j in range(n)] for i in range(n)]
    fields = starts + durations + succ + flags + [departure, deadline] + list(delays.values())
    used = sorted({v[0] for v in fields if v is not None and v[0] is not None})
    for i in range(len(names)):
        if i not in used:
            domains[i] = [domains[i][0]]
    solutions = []
    for values in itertools.product(*domains):
        val = lambda v: evaluate(v, values)
        path = [val(v) for v in succ]
        if sorted(path) != list(range(1, n+1)):
            continue
        if any(val(v) < 0 for v in durations + list(delays.values())):
            continue
        active = {i for i in range(2, n+1) if path[i-1] != i}
        if any((i in active) != (val(f) == 1) or val(f) not in (0, 1)
               for i, f in enumerate(flags, 2) if f is not None):
            continue
        if any(i not in active for i, f in enumerate(flags, 2) if f is None):
            continue
        if departure is not None and deadline is not None and val(departure) > val(deadline):
            continue
        route = set()
        j = path[0]
        while j != 1 and j not in route:
            route.add(j)
            j = path[j-1]
        if j != 1 or route != active:
            continue
        ok = True
        for i, j in enumerate(path, 1):
            if i == j:
                continue
            if (i, j) not in delays:
                ok = False
                break
            left = departure if i == 1 else starts[i-2]
            right = deadline if j == 1 else starts[j-2]
            if left is not None and right is not None:
                ready = val(left) + val(delays[i,j]) + (0 if i == 1 else val(durations[i-2]))
                if ready > val(right):
                    ok = False
                    break
        if ok:
            cost = sum(costs[i][j-1] for i, j in enumerate(path))
            solutions.append(f"model {case} " + " ".join(map(str, (*values, cost))))
    feasible_models += bool(solutions)
    expected += solutions
    body += ["s := newFDStore();"]
    for name, dom in zip(names, domains):
        body += [f"{name} := fdFromValues(s,{linked(dom,'FDValue')});"]
    body += [f"z := fdInt(s,0,{3*n});", f"vars := {linked(names,'FDVars')};"]
    arcs = linked((f"{i},{j},{expr(v)}" for (i,j), v in delays.items()), "FDSetupVarArc")
    lists = [linked(map(expr, fields), "FDVars") for fields in (starts, durations, succ, flags)]
    rows = linked((linked(row, "FDValue") for row in costs), "FDRows")
    if search:
        body += [f"route := FDSearchSequence({','.join(lists)},{arcs},{expr(departure)},{expr(deadline)},NIL);"]
        post = ("fdSequenceSetupVars(s,route.starts,route.durations,route.successors,"
                "route.presences,route.setups,route.departure,route.deadline) & "
                f"fdSequenceCost(s,route.successors,{rows},z)")
        body += [f"for {post} & fdVariableSequenceLabel(s,vars,route) do",
                 f'print("model {case} "+' + '+" "+'.join(f"{name}.value()" for name in names+["z"]) + '+"\\n");']
        # Check both directions and every tie against the independent oracle.
        for minimize in (True, False):
            tag = "min" if minimize else "max"
            if solutions:
                best = (min if minimize else max)(int(v.split()[-1]) for v in solutions)
                expected += [v.replace("model", tag, 1) for v in solutions if int(v.split()[-1]) == best]
            body += [f"for {post} & fdVariableSequenceBranchBound(s,vars,route,z,{str(minimize).lower()}) do",
                     f'print("{tag} {case} "+' + '+" "+'.join(f"{name}.value()" for name in names+["z"]) + '+"\\n");']
    else:
        body += [f"for fdSequenceSetupVars(s,{','.join(lists)},{arcs},{expr(departure)},{expr(deadline)}) &",
                 f"fdSequenceCost(s,{lists[2]},{rows},z) & fdLabel(s,vars,true,false) do",
                 f'print("model {case} "+' + '+" "+'.join(f"{name}.value()" for name in names+["z"]) + '+"\\n");']
    body += [f'if defined(s.hooks) then print("residual hook {case}\\n");',
             f'print("sizes {case} "+' + '+" "+'.join(f"{name}.size()" for name in names+["z"]) + '+"\\n");']
    expected.append(f"sizes {case} " + " ".join(map(str, [*map(len, domains), 3*n+1])))

with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
    f.write("\n".join(body + ["end;"]) + "\n")
    path = pathlib.Path(f.name)
try:
    proc = subprocess.run(sys.argv[1:] + ["--clp", "-s", "16000", "-m", "100000", str(path)],
                          text=True, capture_output=True)
    if proc.returncode or "execution ended normally" not in proc.stdout:
        raise RuntimeError(proc.stdout + proc.stderr)
    actual = [s for s in proc.stdout.splitlines()
              if s and s not in ("parse ok, starting execution", "execution ended normally")]
    if sorted(actual) != sorted(expected):
        raise AssertionError(f"mismatch: {next((p for p in itertools.zip_longest(sorted(actual),sorted(expected)) if p[0]!=p[1]),None)}")
finally:
    path.unlink()
kind = "assignment/optimum rows" if search else "solutions"
print(f"48 variable sequence and cost models, {feasible_models} feasible, {len(expected)-48} {kind}: PASS")
