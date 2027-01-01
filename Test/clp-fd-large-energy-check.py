#!/usr/bin/env python3
"""Independent scalar window/field oracle for the large energetic sweep."""
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(63187)
body = [f'include "{lib}.led";' for lib in
        ("std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule")]
body += [r"""
function checkWindow(tasks : FDEnergyTask, low,high,energy,budget : integer)->boolean;
var total : integer;
begin
    total := 0;
    while defined(tasks) do begin
        total := total+fdEnergyMinimum(tasks,low,high)*tasks.demand; tasks := tasks.next;
    end;
    if total <> energy then begin print("ramp mismatch\n"); return false; end;
    return true;
end;

var s : FDStore;
    tasks : FDEnergyTask;
    points,p : FDValue;
    row : FDEnergyRow;
    fields,f : FDEnergyField;
    cap : FDInt;
    i,j,n : integer;
    changed : boolean;
    line : string;
begin
"""]

models = []
expected_rows = []
expected_projections = []
window_count = 0


def linked(vals, cls):
    result = "NIL"
    for val in reversed(vals):
        result = f"{cls}({val},{result})"
    return result


def overlap(s,d,l,h):
    return max(0,min(s+d,h)-max(s,l))


def reflected(tasks):
    return [(sorted(-1-s-d for s in starts),d,q) for starts,d,q in tasks]


def scalar_rows(tasks,cap,case,direction):
    # All endpoint pairs plus the only possible interior breakpoints
    # of the earliest/latest overlap comparison for a fixed left.
    pts = sorted({x for ss,d,q in tasks for x in
                  (ss[0],ss[-1],ss[0]+d,ss[-1]+d)})
    chosen = []
    strongest = 0
    conflict = False
    global window_count
    for l in pts:
        rights = {h for h in pts if h>l}
        for ss,d,q in tasks:
            a,b = ss[0],ss[-1]
            if a<l<a+d and l<b:
                h = b+a+d-l
                if h>l:
                    rights.add(h)
        values = []
        bad = False
        for h in sorted(rights):
            used = sum(min(overlap(s,d,l,h) for s in ss)*q for ss,d,q in tasks)
            budget = (h-l)*cap
            window_count += 1
            if used>budget:
                bad = True
                break
            if used:
                values.append((h,budget-used,(used+h-l-1)//(h-l)))
        prefix = f"row {case} {direction} {l}"
        if bad:
            expected_rows.append(prefix+" conflict")
            conflict = True
        elif not values:
            expected_rows.append(prefix+" empty")
        else:
            tight = min(values,key=lambda v:(v[1],-v[0]))
            dense = min(values,key=lambda v:(-v[2],v[1],-v[0]))
            expected_rows.append(prefix+" "+" ".join(map(str,(*tight,*dense))))
            strongest = max(strongest,dense[2])
            for h in {tight[0],dense[0]}:
                chosen.append((l,h) if direction==0 else (-1-h,-1-l))
    return chosen,strongest,conflict


def projection(tasks,cap,windows,required,conflict):
    if conflict:
        return None
    supports = [set(ss) for ss,d,q in tasks]
    for l,h in windows:
        own = [min(overlap(s,d,l,h) for s in ss)*q for ss,d,q in tasks]
        slack = (h-l)*cap-sum(own)
        assert slack>=0
        for i,(ss,d,q) in enumerate(tasks):
            supports[i] &= {s for s in ss if overlap(s,d,l,h)*q<=slack+own[i]}
            if not supports[i]:
                return None
    return supports,required


for case in range(32):
    count = rng.randrange(16,41)
    tasks = []
    witness = []
    for i in range(count):
        st = rng.randrange(-8,24)
        lo,hi = st-rng.randrange(0,5),st+rng.randrange(0,5)
        starts = sorted({st} | {s for s in range(lo,hi+1) if rng.random()<0.8})
        d,q = rng.randrange(1,7),rng.randrange(1,5)
        tasks.append((starts,d,q))
        witness.append(st)
    peak = max(sum(q for st,(_,d,q) in zip(witness,tasks) if st<=t<st+d)
               for t in range(-8,30))
    cap = peak if case%3 else max(1,peak//2)
    models.append((tasks,cap,witness,peak<=cap))
    f,d0,c0 = scalar_rows(tasks,cap,case,0)
    b,d1,c1 = scalar_rows(reflected(tasks),cap,case,1)
    expected_projections.append(projection(tasks,cap,f+b,max(d0,d1),c0 or c1))

    for direction,ts in enumerate((tasks,reflected(tasks))):
        energy = linked([f"{ss[0]},{ss[-1]},{d},{q}" for ss,d,q in ts],"FDEnergyTask")
        body += [f"tasks := {energy}; points := fdEnergyAllEndpoints(tasks); p := points;",
                 "while defined(p) do begin",
                 f"row := fdEnergyRampRow(tasks,points,p.number,{cap},function(l,h,e,b:integer)->boolean;",
                 "    begin return checkWindow(tasks,l,h,e,b); end);",
                 f'line := "row {case} {direction} "+p.number;',
                 'if ~defined(row) then line := line+" conflict"',
                 'else if ~defined(row.tight) then line := line+" empty"',
                 'else line := line+" "+row.tight.high+" "+row.tight.slack+" "+row.tight.density+',
                 '    " "+row.dense.high+" "+row.dense.slack+" "+row.dense.density;',
                 'print(line+"\\n"); p := p.next; end;']
    body += ["s := newFDStore(); fields := NIL;",f"cap := fdInt(s,0,{cap});"]
    for ss,d,q in reversed(tasks):
        starts = linked([str(v) for v in ss],"FDValue")
        body += [f"fields := FDEnergyField(FDEnergyTask({ss[0]},{ss[-1]},{d},{q},NIL),"
                 f"fdFromValues(s,{starts}),NIL,NIL,NIL,fields);"]
    body += ["changed := false;",f'line := "projection {case}";',
             f"if fdEnergyLargePartial(fields,cap,{cap},changed) then begin",
             'line := line+" "+cap.cell.domain.low; f := fields;',
             'while defined(f) do begin line := line+" ";',
             'for i := f.range.earliest to f.range.latest do',
             '    if f.start.contains(i) then line := line+"1" else line := line+"0";',
             'f := f.next; end; end;', 'print(line+"\\n");']

with tempfile.NamedTemporaryFile(mode="w",suffix=".led",dir=".",delete=False) as f:
    f.write("\n".join(body+["end;"])+"\n")
    path=pathlib.Path(f.name)
try:
    proc=subprocess.run(sys.argv[1:]+["--clp","-s","18000","-m","100000",str(path)],
                        text=True,capture_output=True,check=True)
    if "execution ended normally" not in proc.stdout or "mismatch" in proc.stdout:
        raise RuntimeError(proc.stdout+proc.stderr)
finally:
    path.unlink()

actual_rows=[line for line in proc.stdout.splitlines() if line.startswith("row ")]
assert len(actual_rows)==len(expected_rows)
for a,b in zip(actual_rows,expected_rows):
    assert a==b,(a,b)
rows=[line.split() for line in proc.stdout.splitlines() if line.startswith("projection ")]
assert len(rows)==len(models)
removed=conflicts=feasible=0
for case,((tasks,cap,witness,known),expected,row) in enumerate(zip(models,expected_projections,rows)):
    assert row[:2]==["projection",str(case)]
    if expected is None:
        assert len(row)==2 and not known,(case,row,known)
        conflicts+=1
        continue
    actual=[{ss[0]+i for i,c in enumerate(bits) if c=="1"}
            for bits,(ss,d,q) in zip(row[3:],tasks)]
    assert len(row)==3+len(tasks) and actual==expected[0] and int(row[2])==expected[1],(case,row,expected)
    removed+=sum(len(ss)-len(a) for (ss,d,q),a in zip(tasks,actual))
    if known:
        assert all(w in a for w,a in zip(witness,actual))
        feasible+=1
assert conflicts>0 and feasible>0 and removed>0
print(f"{len(models)} large models, {len(actual_rows)} directional rows, {window_count} scalar windows, "
      f"{removed} removed start values, {conflicts} conflicts, {feasible} surviving known witnesses: PASS")
