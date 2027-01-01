#!/usr/bin/env python3
"""Compare compressed time and graph projections with point oracles."""
import pathlib
import random
import subprocess
import sys
import tempfile

rng = random.Random(61893)
body = [f'include "{lib}.led";' for lib in (
    "std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule",
    "clp-fd-graph", "clp-fd-sequence")]
body += [r"""
{ Independent brute-force time predicate: enumerate all distinct
  raw fields, then evaluate the checked inequality on singletons. }
function pointTime(fields : FDVars,left,duration,delay,right : FDInt,choices : FDChoice)->boolean;
var c : FDCursor;
begin
    if ~defined(fields) then return fdSetupTimeExtrema(left,duration,delay,right,choices);
    if defined(fdLookup(choices,fields.item.cell)) then
        return pointTime(fields.next,left,duration,delay,right,choices);
    c := fdDomainCursor(fields.item.cell.domain);
    while defined(c) do begin
        if pointTime(fields.next,left,duration,delay,right,FDChoice(fields.item.cell,c.number,choices)) then return true;
        c := c.advance();
    end;
    return false;
end;

function pointPossible(left,duration,delay,right : FDInt)->boolean;
var f : FDVars;
begin
    f := FDVars(left,NIL);
    if defined(duration) then f := FDVars(duration,f);
    if defined(delay) then f := FDVars(delay,f);
    if defined(right) then f := FDVars(right,f);
    return pointTime(f,left,duration,delay,right,NIL);
end;

function sameTruth(a,b : boolean)->boolean;
begin return (a & b) | (~a & ~b); end;

function compareProjection(st,du,pr : array[FDInt],path : FDVars,travel : FDSetupVarArc,
                           dep,deadline,x : FDInt,graph : FDSequenceGraph,
                           dirty : FDVisit)->boolean;
var arcs : array[FDSetupVarArc];
    a,b : FDDomain;
begin
    arcs := fdSequenceSetupIndex(x.store,travel,3);
    a := fdSequenceProjectedDomain(st,du,pr,path,travel,arcs,dep,deadline,3,x.cell,x.cell.domain,graph,dirty);
    b := fdDomainFilter(x.cell.domain,function(v:integer)->boolean;
        begin return defined(fdSequenceVarsGraph(st,du,pr,path,travel,arcs,dep,deadline,3,
                                                x.cell,v,graph,dirty)); end);
    return fdDomainSame(a,b);
end;

var s : FDStore;
    x,y,z,a,b,c,u,v,w,l,d,q,r,dep,deadline : FDInt;
    st,du,pr : array[FDInt];
    path : FDVars;
    travel : FDSetupVarArc;
    graph : FDSequenceGraph;
    m,h,ok,projections,conflicts : integer;
    t : boolean;
begin
    m := fdDomainMinWord(); h := m-1; ok := 0; projections := 0; conflicts := 0;
"""]


def linked(vals, cls):
    result = "NIL"
    for val in reversed(vals):
        result = f"{cls}({val},{result})"
    return result


# Multiple signed-wrap patterns, coupled two- and three-term sums,
# cancellation and disabled right bound. Domain values remain small
# in number even when their numeric spread spans the native word.
values = ["m","m+1","m+3","-4","-1","0","1","3","h-3","h-1","h"]
offsets = ["0","1","-1","4","-5","m","h","m+3","h-4"]
for case in range(240):
    body += ["s := newFDStore();"]
    for name in "xyz":
        vals = rng.sample(values,rng.randrange(2,7))
        body += [f"{name} := fdFromValues(s,{linked(vals,'FDValue')});"]
    def timeview(optional):
        if optional and rng.randrange(5)==0:
            return "NIL"
        return f"({rng.choice('xyz')}+({rng.choice(offsets)}))"
    body += [f"l := {timeview(False)}; d := {timeview(True)}; q := {timeview(True)}; r := {timeview(True)};",
             "t := fdSetupVarTimePossible(l,d,q,r,NIL);",
             f'if sameTruth(t,pointPossible(l,d,q,r)) then ok := ok+1 else print("time mismatch {case}\\n");']
body += ['print("time oracle "+ok+"\\n");']

# Three-vertex graphs with a sparse selected raw cell of >64
# values at MIN, near zero and MAX. Vary time aliases, discrete
# aliases, optionality, missing transitions and depot windows.
for case in range(96):
    body += ["s := newFDStore();",
             "x := FDInt(s,FDCell(FDDomain(m,m+31,FDDomain(-32,32,FDDomain(h-31,h,NIL))),NIL,NIL,s.queue),0);",
             "y := fdInt(s,-2,2); z := fdInt(s,0,3); a := fdInt(s,0,1);",
             "u := fdInt(s,1,3); v := fdInt(s,1,3); w := fdInt(s,1,3);",
             "st := newArray[FDInt](1,3); du := newArray[FDInt](1,3); pr := newArray[FDInt](1,3);"]
    timeviews = ["x","x+1","x-3","x+10","x+(m)","x+(h)","y","y+2","z","a","fdInt(s,0,0)"]
    positive = ["x","x+1","x-3","x+(m)","x+(h)","y+2","z","a","fdInt(s,0,0)","fdInt(s,1,1)"]
    if case % 4 == 0:
        st = ["x","fdInt(s,0,0)"]
        du = ["fdInt(s,1,1)","fdInt(s,1,1)"]
    else:
        st = [rng.choice(timeviews) for _ in range(2)]
        du = [rng.choice(positive) for _ in range(2)]
    pr = [rng.choice(["NIL","NIL","NIL","a","x+1"]) for _ in range(2)]
    succ = ["u","v","w"]
    if case % 11 == 0:
        succ[rng.randrange(3)] = "x+1"
    for i in range(2):
        body += [f"st.atPut({i+2},{st[i]}); du.atPut({i+2},{du[i]}); pr.atPut({i+2},{pr[i]});"]
    body += [f"path := {linked(succ,'FDVars')};"]
    arcs = []
    for i,j in [(i,j) for i in range(1,4) for j in range(1,4) if i!=j]:
        if case % 4 == 0:
            arcs.append(f"{i},{j},fdInt(s,0,0)")
        elif rng.randrange(6)>0:
            arcs.append(f"{i},{j},{rng.choice(positive)}")
    dep = rng.choice(["NIL","NIL","NIL","y","x","x+(h)"])
    end = rng.choice(["NIL","NIL","z+3","x+5","x+(m)"])
    if case % 4 == 0:
        dep = end = "NIL"
    body += [f"travel := {linked(arcs,'FDSetupVarArc')}; dep := {dep}; deadline := {end};",
             "graph := fdSequenceVarsGraph(st,du,pr,path,travel,fdSequenceSetupIndex(s,travel,3),dep,deadline,3,NIL,0,NIL,NIL);",
             "if defined(graph) then begin",
             f'    if compareProjection(st,du,pr,path,travel,dep,deadline,x,graph,NIL) then projections := projections+1 else print("graph mismatch {case}\\n");',
             "    for fdBind(y,1) do",
             f'        if compareProjection(st,du,pr,path,travel,dep,deadline,x,graph,FDVisit(y.cell,NIL)) then projections := projections+1 else print("dirty graph mismatch {case}\\n");',
             "end else conflicts := conflicts+1;"]
body += ['print("graph oracle "+projections+" "+conflicts+"\\n");', "end;"]

with tempfile.NamedTemporaryFile(mode="w",suffix=".led",dir=".",delete=False) as f:
    f.write("\n".join(body)+"\n")
    path=pathlib.Path(f.name)
try:
    proc=subprocess.run(sys.argv[1:]+["--clp","-s","18000","-m","100000",str(path)],
                        text=True,capture_output=True,check=True)
    if "execution ended normally" not in proc.stdout:
        raise RuntimeError(proc.stdout+proc.stderr)
finally:
    path.unlink()
assert "mismatch" not in proc.stdout,proc.stdout
assert "time oracle 240\n" in proc.stdout,proc.stdout
row=next(line.split() for line in proc.stdout.splitlines() if line.startswith("graph oracle "))
assert int(row[2])>30 and int(row[3])>0,proc.stdout
print(f"240 signed/aliased time models, {row[2]} graph projections (including dirty probes), {row[3]} graph conflicts: PASS")
