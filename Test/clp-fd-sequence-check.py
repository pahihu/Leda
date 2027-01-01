#!/usr/bin/env python3
"""Independent SCC deletion, energetic bounds and sequence setup oracles.

Run from Test/, passing lc or native-run.sh and its usual environment.
"""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(96247)
header = [f'include "{lib}.led";' for lib in (
    "std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule",
    "clp-fd-graph", "clp-fd-sequence")]


def linked(values, cls):
    result = "NIL"
    for value in reversed(list(values)):
        result = f"{cls}({value},{result})"
    return result


def run(body):
    with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
        f.write("\n".join(header + body + ["end;"]) + "\n")
        path = pathlib.Path(f.name)
    try:
        proc = subprocess.run(sys.argv[1:] + ["--clp", "-s", "16000",
                              "-m", "100000", str(path)], text=True, capture_output=True)
        if proc.returncode or "execution ended normally" not in proc.stdout:
            raise RuntimeError(proc.stdout + proc.stderr)
        return [s for s in proc.stdout.splitlines()
                if s and s not in ("parse ok, starting execution", "execution ended normally")]
    finally:
        path.unlink()


# Compute reachability by explicit worklists, independently of Kosaraju.
def reachable(arcs, root, mapping):
    todo = [root]
    seen = {root}
    while todo:
        for j in arcs[todo.pop()]:
            v = mapping[j]
            if v not in seen:
                seen.add(v)
                todo.append(v)
    return seen


body = ["var arcs : array[FDValue]; mapping : array[integer];",
        "    cache,parent : FDSCCState; i,j : integer; line : string;", "begin"]
expected = []
scc_checks = 0
for case in range(32):
    n = rng.randrange(2, 9)
    edges = [set(j for j in range(n) if rng.random() < 0.45) for i in range(n)]
    mapping = list(range(n))
    body += [f"arcs := newArray[FDValue](1,{n}); cache := NIL; mapping := NIL;"]
    for step in range(5):
        if step == 1:
            body.append("parent := cache;")
            parent_edges = [set(row) for row in edges]
        if step == 3:
            # Sibling probe: restore the immutable parent snapshot,
            # then delete a different set of edges.
            body.append("cache := parent;")
            edges = [set(row) for row in parent_edges]
        if step:
            for row in edges:
                row.difference_update(j for j in list(row) if rng.random() < 0.3)
        if step == 4:
            rng.shuffle(mapping)
            body.append(f"mapping := newArray[integer](1,{n});")
            for j, v in enumerate(mapping):
                body.append(f"mapping.atPut({j+1},{v+1});")
        for i, row in enumerate(edges):
            body.append(f"arcs.atPut({i+1},{linked(sorted(v+1 for v in row),'FDValue')});")
        body += [f"cache := fdSCCUpdate(arcs,{n},mapping,cache);",
                 f'line := "scc {case} {step} ";',
                 f"for i := 1 to {n} do for j := 1 to {n} do",
                 'if cache.labels.at(i) = cache.labels.at(j) then line := line+"1" else line := line+"0";',
                 'print(line+"\\n");']
        reach = [reachable(edges, i, mapping) for i in range(n)]
        expected.append(f"scc {case} {step} " +
                        "".join("1" if j in reach[i] and i in reach[j] else "0"
                                for i in range(n) for j in range(n)))
        scc_checks += 1
actual = run(body)
if actual != expected:
    raise AssertionError(f"SCC mismatch: {next(((a,b) for a,b in itertools.zip_longest(actual,expected) if a!=b),None)}")
print(f"{scc_checks} SCC snapshots (deletions, siblings and remapping): PASS", flush=True)


# Exact feasible integer schedules; every returned scratch bound must
# contain all supported values (the relaxation may keep extra values).
body = ["var energy,p : FDEnergyTask; line : string;", "begin"]
projections = []
for case in range(64):
    cap = rng.randrange(1, 5)
    tasks = []
    for _ in range(rng.randrange(2, 6)):
        a = rng.randrange(-3, 5)
        tasks.append((a, a+rng.randrange(0, 4), rng.randrange(1, 5), rng.randrange(1, cap+1)))
    legal = [starts for starts in itertools.product(*(range(a,b+1) for a,b,_,_ in tasks))
             if all(sum(q for st,(_,_,d,q) in zip(starts,tasks) if st <= t < st+d) <= cap
                    for t in range(-3, 13))]
    projections.append(legal)
    body += [f"energy := {linked((','.join(map(str,t)) for t in tasks),'FDEnergyTask')};",
             f'line := "energy {case}";',
             f"if fdTimeTableEdgeBounds(energy,{cap}) then begin",
             "p := energy; while defined(p) do begin",
             'line := line+" "+p.earliest+" "+p.latest; p := p.next;',
             "end; end;",
             'print(line+"\\n");']
actual = run(body)
assert len(actual) == len(projections)
for case, (line, supported) in enumerate(zip(actual, projections)):
    fields = line.split()
    assert fields[:2] == ["energy", str(case)]
    bounds = list(map(int, fields[2:]))
    if supported:
        assert len(bounds) == 2*len(supported[0]), (case, line, supported)
        assert all(all(bounds[2*i] <= st <= bounds[2*i+1] for i,st in enumerate(assignment))
                   for assignment in supported), (case, line, supported)
print(f"{len(projections)} energetic bound models: PASS", flush=True)


# Enumerate raw cell assignments, and check the actual successor path.
# Affine aliases can relate starts, successor indices, or both.
names = "abcdefg"
body = ["var s : FDStore; a,b,c,d,e,f,g : FDInt; vars : FDVars;", "begin"]
expected = []


def val(view, base):
    i, off = view
    return base[i] + off


def expr(view):
    i, off = view
    return f"{names[i]}+({off})"


def legal_sequence(starts, successors, durations, delays):
    n = len(successors)
    if sorted(successors) != list(range(1, n+1)):
        return False
    seen = {1}
    i = successors[0]
    while i != 1 and i not in seen:
        seen.add(i)
        j = successors[i-1]
        if j != 1 and (i,j) not in delays:
            return False
        if j != 1 and starts[i-2] + durations[i-2] + delays[i,j] > starts[j-2]:
            return False
        i = j
    return i == 1 and len(seen) == n


models = 48
for case in range(models):
    k = 2 if case % 4 else 3
    n = k+1
    nvars = 2*k+1
    domains = [sorted(rng.sample(range(-1,5),rng.randrange(1,4))) for _ in range(k)] + [
        sorted(rng.sample(range(1,n+1),rng.randrange(1,n+1))) for _ in range(n)]
    starts = [(i,0) for i in range(k)]
    successors = [(k+i,0) for i in range(n)]
    durations = [rng.randrange(3) for _ in range(k)]
    delays = {(i,j):rng.randrange(3) for i in range(2,n+1) for j in range(2,n+1)
              if i!=j and rng.randrange(5)}
    if case % 6 == 1:
        domains = [[0,1,2,3] for _ in range(k)] + [list(range(1,n+1)) for _ in range(n)]
    if case % 5 == 0:
        starts[-1] = (0,rng.choice([-1,1,2]))
    if case % 7 == 0:
        successors[-1] = (0, rng.choice([0,1,2]))
    if case % 9 == 0:
        successors[1] = (k,rng.choice([-1,1]))
    for base in itertools.product(*domains):
        st = [val(x,base) for x in starts]
        su = [val(x,base) for x in successors]
        if legal_sequence(st,su,durations,delays):
            expected.append(f"model {case} " + " ".join(map(str,base)))
    body.append("s := newFDStore();")
    for name, dom in zip(names, domains):
        body.append(f"{name} := fdFromValues(s,{linked(dom,'FDValue')});")
    body.append(f"vars := {linked(names[:nvars],'FDVars')};")
    setup = linked((f"{i},{j},{d}" for (i,j),d in delays.items()),"FDSetupArc")
    goal = f"fdSequenceSetup(s,{linked(map(expr,starts),'FDVars')},{linked(durations,'FDValue')},{linked(map(expr,successors),'FDVars')},{setup})"
    output = ' + " " + '.join(f"{name}.value()" for name in names[:nvars])
    body += [f"for {goal} & fdLabel(s,vars,true,false) do",
             f'print("model {case} "+{output}+"\\n");',
             f'if defined(s.hooks) then print("hook leak {case}\\n");']
    for name,dom in zip(names,domains):
        body.append(f'if {name}.size() <> {len(dom)} then print("domain leak {case} {name}\\n");')
actual = run(body)
if sorted(actual) != sorted(expected):
    raise AssertionError(f"sequence mismatch: missing {set(expected)-set(actual)}, extra {set(actual)-set(expected)}")
print(f"{models} sequence models ({len(expected)} assignments): PASS", flush=True)

# Optional sequence: independently enumerate assignments, including
# non-Boolean raw flag values, shared flags and affine successor aliases.
names = "abcdefghij"
body = ["var s : FDStore; a,b,c,d,e,f,g,h,i,j : FDInt; vars : FDVars;", "begin"]
expected = []
models = 36
for case in range(models):
    k = 2 if case % 5 else 3
    n = k+1
    nvars = 3*k+1
    domains = [sorted(rng.sample(range(0,4),rng.randrange(1,4))) for _ in range(k)] + [
        sorted(rng.sample(range(1,n+1),rng.randrange(1,n+1))) for _ in range(n)] + [
        sorted(rng.sample(range(0,3),rng.randrange(1,4))) for _ in range(k)]
    starts = [(i,0) for i in range(k)]
    successors = [(k+i,0) for i in range(n)]
    flags = [(k+n+i,0) for i in range(k)]
    durations = [rng.randrange(3) for _ in range(k)]
    delays = {(i,j):rng.randrange(3) for i in range(2,n+1) for j in range(2,n+1)
              if i!=j and rng.randrange(5)}
    if case % 6 == 1:
        domains = [[0,1,2] for _ in range(k)] + [list(range(1,n+1)) for _ in range(n)] + [[0,1] for _ in range(k)]
    if case % 7 == 0:
        flags[-1] = None  # mandatory
    if case % 5 == 2:
        flags[-1] = (k+n,0)  # shared flag
    if case % 5 == 3:
        flags[0] = (k+1,-1)  # successor of first job aliases presence
    if case % 5 == 4:
        starts[-1] = (0,1)
    for base in itertools.product(*domains):
        st = [val(x,base) for x in starts]
        su = [val(x,base) for x in successors]
        present = [1 if x is None else val(x,base) for x in flags]
        if sorted(su) != list(range(1,n+1)):
            continue
        if any(p not in (0,1) or (p == 0) != (su[i-1] == i)
               for i,p in enumerate(present,2)):
            continue
        seen = {1}
        i = su[0]
        valid = True
        while i not in seen:
            seen.add(i)
            j = su[i-1]
            if j != 1 and ((i,j) not in delays or st[i-2]+durations[i-2]+delays[i,j]>st[j-2]):
                valid = False
                break
            i = j
        if valid and i == 1 and seen == {1} | {i for i,p in enumerate(present,2) if p}:
            expected.append(f"optional {case} " + " ".join(map(str,base)))
    body.append("s := newFDStore();")
    for name, dom in zip(names, domains):
        body.append(f"{name} := fdFromValues(s,{linked(dom,'FDValue')});")
    body.append(f"vars := {linked(names[:nvars],'FDVars')};")
    setup = linked((f"{i},{j},{d}" for (i,j),d in delays.items()),"FDSetupArc")
    presence = linked(("NIL" if x is None else expr(x) for x in flags),"FDVars")
    goal = f"fdSequenceSetupOptional(s,{linked(map(expr,starts),'FDVars')},{linked(durations,'FDValue')},{linked(map(expr,successors),'FDVars')},{presence},{setup})"
    output = ' + " " + '.join(f"{name}.value()" for name in names[:nvars])
    body += [f"for {goal} & fdLabel(s,vars,true,false) do",
             f'print("optional {case} "+{output}+"\\n");',
             f'if defined(s.hooks) then print("hook leak {case}\\n");']
    for name,dom in zip(names,domains):
        body.append(f'if {name}.size() <> {len(dom)} then print("domain leak {case} {name}\\n");')
actual = run(body)
if sorted(actual) != sorted(expected):
    raise AssertionError(f"optional sequence mismatch: missing {set(expected)-set(actual)}, extra {set(actual)-set(expected)}")
print(f"{models} optional sequence models ({len(expected)} assignments): PASS", flush=True)
