#!/usr/bin/env python3
"""Propagation and witness benchmarks, including flexible makespan search.

Run from Test with lc or native-run.sh. The same models also run on the
previous variable-setup implementation for before/after comparison.
"""
import os
import pathlib
import subprocess
import sys
import tempfile
import time

HEADER = [f'include "{lib}.led";' for lib in (
    "std", "clp-fd", "clp-fd-global", "clp-fd-expr", "clp-fd-schedule",
    "clp-fd-graph", "clp-fd-sequence")]


def linked(values, kind):
    result = "NIL"
    for val in reversed(list(values)):
        result = f"{kind}({val},{result})"
    return result


def fdvars(names):
    return linked(names, "FDVars")


def chain(goals):
    return " &\n        ".join(goals)


def model(names, init, goals, witness):
    return HEADER + ["var s : FDStore;", "    " + ",".join(names) + " : FDInt;",
                     "begin", "s := newFDStore();"] + init + [
        "if " + chain(goals) + ' then begin print("posted\\n");',
        "if " + chain([f"{name}.contains({value})" for name,value in witness] +
                      [f"({name}.cell.domain <- fdDomainRange({value},{value}))" for name,value in witness] + ["fdPropagate(s)"]) +
        ' then print("witness verified\\n"); end;', "end;"]


def jobshop(jobs, machines):
    names, init, goals, witness = [], [], [], []
    resources = [[] for _ in range(machines)]
    for j in range(jobs):
        for op in range(machines):
            name = f"a{j}_{op}"
            start = (j+op)*4+(j%machines)*2
            machine = (j+op) % machines
            names.append(name)
            init.append(f"{name} := fdInt(s,{max(0,start-1)},{start+1});")
            resources[machine].append(f"{name},2,1")
            witness.append((name,start))
            if op:
                goals.append(f"fdExpr(a{j}_{op-1})+fdConst(s,2) <= fdExpr({name})")
    for row in resources:
        goals.append(f"fdCumulative(s,{linked(row,'FDTask')},1)")
    return model(names,init,goals,witness)


def routing(customers):
    n = customers+1
    starts = [f"a{i}" for i in range(2,n+1)]
    durations = [f"d{i}" for i in range(2,n+1)]
    names, init, goals, witness = [], [], [], []
    for i,(a,d) in enumerate(zip(starts,durations),1):
        names += [a,d]
        init += [f"{a} := fdInt(s,{3*i},{3*i+2});", f"{d} := fdInt(s,1,2);"]
        witness += [(a,3*i),(d,1)]
    # One shared fixed delay view for each length, two asymmetric values.
    names += ["q1","q2","dep","deadline"]
    init += ["q1 := fdInt(s,1,1);", "q2 := fdInt(s,2,2);",
             "dep := fdInt(s,0,0);", f"deadline := fdInt(s,{3*customers+4},{3*customers+4});"]
    travel = linked((f"{i},{j},q{1+(i+2*j)%2}"
                     for i in range(1,n+1) for j in range(1,n+1) if i!=j),
                    "FDSetupVarArc")
    for v in range(2):
        flags = [f"p{v}_{i}" for i in range(2,n+1)]
        succ = [f"x{v}_{i}" for i in range(1,n+1)]
        route = list(range(2+v*(customers//2),2+(v+1)*(customers//2)))
        edges = dict(zip([1]+route,route+[1]))
        names += flags+succ
        init += [f"{p} := fdInt(s,0,1);" for p in flags]
        init += [f"{x} := fdInt(s,1,{n});" for x in succ]
        goals += [f"fdSequenceSetupVars(s,{fdvars(starts)},{fdvars(durations)},"
                  f"{fdvars(succ)},{fdvars(flags)},{travel},dep,deadline)",
                  "+".join(f"fdExpr({p})" for p in flags)+f" <= fdConst(s,{customers//2})"]
        witness += [(p,int(i in route)) for i,p in enumerate(flags,2)]
        witness += [(x,edges.get(i,i)) for i,x in enumerate(succ,1)]
    goals += [f"fdExpr(p0_{i})+fdExpr(p1_{i}) = fdConst(s,1)" for i in range(2,n+1)]
    return model(names,init,goals,witness)


def wide():
    return model(["d","a","u","v","zero"],
                 ["d := fdInt(s,0,2000);", "a := fdInt(s,100,100);",
                  "u := fdInt(s,2,2);", "v := fdInt(s,1,1);", "zero := fdInt(s,0,0);"],
                 ["fdSequenceSetupVars(s,FDVars(a,NIL),FDVars(d,NIL),FDVars(u,FDVars(v,NIL)),"
                  "FDVars(NIL,NIL),FDSetupVarArc(1,2,d,FDSetupVarArc(2,1,zero,NIL)),zero,fdInt(s,150,150))",
                  "d.size() = 51"], [("d",50)])



def fixed_interval(horizon):
    return model(["x", "anchor"],
                 [f"x := fdInt(s,0,{horizon});", "anchor := fdInt(s,10,10);"],
                 ["fdCumulative(s,FDTask(x,2,1,FDTask(anchor,3,1,NIL)),1)",
                  f"x.size() = {horizon-3}", "~x.contains(9)",
                  "~x.contains(12)", "x.contains(13)"], [("x",0)])


def resource_interval(horizon):
    return model(["d", "a", "b", "one", "two", "cap"],
                 [f"d := fdInt(s,0,{horizon});", "a := fdInt(s,0,0);",
                  "b := fdInt(s,3,3);", "one := fdInt(s,1,1);",
                  "two := fdInt(s,2,2);", "cap := fdInt(s,2,2);"],
                 ["fdCumulativeResource(s,FDResourceTask(a,d,one,NIL,NIL,"
                  "FDResourceTask(b,two,two,NIL,NIL,NIL)),cap)",
                  "d.size() = 4", "d.contains(3)", "~d.contains(4)"], [("d",3)])


def explicit_interval(horizon):
    return model(["d", "e", "a", "b", "one", "two"],
                 [f"d := fdInt(s,0,{horizon});", f"e := fdInt(s,0,{horizon});",
                  "a := fdInt(s,0,0);", "b := fdInt(s,3,3);",
                  "one := fdInt(s,1,1);", "two := fdInt(s,2,2);"],
                 ["fdCumulativeResource(s,FDResourceTask(a,d,one,NIL,e,"
                  "FDResourceTask(b,two,two,NIL,NIL,NIL)),two)",
                  "d.size() = 4", "e.size() = 4", "e.contains(3)"],
                 [("d",3),("e",3)])


def coupled_interval(horizon):
    return model(["x", "e", "one"],
                 [f"x := fdInt(s,0,{horizon});",
                  f"e := fdInt(s,{horizon},{horizon});",
                  "one := fdInt(s,1,1);"],
                 ["fdCumulativeResource(s,FDResourceTask(x,x,one,NIL,e,NIL),one)",
                  "x.size() = 1", f"x.contains({horizon//2})"], [("x",horizon//2)])


def flexible_search(horizon):
    return HEADER + ['include "clp-fd-search.led";',
                     'include "clp-fd-flex-search.led";',
                     "var s : FDStore;",
                     "    x,y,d,g,e,f,z,c : FDInt;",
                     "    jobs : FDResourceTask;",
                     "    resources : FDSearchFlexResource;",
                     "    best : integer;",
                     "begin", "s := newFDStore();",
                     f"x := fdInt(s,0,{horizon}); y := fdInt(s,0,{horizon});",
                     "d := fdInt(s,2,3); g := fdInt(s,3,4); c := fdInt(s,1,1);",
                     f"e := fdInt(s,0,{horizon}); f := fdInt(s,0,{horizon});",
                     f"z := fdInt(s,0,{horizon});",
                     "jobs := FDResourceTask(x,d,c,NIL,e,FDResourceTask(y,g,c,NIL,f,NIL));",
                     "resources := FDSearchFlexResource(jobs,c,NIL);",
                     "if fdCumulativeResource(s,jobs,c) & fdFlexibleScheduleMakespan(s,resources,z) then begin",
                     '    print("posted\\n");',
                     "    best := fdFlexibleScheduleBranchBoundValue(s,NIL,resources,z,true);",
                     "    if best = 5 & fdFlexibleScheduleBranchBound(s,NIL,resources,z,true) then",
                     "        if z.value() = 5 & (e.value() <= y.value() | f.value() <= x.value()) &",
                     "           e.value() = x.value()+d.value() & f.value() = y.value()+g.value() then",
                     '            print("witness verified\\n");',
                     "end; end;"]

def sequence_interval(horizon, coupled=False):
    if coupled:
        return model(["x","z","u","v","w"],
                     [f"x := fdInt(s,0,{horizon});", "z := fdInt(s,0,0);",
                      "u := fdInt(s,2,2); v := fdInt(s,3,3); w := fdInt(s,1,1);"],
                     ["fdSequenceSetupVars(s,FDVars(x,FDVars(x+3,NIL)),FDVars(x+1,FDVars(z,NIL)),"
                      "FDVars(u,FDVars(v,FDVars(w,NIL))),FDVars(NIL,FDVars(NIL,NIL)),"
                      "FDSetupVarArc(1,2,z,FDSetupVarArc(2,3,x,FDSetupVarArc(3,1,z,NIL))),NIL,NIL)",
                      "x.size() = 2"],
                     [("x",1),("z",0),("u",2),("v",3),("w",1)])
    return model(["x","d","u","v","dep","deadline","out","back"],
                 [f"x := fdInt(s,0,{horizon}); dep := fdInt(s,0,{horizon});",
                  f"deadline := fdInt(s,{horizon},{horizon});",
                  "d := fdInt(s,2,2); u := fdInt(s,2,2); v := fdInt(s,1,1);",
                  "out := fdInt(s,3,3); back := fdInt(s,5,5);"],
                 ["fdSequenceSetupVars(s,FDVars(x,NIL),FDVars(d,NIL),FDVars(u,FDVars(v,NIL)),"
                  "FDVars(NIL,NIL),FDSetupVarArc(1,2,out,FDSetupVarArc(2,1,back,NIL)),dep,deadline)",
                  f"x.size() = {horizon-9}",f"dep.size() = {horizon-9}"],
                 [("x",3),("d",2),("u",2),("v",1),("dep",0),("deadline",horizon),("out",3),("back",5)])


def sequence_chain(jobs, horizon):
    n = jobs+1
    starts = [f"a{i}" for i in range(2,n+1)]
    successors = [f"u{i}" for i in range(1,n+1)]
    names = ["x","z","deadline"]+starts+successors
    init = [f"x := fdInt(s,0,{horizon});", "z := fdInt(s,0,0);",
            f"deadline := fdInt(s,{horizon},{horizon});"]
    init += [f"{a} := fdInt(s,0,{horizon});" for a in starts]
    init += [f"{u} := fdInt(s,{j},{j});" for u,j in zip(successors,list(range(2,n+1))+[1])]
    travel = linked((f"{i},{i+1 if i<n else 1},x" for i in range(1,n+1)),
                    "FDSetupVarArc")
    # x is used in each delay and duration: n+jobs = 2*jobs+1.
    bound = horizon//(2*jobs+1)
    post = (f"fdSequenceSetupVars(s,{fdvars(starts)},{fdvars(['x']*jobs)},"
            f"{fdvars(successors)},{fdvars(['NIL']*jobs)},{travel},z,deadline)")
    witness = [("x",bound)]+[(a,(2*i+1)*bound) for i,a in enumerate(starts)]
    return model(names,init,[post,f"fdDomainHigh(x.cell.domain) = {bound}"],witness)


cases = [("jobshop 6x4",jobshop(6,4)),("jobshop 8x4",jobshop(8,4)),
         ("routing 6 customers",routing(6)),("routing 8 customers",routing(8)),
         ("wide duration 2001",wide()),
         ("fixed interval 1k",fixed_interval(1000)),
         ("resource interval 1k",resource_interval(1000)),
         ("fixed interval 1b",fixed_interval(1000000000)),
         ("resource interval 1b",resource_interval(1000000000)),
         ("explicit interval 1k",explicit_interval(1000)),
         ("coupled interval 1k",coupled_interval(1000)),
         ("explicit interval 1b",explicit_interval(1000000000)),
         ("coupled interval 1b",coupled_interval(1000000000)),
         ("flexible search 1k",flexible_search(1000)),
         ("flexible search 1b",flexible_search(1000000000)),
         ("sequence interval start 1k",sequence_interval(1000)),
         ("sequence interval coupled 1k",sequence_interval(1000,True)),
         ("sequence interval start 1b",sequence_interval(1000000000)),
         ("sequence interval coupled 1b",sequence_interval(1000000000,True)),
         ("sequence joint 8 1k",sequence_chain(8,1000)),
         ("sequence joint 8 1b",sequence_chain(8,1000000000)),
         ("sequence joint 24 1b",sequence_chain(24,1000000000))]
for label, source in cases:
    if os.environ.get("LEDA_BENCH_CASE","") not in label:
        continue
    with tempfile.NamedTemporaryFile(mode="w",suffix=".led",dir=".",delete=False) as f:
        f.write("\n".join(source)+"\n")
        path = pathlib.Path(f.name)
    try:
        start = time.monotonic()
        result = subprocess.run(sys.argv[1:]+["--clp","-s","32000","-m","100000",str(path)],
                                capture_output=True,text=True,check=True,timeout=180)
        elapsed = time.monotonic()-start
        if not all(token in result.stdout for token in ("posted\n","witness verified\n","execution ended normally")):
            raise RuntimeError(result.stdout+result.stderr)
        print(f"{label:23} {elapsed:.3f}s  witness PASS",flush=True)
    finally:
        path.unlink()
