#!/usr/bin/env python3
"""Check FD support pruning and labeling against exhaustive Python models.

Run from Test/: python3 clp-fd-global-check.py ../platforms/linux/opt/lc -I../Lib
The compiler command may also be a native-run.sh wrapper with its environment.
"""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(731)
source = [
    'include "std.led";',
    'include "clp-fd.led";',
    'include "clp-fd-global.led";',
    'var s : FDStore; a,b,c,d : FDInt; vars : FDVars; n : integer;',
    'begin',
]
expected = []


def linked(items, constructor):
    result = "NIL"
    for item in reversed(items):
        result = f"{constructor}({item},{result})"
    return result


for case in range(36):
    domains = [sorted(rng.sample(range(-2, 4), rng.randint(1, 4)))
               for _ in range(4)]
    names = list("abcd")
    # Include repeated, shifted views as well as independent cells.
    refs = [(i, rng.randint(-1, 1)) for i in range(4)]
    if case % 4 == 0:
        refs[-1] = (0, rng.randint(-1, 1))
    views = [f"({names[i]}+({shift}))" for i, shift in refs]
    tuples = [(tuple(values[i] + shift for i, shift in refs), values)
              for values in itertools.product(*domains)]
    source.append("s := newFDStore();")
    for name, domain in zip(names, domains):
        source.append(f"{name} := fdFromValues(s,{linked(domain, 'FDValue')});")
    source.append(f"vars := {linked(views, 'FDVars')};")
    if case % 3 == 0:
        goal = "fdAllDifferent(s,vars)"
        solutions = [values for t, values in tuples if len(set(t)) == len(t)]
    elif case % 3 == 1:
        coeff = [rng.randint(-2, 2) for _ in refs]
        target = rng.randint(-4, 4)
        goal = f"fdScalar(s,vars,{linked(coeff, 'FDValue')},0,{target})"
        solutions = [values for t, values in tuples
                     if sum(x * y for x, y in zip(t, coeff)) == target]
    else:
        all_rows = sorted({t for t, _ in tuples})
        rows = rng.sample(all_rows, rng.randint(0, min(len(all_rows), 7)))
        goal = f"fdTable(s,vars,{linked([linked(row, 'FDValue') for row in rows], 'FDRows')})"
        solutions = [values for t, values in tuples if t in rows]
    source.append(f"if {goal} then begin")
    source.append('print("domains " + a.asString() + " : " + b.asString() +'
                  ' " : " + c.asString() + " : " + d.asString() + "\\n");')
    source.append("n := 0;")
    source.append(f"for fdLabel(s,{linked(names, 'FDVars')},true,false) do n := n+1;")
    source.append('print("solutions " + n + "\\n");')
    source.append('end else print("no solution\\n");')
    if solutions:
        expected.append("domains " + " : ".join(
            " or ".join(map(str, sorted({v[i] for v in solutions})))
            for i in range(4)))
        expected.append(f"solutions {len(solutions)}")
    else:
        expected.append("no solution")

source.append("end;")
with tempfile.NamedTemporaryFile(mode="w", suffix=".led", dir=".", delete=False) as f:
    f.write("\n".join(source) + "\n")
    path = pathlib.Path(f.name)
try:
    output = subprocess.run(sys.argv[1:] + ["--clp", "-s", "2000", "-m", "100000", str(path)],
                            text=True, capture_output=True, check=True).stdout
finally:
    path.unlink()
actual = [line for line in output.splitlines()
          if line.startswith(("domains ", "solutions ", "no solution"))]
if actual != expected:
    import difflib
    sys.stderr.write("\n".join(difflib.unified_diff(expected, actual,
                                                  fromfile="oracle", tofile="Leda")) + "\n")
    sys.exit(1)
print("36 exhaustive FD support and labeling models: PASS")
