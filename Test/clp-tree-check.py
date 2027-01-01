#!/usr/bin/env python3
"""Independent symbolic-unification oracle for CLEDA's finite-tree solver.

Run from Test:
    python3 clp-tree-check.py ../platforms/linux/opt/lc -I../Lib

Uses only the Python standard library. The normal regression needs no Python.
"""
import random
import re
import subprocess
import sys
import tempfile
from pathlib import Path


def var(i):
    return ('v', i)


def compound(name, *args):
    return ('f', name, args)


def resolve(term, bindings):
    while term[0] == 'v' and term[1] in bindings:
        term = bindings[term[1]]
    return term


def occurs(i, term, bindings):
    term = resolve(term, bindings)
    if term[0] == 'v':
        return term[1] == i
    return term[0] == 'f' and any(occurs(i, a, bindings) for a in term[2])


def unify(a, b, bindings):
    # Pure recursive Robinson unification, independent of Leda's iterative
    # work list, rank heuristic, compound-pair cache and reversible trail.
    a, b = resolve(a, bindings), resolve(b, bindings)
    if a == b:
        return True
    if a[0] == 'v':
        if occurs(a[1], b, bindings):
            return False
        bindings[a[1]] = b
        return True
    if b[0] == 'v':
        return unify(b, a, bindings)
    if a[0] != 'f' or b[0] != 'f' or a[1] != b[1] or len(a[2]) != len(b[2]):
        return False
    return all(unify(x, y, bindings) for x, y in zip(a[2], b[2]))


def solution(a, b):
    bindings = {}
    if not unify(a, b, bindings):
        return None
    names = {}

    def render(t):
        t = resolve(t, bindings)
        if t[0] == 'v':
            return '?' + str(names.setdefault(t[1], len(names)))
        if t[0] == 'f':
            return t[1] + '(' + ','.join(render(x) for x in t[2]) + ')'
        return str(t[1])

    # Canonical variable labels make the most general unifier independent
    # of which side chosen as the variable representative.
    return ' '.join(render(var(i)) for i in range(4))


def random_term(rng, depth, variables=True):
    kind = rng.randrange(4 if variables else 3)
    if variables and kind == 3:
        return var(rng.randrange(4))
    if kind == 0:
        return ('a', rng.choice(['a', 'b', 'c']))
    if kind == 1 or depth == 0:
        return ('i', rng.randrange(-2, 4))
    return compound(rng.choice(['f', 'g']), *(
        random_term(rng, depth-1, variables) for _ in range(rng.randrange(1, 4))))


def leda(term):
    kind = term[0]
    if kind == 'v':
        return 'v' + str(term[1])
    if kind == 'a':
        return f'ftAtom("{term[1]}")'
    if kind == 'i':
        return f'ftInt({term[1]})'
    args = 'NIL'
    for a in reversed(term[2]):
        args = f'ftArg({leda(a)}, {args})'
    return f'ftCompound("{term[1]}", {args})'


def generate(seed):
    rng = random.Random(seed)
    lines = ['include "std.led";', 'include "clp-tree.led";',
             'var v0,v1,v2,v3,a,b : FTTerm; n : integer;', 'begin']
    expected = []
    for k in range(96):
        x = var(rng.randrange(4))
        mode = k % 6
        if mode == 0:
            a, b = random_term(rng, 3), random_term(rng, 3)
        elif mode == 1:
            a, b = x, random_term(rng, 3)
        elif mode == 2:
            a = compound('f', x, var(rng.randrange(4)))
            b = compound('f', random_term(rng, 2, False), random_term(rng, 2, False))
        elif mode == 3:
            a = compound('g', x, x)
            b = compound('g', random_term(rng, 2), random_term(rng, 2))
        elif mode == 4:
            a = compound('f', x, var((x[1]+1) % 4))
            b = compound('f', var((x[1]+1) % 4), compound('g', x))
        else:
            a = b = random_term(rng, 3)
        expected.append(solution(a, b))
        lines += [f'v{i} := ftVar("V{i}");' for i in range(4)]
        lines += [f'a := {leda(a)}; b := {leda(b)}; n := 0;',
                  'for a = b do begin n := n+1;',
                  'if ~a.identical(b) then print("unexpected mismatch\\n");',
                  f'print("{k} success " + v0.asString() + " " + v1.asString() '
                  '+ " " + v2.asString() + " " + v3.asString() + "\\n"); end;',
                  f'if n = 0 then print("{k} failure\\n");',
                  'if n > 1 then print("unexpected repeated solution\\n");']
        for i in range(4):
            lines.append(f'if ~(v{i}.walk() == v{i}) | v{i}.rank <> 0 '
                         'then print("unexpected residual binding\\n");')
    return '\n'.join(lines + ['end;']) + '\n', expected


def canonical(text):
    names = {}
    return re.sub(r'\?V[0-3]', lambda m: '?' + str(
        names.setdefault(m.group(), len(names))), text)


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    source, expected = generate(314159)
    with tempfile.TemporaryDirectory(prefix='leda-tree-') as tmp:
        program = Path(tmp) / 'terms.led'
        program.write_text(source)
        output = subprocess.check_output(
            sys.argv[1:] + ['--clp', '-m', '100000', str(program)], text=True)
    assert 'unexpected' not in output, output
    lines = [line for line in output.splitlines() if re.match(r'^\d+ ', line)]
    assert len(lines) == len(expected), output
    for i, (line, result) in enumerate(zip(lines, expected)):
        if result is None:
            assert line == f'{i} failure', (line, result)
        else:
            assert line.startswith(f'{i} success '), (line, result)
            assert canonical(line.split('success ', 1)[1]) == result, (line, result)
    successes = sum(x is not None for x in expected)
    print(f'{len(lines)} term pairs matched symbolic oracle '
          f'({successes} unifiable, {len(lines)-successes} rejected)')


if __name__ == '__main__':
    main()
