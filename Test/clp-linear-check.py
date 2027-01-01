#!/usr/bin/env python3
"""Optional independent, exact-rational oracle for small bounded LR models.

Run from Test with e.g.:
    python3 clp-linear-check.py ../platforms/linux/opt/lc -I../Lib

No third-party packages are needed. The fixed regression files remain the
portable default tests; this additionally checks generated systems and their
projections against exact enumeration of polytope vertices.
"""
from fractions import Fraction
from itertools import combinations
from pathlib import Path
import math
import random
import re
import subprocess
import sys
import tempfile


def intersection(rows):
    """Intersection of three independent planes, or None."""
    m = [[Fraction(v) for v in a] + [Fraction(b)] for a, b in rows]
    for i in range(3):
        pivot = next((j for j in range(i, 3) if m[j][i]), None)
        if pivot is None:
            return None
        m[i], m[pivot] = m[pivot], m[i]
        divisor = m[i][i]
        m[i] = [v / divisor for v in m[i]]
        for j in range(3):
            if j != i:
                factor = m[j][i]
                m[j] = [v - factor * w for v, w in zip(m[j], m[i])]
    return [row[3] for row in m]


def exact_bounds(rows):
    # The box constraints make the polytope bounded. Every nonempty
    # bounded polytope has an extreme point, also in degenerate cases.
    vertices = []
    for subset in combinations(rows, 3):
        p = intersection(subset)
        if p is not None and all(sum(a * x for a, x in zip(row, p)) <= b
                                 for row, b in rows):
            vertices.append(p)
    if not vertices:
        return None
    return [v for i in range(3) for v in
            (min(p[i] for p in vertices), max(p[i] for p in vertices))]


def generate():
    rng = random.Random(314159)
    lines = ['include "std.led";', 'include "clp-linear.led";',
             'var s : LRStore; x, y, z : LRExpr;', 'begin']
    expected = []
    for k in range(32):
        matrix = [[rng.randint(-3, 3) for _ in range(3)] for _ in range(4)]
        rhs = [rng.randint(-12, 10) for _ in matrix]
        rows = list(zip(matrix, rhs))
        for i in range(3):
            for sign in (-1, 1):
                rows.append(([sign if j == i else 0 for j in range(3)], 5))
        expected.append(exact_bounds(rows))
        lines.append('s := newLRStore(3); x := lrVar(s, 1); '
                     'y := lrVar(s, 2); z := lrVar(s, 3);')
        parts = [f'{v}.between(-5.0, 5.0)' for v in 'xyz']
        for row, b in zip(matrix, rhs):
            expr = ' + '.join(f'({v}*({a}.0))' for v, a in zip('xyz', row))
            parts.append(f'({expr}) <= lrConst(s, {b}.0)')
        lines += ['if ' + ' & '.join(parts) + ' then begin',
                  f'print("{k} feasible ");',
                  'print(x.bounds().asString() + " " + y.bounds().asString() '
                  '+ " " + z.bounds().asString() + "\\n");',
                  f'end else print("{k} status " + s.status + "\\n");']
    return '\n'.join(lines + ['end;']) + '\n', expected


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    source, expected = generate()
    with tempfile.TemporaryDirectory(prefix='leda-linear-') as tmp:
        program = Path(tmp) / 'models.led'
        program.write_text(source)
        output = subprocess.check_output(
            sys.argv[1:] + ['--clp', '-m', '100000', str(program)], text=True)
    lines = [line for line in output.splitlines() if re.match(r'^\d+ ', line)]
    assert len(lines) == len(expected), output
    for k, (line, bounds) in enumerate(zip(lines, expected)):
        if bounds is None:
            assert line == f'{k} status 0', line
        else:
            assert line.startswith(f'{k} feasible '), line
            values = [float(v) for v in re.findall(
                r'[-+]?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?',
                line.split('feasible ')[1])]
            assert len(values) == 6, line
            # Accommodate both binary32 and binary64 native Leda reals.
            assert all(math.isclose(a, float(b), abs_tol=1e-5, rel_tol=1e-5)
                       for a, b in zip(values, bounds)), (line, bounds)
    feasible = sum(b is not None for b in expected)
    print(f'{len(lines)} systems matched exact rational oracle '
          f'({feasible} feasible, {len(lines)-feasible} infeasible)')


if __name__ == '__main__':
    main()
