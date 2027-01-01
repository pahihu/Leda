#!/usr/bin/env python3
"""Exhaustive integer-time oracle for both directions of the TTEF sweep.

Run from Test with lc or native-run.sh and its usual environment.
Check every supported start survives, and compare overload/cuts against
an independently computed contained-free-energy window pass.
"""
import itertools
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(21763)
header = [f'include "{lib}.led";' for lib in
          ("std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule")]
body = ["var tasks,p : FDEnergyTask; changed : boolean; line : string;", "begin"]
models = []

def add(tasks, cap):
    case = len(models)
    models.append((tasks,cap))
    linked = "NIL"
    for t in reversed(tasks):
        linked = f"FDEnergyTask({','.join(map(str,t))},{linked})"
    body.extend([f"tasks := {linked}; changed := false;",
                 f'line := "ttef {case}";',
                 f"if fdTTEFBounds(tasks,{cap},changed) then begin",
                 "p := tasks; while defined(p) do begin",
                 'line := line+" "+p.earliest+" "+p.latest; p := p.next;',
                 "end; end;", 'print(line+"\\n");'])

add([(5,6,1,1),(5,8,2,2),(0,5,1,2),(-2,-1,3,1),(4,5,1,2)],2)
# Feasible model with two candidates; the former largest-extra shortcut
# leaves task 3 at 8, whereas considering all candidates raises it to 9.
add([(4,6,3,1),(0,3,1,1),(7,10,1,2),(4,5,4,1),(6,11,3,1),(1,4,4,2)],2)
for _ in range(240):
    cap = rng.randrange(1,5)
    tasks = []
    for _ in range(rng.randrange(2,7)):
        a = rng.randrange(-4,6)
        tasks.append((a,a+rng.randrange(0,5),rng.randrange(1,5),rng.randrange(1,cap+1)))
    add(tasks,cap)

def legal(starts,tasks,cap):
    return all(sum(q for st,(_,_,d,q) in zip(starts,tasks) if st<=t<st+d)<=cap
               for t in range(min(starts),max(st+d for st,(_,_,d,_) in zip(starts,tasks))))

# Independent contained-free-energy overload check; no incremental
# profile or task-order machinery is shared with Leda.
def overload(tasks,cap):
    for l,h in itertools.product({a for a,_,_,_ in tasks},{b+d for _,b,d,_ in tasks}):
        if l>=h:
            continue
        mandatory=sum(max(0,min(h,a+d)-max(l,b))*q for a,b,d,q in tasks)
        free=sum((d-max(0,a+d-b))*q for a,b,d,q in tasks if a>=l and b+d<=h)
        if mandatory+free>(h-l)*cap:
            return True
    return False

# Direct (cubic) specification of the directional contained-free-energy
# update, independently evaluating every window and every eligible task.
def forward(tasks, cap):
    # The profile builder also rejects overload at a compulsory
    # breakpoint, even if no whole est/lct window is overloaded.
    for point in {b for a,b,d,q in tasks if b<a+d}:
        if sum(q for a,b,d,q in tasks if b<=point<a+d)>cap:
            return None
    lower = [a for a,_,_,_ in tasks]
    for lo,hi in itertools.product({a for a,_,_,_ in tasks},
                                   {b+d for _,b,d,_ in tasks}):
        if lo >= hi:
            continue
        own = [max(0,min(hi,a+d)-max(lo,b))*q for a,b,d,q in tasks]
        free = sum((d-max(0,a+d-b))*q for a,b,d,q in tasks
                   if a>=lo and b+d<=hi)
        slack = (hi-lo)*cap-sum(own)-free
        if slack < 0:
            return None
        for i,(a,b,d,q) in enumerate(tasks):
            if lo<=a<hi and b+d>hi:
                extra = max(0,min(hi,a+d,b)-a)*q
                if extra>slack:
                    cut = hi-(slack+own[i])//q
                    if cut>b:
                        return None
                    lower[i]=max(lower[i],cut)
    return [(lo,b,d,q) for lo,(_,b,d,q) in zip(lower,tasks)]

def reflected(tasks):
    return [(-1-b-d,-1-a-d,d,q) for a,b,d,q in tasks]

with tempfile.NamedTemporaryFile(mode="w",suffix=".led",dir=".",delete=False) as f:
    f.write("\n".join(header+body+["end;"])+"\n")
    path=pathlib.Path(f.name)
try:
    proc=subprocess.run(sys.argv[1:]+["--clp","-s","16000","-m","100000",str(path)],
                        text=True,capture_output=True,check=True)
    if "execution ended normally" not in proc.stdout:
        raise RuntimeError(proc.stdout+proc.stderr)
finally:
    path.unlink()

lines=[line.split() for line in proc.stdout.splitlines() if line.startswith("ttef ")]
assert len(lines)==len(models)
cuts=conflicts=feasible=0
for case,((tasks,cap),line) in enumerate(zip(models,lines)):
    assert line[:2]==["ttef",str(case)]
    bounds=list(map(int,line[2:]))
    if overload(tasks,cap) or overload(reflected(tasks),cap):
        assert not bounds,(case,tasks,cap,bounds)
    first = forward(tasks,cap)
    second = forward(reflected(first),cap) if first is not None else None
    wanted = [] if second is None else [x for t in reflected(second) for x in t[:2]]
    assert bounds == wanted,(case,tasks,cap,bounds,wanted)
    supported=[s for s in itertools.product(*(range(a,b+1) for a,b,_,_ in tasks)) if legal(s,tasks,cap)]
    if not bounds:
        conflicts+=1
        assert not supported,(case,tasks,cap,supported)
        continue
    assert len(bounds)==2*len(tasks)
    for i,(a,b,_,_) in enumerate(tasks):
        lo,hi=bounds[2*i:2*i+2]
        assert a<=lo<=hi<=b,(case,tasks,bounds)
        cuts += (lo>a)+(hi<b)
    if supported:
        feasible+=1
        assert all(all(bounds[2*i]<=st<=bounds[2*i+1] for i,st in enumerate(s)) for s in supported),(case,tasks,cap,bounds,supported)
assert cuts>0 and conflicts>0 and feasible>0
print(f"{len(models)} TTEF models: {cuts} tightened bounds, {conflicts} conflicts, {feasible} feasible models: PASS")
