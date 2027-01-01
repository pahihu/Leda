#!/usr/bin/env python3
"""Independent exact projection oracle for present/absent local activities."""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(48059)
names = "abcde"
src = [f'include "{lib}.led";' for lib in
       ("std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule")]
src += ["var s:FDStore; a,b,c,d,e:FDInt; t:FDResourceTask;",
        "    k:FDInt; bounds:FDEnergyTask; fixed:FDCell; base:integer;", "begin"]
expected = []


def linked(vals):
    out = "NIL"
    for value in reversed(vals):
        out = f"FDValue({value},{out})"
    return out


def view(spec):
    i, off = spec
    return f"fdInt(s,({off}),({off}))" if i is None else f"{names[i]}+({off})"


def actual(spec, base):
    i, off = spec
    return off if i is None else base[i] + off


def field(maximum):
    return (None, rng.randrange(maximum+1)) if rng.randrange(4) == 0 else (
            rng.randrange(len(names)), rng.randint(-1, 1))


models = 80
for case in range(models):
    domains = [sorted(rng.sample(range(-1, 4), rng.randint(1, 4))) for _ in names]
    if case % 5 == 0:
        domains = [[0, 1, 2] for _ in names]
    st, du, de, cap = field(3), field(3), field(3), field(4)
    pr = None if rng.randrange(4) == 0 else field(1)
    en = None if rng.randrange(4) == 0 else field(4)
    if case % 8 == 0:
        st, du, de, cap, pr, en = (0, 0), (1, 0), (2, 0), (2, 1), (3, 0), (4, 0)
    src.append("s := newFDStore();")
    for name, dom in zip(names, domains):
        src.append(f"{name} := fdFromValues(s,{linked(dom)});")
    src.append("t := FDResourceTask(" + ",".join("NIL" if x is None else view(x)
               for x in (st, du, de, pr, en)) + ",NIL);")
    src.append(f"k := {view(cap)};")
    # Compare both the unfixed projection and one fixed base-cell probe.
    fixedidx = rng.randrange(5)
    for probe, idx, value in ((0, None, 0), (1, fixedidx, rng.choice(domains[fixedidx]))):
        positive = []
        absent = False
        for base in itertools.product(*domains):
            if idx is not None and base[idx] != value:
                continue
            start, duration, demand, capacity = (actual(x, base) for x in (st, du, de, cap))
            presence = 1 if pr is None else actual(pr, base)
            if min(duration, demand, capacity) < 0:
                continue
            if presence == 0:
                absent = True
            if presence != 1 or (duration > 0 and demand > capacity):
                continue
            if en is not None and actual(en, base) != start + duration:
                continue
            positive.append((start, duration, demand))
        prefix = f"model {case} probe {probe}"
        if positive:
            expected.append(prefix + " present " + " ".join(map(str, (
                min(x[0] for x in positive), max(x[0] for x in positive),
                min(x[1] for x in positive), min(x[2] for x in positive)))))
        else:
            expected.append(prefix + " no present")
        if absent:
            expected.append(prefix + " absent")
        src += [f"fixed := {'NIL' if idx is None else names[idx]+'.cell'}; base := {value};",
                "bounds := fdResourcePresentBounds(t,k,fixed,base);",
                f'if defined(bounds) then print("{prefix} present "+bounds.earliest+" "+bounds.latest+" "+bounds.duration+" "+bounds.demand+"\\n")',
                f'else print("{prefix} no present\\n");',
                f'if fdResourceAbsent(t,k,fixed,base) then print("{prefix} absent\\n");']
src.append("end;")
with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
    f.write("\n".join(src)+"\n")
    path = pathlib.Path(f.name)
try:
    proc = subprocess.run(sys.argv[1:]+["--clp","-s","18000","-m","100000",str(path)],
                          text=True, capture_output=True)
    if proc.returncode or "execution ended normally" not in proc.stdout:
        sys.stderr.write(proc.stdout+proc.stderr)
        sys.exit(1)
finally:
    path.unlink()
actual = [x for x in proc.stdout.splitlines() if x.startswith("model ")]
if actual != expected:
    import difflib
    sys.stderr.write("\n".join(difflib.unified_diff(expected, actual, fromfile="oracle",tofile="Leda"))+"\n")
    sys.exit(1)
print(f"{models} local activity models ({models*2} conditional projections): PASS")
