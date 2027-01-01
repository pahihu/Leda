#!/usr/bin/env python3
"""Independent scalar oracle for joint selected-arc projection (run from Test/)."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

lc = sys.argv[1:]
word = int(subprocess.check_output(lc + ["--word-size"], text=True).strip())
M = -(1 << (word * 8 - 1))
H = -M - 1
rng = random.Random(16093)
names = ("x", "a", "b", "c")
body = [f'include "{lib}.led";' for lib in (
    "std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule",
    "clp-fd-graph", "clp-fd-sequence")]
body += ["var s : FDStore;", "x,a,b,c : FDInt;", "legs : FDSequenceLeg;",
         "out,expected : FDDomain;", "count,m,h : integer;",
         "begin", "m := fdDomainMinWord(); h := m-1; count := 0;"]

def wrap(v):
    return (v - M) % (-2*M) + M

def lit(v):
    if v < M + 2000:
        return f"(m+{v-M})"
    if v > H - 2000:
        return f"(h-{H-v})"
    return f"({v})"

def expr(v):
    if v is None:
        return "NIL"
    i, off = v
    if i is None:
        return f"fdInt(s,{lit(off)},{lit(off)})"
    return names[i] + "+" + lit(off) if off else names[i]

def linked(items, cls):
    result = "NIL"
    for item in reversed(list(items)):
        result = f"{cls}({item},{result})"
    return result

def values(v, domains, candidate):
    i, offset = v
    if i is None:
        return [offset]
    return sorted({wrap(q+offset) for q in ([candidate] if i == 0 else domains[i])})

def constant(q):
    return (None, q)

def candidate_ok(legs, domains, candidate, holes):
    ready = None
    for left, duration, delay, right, head in legs:
        if head:
            ready = None
        if left is None:
            ready = None
            continue
        starts = values(left, domains, candidate)
        if ready is not None:
            if holes:
                starts = [v for v in starts if v >= ready]
            elif ready <= starts[-1]:
                starts = [max(ready, starts[0])]
            else:
                starts = []
        if not starts:
            return False
        ready = starts[0]
        for field in (duration, delay):
            if field is not None:
                ds = [v for v in values(field, domains, candidate) if v >= 0]
                if not ds:
                    return False
                ready += ds[0]
                if ready > H:
                    return False
        if right is not None and ready > max(values(right, domains, candidate)):
            return False
    return True

def actual_ok(legs, assignment):
    def val(v):
        i, off = v
        return off if i is None else wrap(assignment[i] + off)
    for left, duration, delay, right, _ in legs:
        costs = [val(v) for v in (duration, delay) if v is not None]
        if any(v < 0 for v in costs):
            return False
        if left is None:
            continue
        ready = val(left) + sum(costs)
        if ready > H or right is not None and ready > val(right):
            return False
    return True

models = candidates = removed = survivors = conflicts = 0
for case in range(120):
    mode = case % 6
    domains = [sorted(rng.sample(range(-40, 141), 125)),
               sorted(rng.sample(range(0, 100), 4)),
               sorted(rng.sample(range(0, 140), 4)),
               sorted(rng.sample(range(0, 160), 4))]
    x = (0, 0)
    a, b, c = (1, 0), (2, 0), (3, 0)
    zero = constant(0)
    if mode == 0:
        starts = [zero, a, b, constant(rng.randrange(70, 180))]
        costs = [(None, x), (x, constant(rng.randrange(5))), (x, zero)]
    elif mode == 1:
        starts = [x, a, b, (0, rng.randrange(20, 120))]
        costs = [(None, zero), (x, zero), ((0, 4), zero)]
    elif mode == 2:
        starts = [constant(rng.randrange(-20, 20)), a, x, b, constant(rng.randrange(60, 160))]
        costs = [(None, constant(4)), (zero, constant(5)), (zero, constant(10)), (zero, constant(3))]
    elif mode == 3:
        domains[0] = sorted(rng.sample(range(M, M+100), 70) + rng.sample(range(H-99, H+1), 70))
        domains[1] = [M, M+50, H-50, H]
        domains[2] = [M+10, M+60, H-40, H-1]
        starts = [(0, rng.choice((-12, 0, 12))), a, b, (0, rng.choice((-12, 4, 20, 90)))]
        costs = [(None, constant(1)), (zero, constant(3)), (constant(2), zero)]
    elif mode == 4:
        domains[0] = sorted(rng.sample(range(-4, 10), 8))
        domains[1:] = [sorted(rng.sample(range(-3, 10), 4)) for _ in range(3)]
        views = [(i, rng.randrange(-2, 3)) for i in range(4)] + [zero, constant(3)]
        starts = [rng.choice(views + [None]), rng.choice(views),
                  rng.choice(views), rng.choice(views + [None])]
        costs = [(None, rng.choice(views)), (rng.choice(views), rng.choice(views)),
                 (rng.choice(views), rng.choice(views))]
    else:
        # Two disconnected forced fragments; a common setup cell
        # can occur in both, but their times must not be joined.
        starts = [zero, a, b, constant(150)]
        costs = [(None, x), (x, zero), (x, constant(3))]
    legs = [(starts[i], d, q, starts[i+1], i == 0 or mode == 5 and i == 2)
            for i, (d, q) in enumerate(costs)]
    # Positivity of every selected cost view, even on an unbounded
    # departure leg. Domains of unrelated cells are relaxed per view.
    positive = [v for l, d, q, r, head in legs for v in (d, q)
                if v is not None and v[0] == 0]
    eligible = [v for v in domains[0] if all(wrap(v+off) >= 0 for _, off in positive)]
    endpoints = [v for l, d, q, r, head in legs for v in (l, r)
                 if v is not None and v[0] == 0]
    monotone = bool(eligible) and not endpoints and all(
        0 <= eligible[0]+off <= eligible[-1]+off <= H for _, off in positive)
    holes = len(eligible) < 64 or monotone
    supported = [v for v in eligible if candidate_ok(legs, domains, v, holes)]
    # A true raw assignment must remain supported even with aliases.
    actual = {v for v in domains[0] if any(actual_ok(legs, (v, *others))
              for others in itertools.product(*domains[1:]))}
    assert actual.issubset(supported), (case, actual, supported)
    candidates += len(domains[0])
    removed += len(domains[0]) - len(supported)
    survivors += len(actual)
    conflicts += not supported
    models += 1
    body += ["s := newFDStore();"]
    for name, dom in zip(names, domains):
        body += [f"{name} := fdFromValues(s,{linked(map(lit,dom),'FDValue')});"]
    body += [f"legs := {linked((','.join([expr(l),expr(d),expr(q),expr(r),str(head).lower()]) for l,d,q,r,head in legs),'FDSequenceLeg')};",
             "out := fdSequenceChainDomain(legs,x.cell,x.cell.domain);"]
    body += [f"expected := fdFromValues(s,{linked(map(lit,supported),'FDValue')}).cell.domain;" if supported
             else "expected := NIL;",
             f'if fdDomainSame(out,expected) then count := count+1 else print("mismatch {case}\\n");']
body += ['print("chain oracle "+count+"\\n");', "end;"]
with tempfile.NamedTemporaryFile(mode="w",suffix=".led",dir=".",delete=False) as f:
    f.write("\n".join(body)+"\n")
    path = pathlib.Path(f.name)
try:
    proc = subprocess.run(lc+["--clp","-s","18000","-m","100000",str(path)],
                          text=True,capture_output=True,check=True,timeout=180)
finally:
    path.unlink()
assert f"chain oracle {models}\n" in proc.stdout and "execution ended normally" in proc.stdout, proc.stdout+proc.stderr
assert "mismatch" not in proc.stdout, proc.stdout
print(f"{models} chain models, {candidates} scalar candidates, {removed} removed values, "
      f"{survivors} true raw supports preserved, {conflicts} relaxed conflicts: PASS")
