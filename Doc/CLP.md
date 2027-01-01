# CLP library reference

For language syntax, predicate/trail semantics and compiler compatibility, see [CLEDA.md](CLEDA.md).

## Getting started

All modules are in [Lib/](../Lib/README.md), written in Leda itself. Build once with
`make`; from the repository root run, for example:

```sh
platforms/linux/opt/lc -ILib --clp -s 2000 -m 100000 Test/clp-fd-test.led
platforms/linux/opt/lc -ILib --clp -s 4000 -m 100000 -C /tmp/fd.c Test/clp-fd-test.led
cc -std=c99 -ISrc /tmp/fd.c platforms/linux/opt/libleda.a -o /tmp/fd
/tmp/fd
```

Use the matching host/target compiler and runtime (see [CLEDA.md](CLEDA.md)).
For a program in another directory, supply an appropriate relative or absolute
`-I` path to Lib. Include `std.led` first and only once, then include each
required module once in dependency order. The library modules deliberately do
not include their own dependencies. Increase `-s` for larger combinations
(e.g. 18000 for scheduling/sequence search); `-m` controls the dynamic heap.
The example programs in Test and their reference outputs are executable
specifications; use the compiler options in [Test/Makefile](../Test/Makefile).
The [Picat-derived examples](../Test/Picat/README.md) show finite-domain modeling,
optimization, scheduling, automata and graph constraints in complete programs;
their inventory also distinguishes explicit procedural solutions from facilities
that CLEDA does not provide. Run `make test-picat` or `make test-picat-native`.

### Modeling conventions

- A Boolean-returning solver operation is a CLEDA goal. Use `if goal then`
  to commit the first successful result; use `for goal do` to enumerate and
  restore reversible changes after each solution. Combine posts and search
  with `&`. Failure restores previous domains and constraints, including
  partial changes made during a conjunction.
- Construct a store and variables before posting. Do not mix stores. Populate
  NIL-terminated lists in logical/source order, and do not mutate a list,
  expression or other model data after posting. NIL is not an FDInt or a
  finite-tree term; specific optional fields explicitly accept NIL.
- For finite domains, a successful post means its propagator found no
  contradiction, not that the entire unfinished model has a solution.
  Label every independent decision variable to obtain exact assignments.
  For Boolean truth variables use 0/1. All FD comparison relation codes
  are shared: -2 (<), -1 (<=), 0 (=), 1 (>=), 2 (>), 3 (<>).
- FD arithmetic is native-word modular signed arithmetic except where
  scheduling/time constraints explicitly require representable results.
  Use checked, moderate values for mathematical integer models. Wide ranges
  are compressed; operations doing exact enumeration can still be expensive.
- Class members used as data representations are not automatically stable
  extension APIs. Use the factories, goals, model-list constructors and
  inspection methods documented here. Implementation caches, queue nodes,
  cell/domain fields and solver scratch functions are private by convention.

## Interface catalogue

- [Core domains](#tiny-didactic-solvers), [FD variables](#core-finite-domain-store-and-affine-views), [global constraints](#global-constraints-lists-and-labeling)
- [Linear FD expressions](#linear-fd-expressions-and-boolean-reification), [cardinality](#bounded-and-variable-cardinality), [graphs](#circuits-and-regular-languages), [nonlinear FD expressions](#nonlinear-fd-arithmetic)
- [Scheduling](#fixed-and-flexible-resource-constraints), [sequences and costs](#setup-dependent-sequences-and-routing-cost), [optimization](#generic-optimization-and-interval-splitting)
- [Fixed resource search](#fixed-resource-search), [flexible resource search](#flexible-resource-search-and-makespan), [sequence search](#variable-setup-sequence-labeling-and-optimization)
- [Linear reals](#linear-real-expressions-and-projection), [real optimization](#linear-real-optimization), [finite-tree terms](#finite-tree-terms-and-unification)
- [Result records](#read-only-result-records), [advanced extensions](#advanced-finite-domain-extensions), [modeling guide](#modeling-guide-and-implementation-notes)


The following declarations are model-facing entry points in each module.
Method declarations are listed under their receiver class; constructors are
shown as calls with field types (Leda uses positional constructors). For
detailed semantics, algorithm limits and worked examples, see the later
sections. Follow the links to inspect full, runnable regression programs.

### Tiny didactic solvers

Source: [`clp-domains.led`](../Lib/clp-domains.led). Include after `std.led`.

Simple explicit integer choices and reversible interval aliasing. Construct separate intervals with parent NIL; read bounds from representative(). These are teaching models rather than persistent general constraint graphs.

Examples: [`clp-domains-test.led`](../Test/clp-domains-test.led).

```leda
ClpInterval(lower: real, upper: real, parent: ClpInterval)
function clpInt(low, high : integer)->ClpInt;

{ ClpInt methods }
function exclude(n : integer)->boolean;
function select()->boolean;
function value()->integer;
function size()->integer;

{ ClpInterval methods }
function representative()->ClpInterval;
function equals(other : ClpInterval)->boolean;
```

### Core finite-domain store and affine views

Source: [`clp-fd.led`](../Lib/clp-fd.led). Include after `std.led`.

Create one store per model. Inclusive fdInt bounds must be nonempty; use factory functions, not FDInt/FDCell/FDStore constructors. FDInt.plus/minus share a cell. post(other,true) means equality, false means disequality. selectOrdered enumerates base values; shifted view order may wrap. size saturates at the largest signed word; asString enumerates every value and is for small domains only. fdPropagate settles pending propagation.

Examples: [`clp-fd-test.led`](../Test/clp-fd-test.led), [`clp-fd-compressed.led`](../Test/clp-fd-compressed.led).

```leda
FDValue(number: integer, next: FDValue)
function newFDStore()->FDStore;
function fdInt(store : FDStore, low, high : integer)->FDInt;
function fdPropagate(s : FDStore)->boolean;

{ FDInt methods }
function plus(n : integer)->FDInt;
function minus(n : integer)->FDInt;
function post(other : FDInt, equal : boolean)->boolean;
function equals(other : FDInt)->boolean;
function notEquals(other : FDInt)->boolean;
function exclude(n : integer)->boolean;
function selectOrdered(descending : boolean)->boolean;
function select()->boolean;
function singleton()->boolean;
function value()->integer;
function size()->integer;
function contains(n : integer)->boolean;
function asString()->string;
```

### Global constraints, lists and labeling

Source: [`clp-fd-global.led`](../Lib/clp-fd-global.led). Include after `clp-fd.led`.

All list lengths and tuple arities must agree where applicable. fdFromValues sorts/deduplicates. Bind/restrict operate on actual (shifted) values. fdOptimalValue is a lower-level probe returning a singleton FDValue with the optimum raw base value (add the objective offset to obtain the actual value), or NIL; it retains no model bindings; fdOptimize enumerates optimal assignments. fdGlobal is an advanced exact constraint with an optional reversed-prefix pruning callback and a required full-tuple acceptance callback; callbacks must be pure.

Examples: [`clp-fd-global-test.led`](../Test/clp-fd-global-test.led).

```leda
FDVars(item: FDInt, next: FDVars)
FDRows(row: FDValue, next: FDRows)
function fdVars(q : array[FDInt])->FDVars;
function fdFromValues(s : FDStore, values : FDValue)->FDInt;
function fdBind(x : FDInt, value : integer)->boolean;
function fdRestrict(x : FDInt, low,high : integer)->boolean;
function fdAllDifferent(s : FDStore, vars : FDVars)->boolean;
function fdSum(s : FDStore, vars : FDVars, rel,target : integer)->boolean;
function fdScalar(s : FDStore, vars : FDVars, coeff : FDValue, rel,target : integer)->boolean;
function fdCompareVars(s : FDStore, a,b : FDInt, rel : integer)->boolean;
function fdReifyCompare(s : FDStore, a,b : FDInt, rel : integer, truth : FDInt)->boolean;
function fdTable(s : FDStore, vars : FDVars, rows : FDRows)->boolean;
function fdElement(s : FDStore, index,value : FDInt, items : FDValue)->boolean;
function fdCount(s : FDStore, vars : FDVars, value : integer, count : FDInt)->boolean;
function fdCardinality(s : FDStore, vars : FDVars, keys,counts : FDValue)->boolean;
function fdLabel(s : FDStore, vars : FDVars, firstFail,descending : boolean)->boolean;
function fdOptimalValue(s : FDStore, vars : FDVars, objective : FDInt, minimize : boolean)->FDValue;
function fdOptimize(s : FDStore, vars : FDVars, objective : FDInt, minimize : boolean)->boolean;
function fdGlobal(s : FDStore, vars : FDVars, prefix, accept : function(FDValue)->boolean)->boolean;
```

### Linear FD expressions and Boolean reification

Source: [`clp-fd-expr.led`](../Lib/clp-fd-expr.led). Include after `clp-fd-global.led`.

Linear expression construction is immutable. Use arithmetic and comparison operators or the listed methods. Comparisons are goals that post constraints; Boolean composition constrains 0/1 variables, not ordinary Boolean values. fdScalarBounds is the weaker/faster bounds alternative to exact fdScalar.

Examples: [`clp-fd-expr-test.led`](../Test/clp-fd-expr-test.led), [`clp-fd-advanced-test.led`](../Test/clp-fd-advanced-test.led).

```leda
function fdExpr(x : FDInt)->FDExpr;
function fdConst(s : FDStore, n : integer)->FDExpr;
function fdScalarBounds(s : FDStore, vars : FDVars, coeff : FDValue, rel,target : integer)->boolean;
function fdBoolNot(s : FDStore, a,z : FDInt)->boolean;
function fdBoolAnd(s : FDStore, a,b,z : FDInt)->boolean;
function fdBoolOr(s : FDStore, a,b,z : FDInt)->boolean;
function fdBoolXor(s : FDStore, a,b,z : FDInt)->boolean;
function fdBoolImplies(s : FDStore, a,b,z : FDInt)->boolean;
function fdBoolEquiv(s : FDStore, a,b,z : FDInt)->boolean;

{ FDExpr methods }
function plus(other : FDExpr)->FDExpr;
function minus(other : FDExpr)->FDExpr;
function times(k : integer)->FDExpr;
function negation()->FDExpr;
function shift(k : integer)->FDExpr;
function post(other : FDExpr, rel : integer)->boolean;
function equals(other : FDExpr)->boolean;
function notEquals(other : FDExpr)->boolean;
function less(other : FDExpr)->boolean;
function lessEqual(other : FDExpr)->boolean;
function greater(other : FDExpr)->boolean;
function greaterEqual(other : FDExpr)->boolean;
function reify(other : FDExpr, rel : integer, truth : FDInt)->boolean;
```

### Bounded and variable cardinality

Source: [`clp-fd-cardinality.led`](../Lib/clp-fd-cardinality.led). Include after `clp-fd-global.led`.

Closed cardinality: only the keys may occur. The lower/upper or count variable lists correspond positionally to distinct keys; occurrence counts are nonnegative.

Examples: [`clp-fd-propagation-test.led`](../Test/clp-fd-propagation-test.led).

```leda
function fdCardinalityBounds(s : FDStore, vars : FDVars, keys,lower,upper : FDValue)->boolean;
function fdCardinalityVars(s : FDStore, vars : FDVars, keys : FDValue, counts : FDVars)->boolean;
```

### Circuits and regular languages

Source: [`clp-fd-graph.led`](../Lib/clp-fd-graph.led). Include after `clp-fd-global.led`.

Successor vertices are one-based; fdCircuit requires one cycle visiting all vertices, fdSubcircuit permits self-loops for omitted vertices. The automaton consumes actual values in list order, accepts listed final states and requires deterministic transitions. fdAutomaton is an alias of fdRegular.

Examples: [`clp-fd-graph-test.led`](../Test/clp-fd-graph-test.led).

```leda
FDTransition(source: integer, symbol: integer, target: integer, next: FDTransition)
function fdCircuit(s : FDStore, vars : FDVars)->boolean;
function fdSubcircuit(s : FDStore, vars : FDVars)->boolean;
function fdRegular(s : FDStore, vars : FDVars, initial : integer, finals : FDValue, transitions : FDTransition)->boolean;
function fdAutomaton(s : FDStore, vars : FDVars, initial : integer, finals : FDValue, transitions : FDTransition)->boolean;
```

### Nonlinear FD arithmetic

Source: [`clp-fd-nonlinear.led`](../Lib/clp-fd-nonlinear.led). Include after `clp-fd-expr.led`.

Build expression trees without introducing auxiliary FD cells. Products, quotient, remainder and square use native integer arithmetic; a zero divisor gives no support. Comparison and reification are persistent goals.

Examples: [`clp-fd-graph-test.led`](../Test/clp-fd-graph-test.led).

```leda
function fdNonlinear(x : FDInt)->FDNonlinear;
function fdNonlinearConst(s : FDStore, n : integer)->FDNonlinear;

{ FDNonlinear methods }
function plus(other : FDNonlinear)->FDNonlinear;
function minus(other : FDNonlinear)->FDNonlinear;
function times(other : FDNonlinear)->FDNonlinear;
function divide(other : FDNonlinear)->FDNonlinear;
function remainder(other : FDNonlinear)->FDNonlinear;
function square()->FDNonlinear;
function negation()->FDNonlinear;
function post(other : FDNonlinear, rel : integer)->boolean;
function equals(other : FDNonlinear)->boolean;
function notEquals(other : FDNonlinear)->boolean;
function less(other : FDNonlinear)->boolean;
function lessEqual(other : FDNonlinear)->boolean;
function greater(other : FDNonlinear)->boolean;
function greaterEqual(other : FDNonlinear)->boolean;
function reify(other : FDNonlinear, rel : integer, truth : FDInt)->boolean;
```

### Fixed and flexible resource constraints

Source: [`clp-fd-schedule.led`](../Lib/clp-fd-schedule.led). Include after `clp-fd-expr.led`.

Times are integer and ends must not wrap. Present tasks use half-open intervals; zero duration consumes no resource. NIL presence means mandatory, otherwise 0/1; NIL finish means implicit end. Variable duration, demand and capacity are nonnegative, even for absent activities. The explicit finish is constrained only when present.

Examples: [`clp-fd-advanced-test.led`](../Test/clp-fd-advanced-test.led), [`clp-fd-flexible-test.led`](../Test/clp-fd-flexible-test.led), [`clp-fd-resource-test.led`](../Test/clp-fd-resource-test.led).

```leda
FDTask(start: FDInt, duration: integer, demand: integer, next: FDTask)
FDVarTask(start: FDInt, duration: FDInt, demand: FDInt, presence: FDInt, next: FDVarTask)
FDResourceTask(start: FDInt, duration: FDInt, demand: FDInt, presence: FDInt, finish: FDInt, next: FDResourceTask)
function fdCumulative(s : FDStore, tasks : FDTask, capacity : integer)->boolean;
function fdDisjunctive(s : FDStore, starts : FDVars, durations : FDValue)->boolean;
function fdNoOverlap(s : FDStore, a : FDInt, ad : integer, b : FDInt, bd : integer)->boolean;
function fdCumulativeVars(s : FDStore, tasks : FDVarTask, capacity : integer)->boolean;
function fdCumulativeCapacity(s : FDStore, tasks : FDVarTask, capacity : FDInt)->boolean;
function fdCumulativeResource(s : FDStore, tasks : FDResourceTask, capacity : FDInt)->boolean;
function fdOptionalTask(s : FDStore, start : FDInt, duration,demand : integer, presence : FDInt, next : FDVarTask)->FDVarTask;
```

### Setup-dependent sequences and routing cost

Source: [`clp-fd-sequence.led`](../Lib/clp-fd-sequence.led). Include after `clp-fd-schedule.led`, `clp-fd-graph.led`.

Vertex 1 is the depot; real jobs are 2..n, with corresponding list positions. Omitted jobs self-loop. Directed setup arcs can be sparse (missing real arcs are forbidden). Variable setup model permits depot time bounds and costs are separate from time. See the sequence sections below for exact depot/list conventions.

Examples: [`clp-fd-sequence-test.led`](../Test/clp-fd-sequence-test.led), [`clp-fd-seqvars-test.led`](../Test/clp-fd-seqvars-test.led), [`clp-fd-vrptw-opt.led`](../Test/clp-fd-vrptw-opt.led).

```leda
FDSetupArc(source: integer, target: integer, delay: integer, next: FDSetupArc)
FDSetupVarArc(source: integer, target: integer, delay: FDInt, next: FDSetupVarArc)
function fdSequenceSetup(s : FDStore, starts : FDVars, durations : FDValue, successors : FDVars, setups : FDSetupArc)->boolean;
function fdSequenceSetupOptional(s : FDStore, starts : FDVars, durations : FDValue, successors,presences : FDVars, setups : FDSetupArc)->boolean;
function fdSequenceSetupVars(s : FDStore, starts,durations,successors,presences : FDVars, setups : FDSetupVarArc, departure,deadline : FDInt)->boolean;
function fdSequenceCost(s : FDStore, successors : FDVars, costs : FDRows, total : FDInt)->boolean;
```

### Generic optimization and interval splitting

Source: [`clp-fd-search.led`](../Lib/clp-fd-search.led). Include after `clp-fd-global.led`.

Value functions return NIL if there is no solution and restore the original model. Goal functions enumerate every optimum; minimize=false means maximize. Split search partitions runs rather than immediately selecting individual values. Include all decision variables needed for feasibility.

Examples: [`clp-fd-advanced-test.led`](../Test/clp-fd-advanced-test.led), [`clp-fd-compressed.led`](../Test/clp-fd-compressed.led).

```leda
function fdBranchBoundValue(s : FDStore, vars : FDVars, objective : FDInt, minimize : boolean)->integer;
function fdBranchBound(s : FDStore, vars : FDVars, objective : FDInt, minimize : boolean)->boolean;
function fdSplitLabel(s : FDStore, vars : FDVars, descending : boolean)->boolean;
function fdSplitBranchBoundValue(s : FDStore, vars : FDVars, objective : FDInt, minimize : boolean)->integer;
function fdSplitBranchBound(s : FDStore, vars : FDVars, objective : FDInt, minimize : boolean)->boolean;
```

### Fixed-resource search

Source: [`clp-fd-schedule-search.led`](../Lib/clp-fd-schedule-search.led). Include after `clp-fd-schedule.led`, `clp-fd-search.led`.

Supply descriptors for the same resources already posted to the store. They are search hints, not substitutes for constraints. Labeling adds the referenced start cells automatically. Branch-and-bound value probes undo their bindings.

Examples: [`clp-fd-schedule-search-test.led`](../Test/clp-fd-schedule-search-test.led), [`clp-fd-jobshop.led`](../Test/clp-fd-jobshop.led).

```leda
FDSearchResource(tasks: FDTask, capacity: integer, next: FDSearchResource)
function fdScheduleLabel(s : FDStore, vars : FDVars, resources : FDSearchResource)->boolean;
function fdScheduleBranchBoundValue(s : FDStore, vars : FDVars, resources : FDSearchResource, objective : FDInt, minimize : boolean)->integer;
function fdScheduleBranchBound(s : FDStore, vars : FDVars, resources : FDSearchResource, objective : FDInt, minimize : boolean)->boolean;
```

### Flexible-resource search and makespan

Source: [`clp-fd-flex-search.led`](../Lib/clp-fd-flex-search.led). Include after `clp-fd-schedule.led`, `clp-fd-search.led`.

Same posted tasks/capacity, including optional jobs. Makespan is an upper bound on the ends of present jobs, not an equality; minimizing gives the minimum finish bound. Search includes descriptor variables and uses resource-order decisions where valid.

Examples: [`clp-fd-flex-search-test.led`](../Test/clp-fd-flex-search-test.led).

```leda
FDSearchFlexResource(tasks: FDResourceTask, capacity: FDInt, next: FDSearchFlexResource)
function fdFlexibleScheduleLabel(s : FDStore,vars : FDVars,r : FDSearchFlexResource)->boolean;
function fdFlexibleScheduleBranchBoundValue(s : FDStore,vars : FDVars,r : FDSearchFlexResource, objective : FDInt,minimize : boolean)->integer;
function fdFlexibleScheduleBranchBound(s : FDStore,vars : FDVars,r : FDSearchFlexResource, objective : FDInt,minimize : boolean)->boolean;
function fdFlexibleScheduleMakespan(s : FDStore,r : FDSearchFlexResource,objective : FDInt)->boolean;
```

### Variable-setup sequence labeling and optimization

Source: [`clp-fd-sequence-search.led`](../Lib/clp-fd-sequence-search.led). Include after `clp-fd-sequence.led`, `clp-fd-search.led`.

Use descriptors for already posted variable-setup sequences. Search chooses presence, arcs and timing decisions, then other variables. Descriptor variables are added automatically; independent cost/objective variables should be in vars.

Examples: [`clp-fd-sequence-search-test.led`](../Test/clp-fd-sequence-search-test.led), [`clp-fd-vrptw-opt.led`](../Test/clp-fd-vrptw-opt.led).

```leda
FDSearchSequence(starts: FDVars, durations: FDVars, successors: FDVars, presences: FDVars, setups: FDSetupVarArc, departure: FDInt, deadline: FDInt, next: FDSearchSequence)
function fdVariableSequenceLabel(s : FDStore,vars : FDVars,r : FDSearchSequence)->boolean;
function fdVariableSequenceBranchBoundValue(s : FDStore,vars : FDVars,r : FDSearchSequence, objective : FDInt,minimize : boolean)->integer;
function fdVariableSequenceBranchBound(s : FDStore,vars : FDVars,r : FDSearchSequence, objective : FDInt,minimize : boolean)->boolean;
```

### Linear real expressions and projection

Source: [`clp-linear.led`](../Lib/clp-linear.led). Include after `std.led`.

One store for 1–16 indexed variables; real constants and arithmetic by constants only. Goals post persistent linear comparisons. Read LRStore.status and the LRBounds fields below. This is floating-point Fourier–Motzkin projection, not exact rational arithmetic.

Examples: [`clp-linear-test.led`](../Test/clp-linear-test.led).

```leda
function newLRStore(n : integer)->LRStore;
function lrVar(s : LRStore, i : integer)->LRExpr;
function lrConst(s : LRStore, v : real)->LRExpr;

{ LRExpr methods }
function good()->boolean;
function plus(other : LRExpr)->LRExpr;
function minus(other : LRExpr)->LRExpr;
function times(k : real)->LRExpr;
function divide(k : real)->LRExpr;
function negation()->LRExpr;
function shift(k : real)->LRExpr;
function equals(other : LRExpr)->boolean;
function lessEqual(other : LRExpr)->boolean;
function less(other : LRExpr)->boolean;
function greaterEqual(other : LRExpr)->boolean;
function greater(other : LRExpr)->boolean;
function notEquals(other : LRExpr)->boolean;
function between(lo, hi : real)->boolean;
function bind(v : real)->boolean;
function bounds()->LRBounds;

{ LRBounds methods }
function asString()->string;
```

### Linear real optimization

Source: [`clp-linear-opt.led`](../Lib/clp-linear-opt.led). Include after `clp-linear.led`.

lrOptimum inspects the bound without posting; lrOptimize posts only an attained optimum, and lexicographic optimization rolls back on failure. See the status codes below, including unattained and unbounded.

Examples: [`clp-linear-opt-test.led`](../Test/clp-linear-opt-test.led).

```leda
LRObjectives(expr: LRExpr, minimize: boolean, next: LRObjectives)
function lrOptimum(expr : LRExpr, minimize : boolean)->LROptimum;
function lrOptimize(expr : LRExpr, minimize : boolean)->boolean;
function lrLexOptimize(s : LRStore, goals : LRObjectives)->boolean;
```

### Finite-tree terms and unification

Source: [`clp-tree.led`](../Lib/clp-tree.led). Include after `std.led`.

Construct terms with the factories (NIL is only a list terminator). Equality unifies with an occurs check; identical compares without binding; notEquals negates current unifiability rather than posting delayed disequality. ftAppend and ftMember are nondeterministic list relations.

Examples: [`clp-tree-test.led`](../Test/clp-tree-test.led).

```leda
function ftVar(name : string)->FTTerm;
function ftAtom(name : string)->FTTerm;
function ftInt(n : integer)->FTTerm;
function ftArg(t : FTTerm, more : FTArgs[FTTerm])->FTArgs[FTTerm];
function ftCompound(name : string, args : FTArgs[FTTerm])->FTTerm;
function ftUnary(name : string, a : FTTerm)->FTTerm;
function ftBinary(name : string, a, b : FTTerm)->FTTerm;
function ftNil()->FTTerm;
function ftCons(a, b : FTTerm)->FTTerm;
function ftAppend(a, b, c : FTTerm)->boolean;
function ftMember(x, xs : FTTerm)->boolean;

{ FTTerm methods }
function walk()->FTTerm;
function unbound()->boolean;
function ground()->boolean;
function equals(other : FTTerm)->boolean;
function identical(other : FTTerm)->boolean;
function notEquals(other : FTTerm)->boolean;
function freshCopy()->FTTerm;
function asString()->string;
```

### Read-only result records

| Record | Fields and interpretation |
| --- | --- |
| `LRStore` | `status: integer` — 1 successful post, 0 infeasible, -1 invalid/limited; the diagnostic is not trailed. |
| `LRBounds` | `status: integer` (1/0/-1); `hasLower, hasUpper: boolean`; `lower, upper: real`; `lowerOpen, upperOpen: boolean`. Read numeric endpoints only if their presence flag is true and status is 1. `asString()` provides a diagnostic interval. |
| `LROptimum` | `status: integer` (1 attained, 2 unattained, 3 unbounded, 0 infeasible, -1 invalid/unavailable); `value: real` meaningful for 1 or 2. |
| `ClpInterval` | Read `lower, upper: real` from the representative, not the original alias. |

### Advanced finite-domain extensions

Most models do not need to touch domains directly. Implement custom
constraints via `fdGlobal` when possible. A more specialized propagator
may use the queue extension interface documented under [Incremental
propagation queue](#incremental-propagation-queue). This interface requires
immutable canonical raw-domain runs and complete dependency registration.
The cell's domain is in base coordinates (subtract the view's modular
offset for raw values). Do not use the low-level selection helpers with
unfiltered domains, or expand a live domain directly.

```leda
function fdPostHook(s : FDStore, vars : FDVars,
                    run : function(byRef boolean)->boolean)->boolean;
function fdSetDomain(cell : FDCell, d : FDDomain)->boolean;
function fdDrain(s : FDStore)->boolean;
function fdPropagate(s : FDStore)->boolean;
```

`FDDomain(low,high,next)` is an immutable list node for an inclusive signed
run. The supported utility operations below construct or inspect such lists;
NIL denotes empty. Any domains handed to solver internals must be sorted,
disjoint and nonadjacent. Prefer the public postings in ordinary applications.

```leda
function fdDomainRange(low,high : integer)->FDDomain;
function fdDomainSame(p,q : FDDomain)->boolean;
function fdDomainContains(p : FDDomain, n : integer)->boolean;
function fdDomainSingleton(p : FDDomain)->boolean;
function fdDomainHigh(p : FDDomain)->integer;
function fdDomainSize(p : FDDomain)->integer;
function fdDomainPack(p : FDValue)->FDDomain;
function fdDomainValues(p : FDDomain)->FDValue;
function fdDomainShift(p : FDDomain, shift : integer)->FDDomain;
function fdDomainIntersect(p,q : FDDomain, shift : integer)->FDDomain;
function fdDomainRemove(p : FDDomain, n : integer)->FDDomain;
function fdDomainSubtract(p,q : FDDomain, shift : integer)->FDDomain;
function fdDomainRestrict(p : FDDomain, offset,low,high : integer)->FDDomain;
function fdDomainSubset(p,q : FDDomain)->boolean;
```

Shifted intersection/subtraction compare the left values plus shift to right values; restriction keeps raw values whose actual value plus offset is in the inclusive bounds. Pack requires sorted unique input; fdDomainValues expands all values. See [the compressed-domain regression](../Test/clp-fd-compressed.led) and [queue test](../Test/clp-fd-queue.led).

## Modeling guide and implementation notes

These descriptions retain the development history of the solver. Later compressed-domain, queue, scheduling and sequence sections supersede earlier implementation details; the catalogue above is the current model-facing interface.

### User-defined constraint solvers


`Lib/clp-domains.led` implements two sample solver classes entirely in Leda, not in C:

- `ClpInt`: finite integer domains, reversible removal and enumeration. [`clp-domains-test.led`](../Test/clp-domains-test.led)
  prunes the remaining columns of an 8-queens problem and obtains the independently known 92
  solutions.
- `ClpInterval`: real interval intersection, reversible parent links for unified variables, and
  representative lookup. The age problem from the CLEDA paper gives \[54,55\], with bounds and
  aliases restored after exhaustive search.

`Lib/clp-fd.led` is a reusable finite-domain solver, also written in Leda. Each `FDStore` holds
a model's reversible constraint graph, and each `FDInt` has a finite integer domain. For
example:

```leda
include "std.led";
include "clp-fd.led";
var s : FDStore;
    x, y : FDInt;
begin
    s := newFDStore();
    x := fdInt(s, 1, 4);
    y := fdInt(s, 1, 4);
    for x+1 = y & x.select() & y.select() do
        print("" + x.value() + " " + y.value() + "\n");
end;
```

- Equality and disequality constraints remain active when committed. Adding a constraint,
  excluding a value, or selecting a value propagates through the graph until no domain changes.
  Failure and backtracking restore both the domains and the edges. Shifted views such as `x+1`
  refer to the same underlying variable, not an independent domain.
- Equality paths track relative offsets, reject inconsistent cycles, and detect contradictions
  against posted disequalities. Equality filters unsupported values; disequality removes the
  corresponding value when an endpoint becomes singleton.
- `select()` enumerates a domain; `singleton()`, `size()`, `contains(n)` and `asString()`
  inspect it. Use `value()` only for a singleton. Operations on variables from different stores
  fail. Offset arithmetic follows Leda's modular machine-integer semantics.
- The independent expected results in [`clp-fd.ref`](../Test/clp-fd.ref) cover transitive shifted equality,
  incompatible constraints, restoration on failure, 72 four-colorings of the paper's five-region
  map, and all 92 eight-queen solutions using posted row and diagonal constraints.

### Global finite-domain constraints and search

Include `clp-fd-global.led` after `clp-fd.led` (and `std.led`). The new library follows the
modeling conventions of SWI-Prolog CLP(FD) and Picat CP, but uses ordinary Leda classes and
predicates. No foreign solver or new compiler/runtime primitives are needed.

```leda
include "std.led";
include "clp-fd.led";
include "clp-fd-global.led";
var s : FDStore;
    a,b,c : FDInt;
    vars : FDVars;
begin
    s := newFDStore();
    a := fdInt(s,1,2); b := fdInt(s,1,2); c := fdInt(s,1,3);
    vars := FDVars(a,FDVars(b,FDVars(c,NIL)));
    if fdAllDifferent(s,vars) then
        print(c.asString()); // 3: Hall-set pruning before labeling
    for fdLabel(s,vars,true,false) do
        print("" + a.value() + " " + b.value() + " " + c.value() + "\n");
end;
```

- `FDVars(x,rest)` constructs an ordered variable list, and `fdVars(a)` converts a
  standard-library array of FDInt values (in its index order). `FDValue(n,rest)` constructs a
  tuple or integer list. Both end in NIL. `fdFromValues(s,values)` creates a sparse domain,
  sorting and removing duplicates. `fdBind(x,n)` and `fdRestrict(x,lo,hi)` narrow domains.
- `fdAllDifferent(s,vars)` enforces pairwise distinct values, using a bipartite augmenting-path
  matching test for every candidate on independent cells. It detects Hall sets (including
  infeasibility) without requiring labeling. Repeated affine views of the same cell instead use
  exact support search with a distinct-prefix test, so `x,x+1` and `x,x` have the correct
  different semantics.
- `fdSum(s,vars,rel,target)` and `fdScalar(s,vars,coeff,rel,target)` constrain a sum or integer
  scalar product against a constant. The relation codes are -2 for `<`, -1 for `<=`, 0 for `=`, 1 for `>=`, 2 for `>`, and 3 for `<>`. `fdCompareVars(s,a,b,rel)` compares variable
  expressions; `fdReifyCompare(s,a,b,rel,truth)` additionally relates the comparison to a
  finite-domain truth value (0 or 1), propagating both ways.
- `fdTable(s,vars,rows)` posts an allowed-tuples constraint. A row is an FDValue list in
  variable order; `FDRows(row,rest)` builds the row list. A row with incompatible arity is
  invalid; no rows means failure. `fdElement(s,index,value,items)` constrains a one-based index
  into a constant integer list, including duplicate item values.
- `fdCount(s,vars,value,count)` relates the number of occurrences of a constant to an FDInt.
  `fdCardinality(s,vars,keys,counts)` constrains every listed key to its fixed occurrence count,
  disallowing unlisted values. Keys must be distinct, counts nonnegative, and their sum must
  equal the number of positions. For independent base cells this uses bipartite network flow:
  each demanded occurrence supplies one unit slot and augmenting paths find a complete
  assignment. Fixing each candidate and checking flow gives generalized arc consistency without
  enumerating tuples. Repeated affine cells retain exact support search.
- `fdLabel(s,vars,firstFail,descending)` labels the specified variables with backtracking. First
  fail chooses the smallest nonsingleton domain (ties in list order), otherwise it follows list
  order; descending reverses the order of base-domain values. Include every variable needed to
  solve the model. Repeated views do not produce duplicate label choices.
- `fdOptimize(s,vars,objective,minimize)` tries possible objective values in numeric order
  (minimum when true, maximum otherwise), probing whether the remaining specified variables can
  be labeled. Probes restore all reversible bindings; the first feasible objective is then fixed
  and all its optimal assignments can be enumerated. Include all decision variables in vars,
  including any otherwise unobserved ones needed for feasibility. This is finite enumeration,
  not branch-and-bound or an industrial optimization solver.

All these posts are persistent and participate with the original binary edges in the same
monotone fixed point. The store's `hooks` list contains trailed registrations; `newFDStore()`
initializes the store and propagation queue. Use the factory instead of constructing
FDStore/FDCell/FDHook records directly; their internal fields are not a stable API. The matching
and table propagators remove values without support. Other global constraints use a reusable
exact support search, checking aliases and affine offsets consistently. The advanced
`fdGlobal(s,vars,prefix,accept)` interface accepts pure deterministic Boolean callbacks: accept
receives a complete tuple in source order; the optional prefix receives a reversed partial tuple
and may reject it only if no extension can satisfy accept. Callbacks must not change solver
state. All input lists and captured model data are immutable by convention after posting.

These are explicit finite domains and propagation is local to each constraint, not complete
inference across every combination of constraints. Scalar products and general support searches
can grow exponentially; large domains and deep searches can exhaust the existing runtime root or
stack limits. Arithmetic intentionally uses Leda native-word modular integers; use values and
coefficients whose mathematical results fit if ordinary unbounded integer arithmetic is desired.
There is no arbitrary precision or general nonlinear expression parser; see the additional
libraries below. The tests cover Hall pruning, matching, aliasing, arithmetic, reification,
cardinality, sparse domains, optimization ties, four queens, interaction with existing edges,
rollback, and forced garbage collection on both backends.

For independent verification of supported domains and solution counts, run
`python3 clp-fd-global-check.py ../platforms/linux/opt/lc -I../Lib` from `Test/`. The optional oracle
generates 36 small models and compares propagation and labeling with exhaustive Python
enumeration, including shifted aliases.

References for library design:

- [SWI-Prolog CLP(FD) manual](https://www.swi-prolog.org/pldoc/man?section=clpfd)
- [Constraint Solving and Planning with
  Picat](https://picat-lang.org/picatbook2015/constraint_solving_and_planning_with_picat.pdf)

### Composable FD expressions and bounds propagation

Include `clp-fd-expr.led` after `clp-fd-global.led`. This library constructs immutable,
normalized linear expressions over finite-domain cells. Like the original affine views,
coefficients and constant terms use native-word modular arithmetic. A cell can occur in more
than one operand: its coefficients and offsets are combined, rather than treating aliases as
independent variables.

```leda
include "std.led";
include "clp-fd.led";
include "clp-fd-global.led";
include "clp-fd-expr.led";
var s : FDStore;
    a,b : FDInt;
    x,y : FDExpr;
begin
    s := newFDStore();
    a := fdInt(s,0,20); b := fdInt(s,0,20);
    x := fdExpr(a); y := fdExpr(b);
    if x*2+y*3 = fdConst(s,12) then
        for fdLabel(s,FDVars(a,FDVars(b,NIL)),true,false) do
            print("" + a.value() + " " + b.value() + "\n");
end;
```

- `fdExpr(x)` lifts an FDInt, including its affine offset; `fdConst(s,n)` makes a constant.
  Expressions support `+` and `-` between expressions, unary minus, multiplication by an integer
  constant, and `shift(n)` for an integer offset. They support all six comparisons as persistent
  goals, or `e.post(f,rel)` with the original relation codes (-2, -1, 0, 1, 2, 3).
- `fdScalarBounds(s,vars,coeff,rel,target)` provides the new bounds propagator directly for
  scalar-product constraints. The existing `fdScalar` and `fdSum` remain exact-support
  propagators; their stronger filtering semantics are intentionally unchanged.
- The new propagator constructs checked lower and upper bounds from each cell's domain extrema.
  For each distinct base cell it computes bounds on the remaining terms once, and tests
  candidates against those bounds. Equality/disequality normalize the modular difference; signed
  order comparisons check the two expressions separately. Compared with the Cartesian-product
  support search this is polynomial in the number of terms and explicit domain sizes in the
  usual non-overflow case.
- Bounds can include values missing from a sparse domain; propagation is not generalized arc
  consistency and may retain candidates that cannot extend to a solution. Labeling all decision
  variables still gives exact solutions. If checked interval arithmetic cannot prove the overall
  bounds are safe (e.g. possible signed wraparound), use the existing exact modular support
  search. A candidate whose reordered interval calculation is unsafe is conservatively retained,
  never incorrectly discarded. At singleton assignments the check is exact. The separate
  nonlinear expression library below handles products and other non-linear operations without
  changing the linear API.
- `e.reify(f,rel,truth)` posts a two-way reified comparison: the truth FDInt is constrained to 0
  or 1. Its value restricts the expressions and their possible comparison outcomes restrict it.
  Aliasing truth with an expression cell is supported. `fdBoolNot(s,a,z)` and `fdBoolAnd`,
  `fdBoolOr`, `fdBoolXor`, `fdBoolImplies` and `fdBoolEquiv(s,a,b,z)` compose reified conditions
  with small exact truth tables. Non-Boolean domain values are removed. A truth value can itself
  participate in multiple arithmetic/Boolean constraints.

### Scheduling

Include `clp-fd-schedule.led` after the expression library. `FDTask(start,duration,demand,next)`
constructs a list of tasks, with finite-domain start times, constant nonnegative integer
durations and resource demands. `fdCumulative(s,tasks,capacity)` constrains their simultaneous
load not to exceed a nonnegative constant capacity. `fdDisjunctive(s,starts,durations)` is the
single-machine specialization over a list of FDInt starts and a matching FDValue duration list;
`fdNoOverlap(s,a,durationA,b,durationB)` is the two-task convenience predicate. All three are
persistent constraints.

Tasks occupy half-open integer-time intervals: adjacent tasks may share an endpoint and
zero-duration tasks consume no resource. Negative start times are allowed. A task's mathematical
end time must be representable as a signed native-word integer, so overflowing starts are pruned
rather than wrapping an interval. Capacity checks avoid overflow too. Negative
durations/demands, incompatible stores and malformed lists are rejected.

The propagator builds a time table on the sorted endpoints of compulsory intervals (latest start
to earliest end), not on individual time units. For each constant-load segment it subtracts the
tested task's original compulsory contribution. If the remaining load plus the tested demand
exceeds capacity, that task cannot overlap the segment; move affected start-range extrema to the
segment boundaries. The time table is checked before and after energy reasoning. When all starts
are singleton the first compulsory check is exact and the energy and edge sweeps can be skipped.

Energetic reasoning checks distinct windows from earliest starts to latest finishes. Minimum
possible overlap of a task with a window is the smaller overlap at its two start-domain extrema;
the sum of unavoidable resource-time products must fit capacity times window width. Window
widths or budgets exceeding the signed native-word range are skipped conservatively, and
representable budgets are decremented without overflowing. Forward and backward unary edge
finding also packs mutually incompatible tasks in release/deadline order. Tasks demanding more
than half the capacity form a unary resource; for each other task incompatible with every member
of such a subset, the propagator checks whether it must precede or follow that subset. For
general cumulative demands, energetic edge bounds reserve the minimum unavoidable energy of all
other activities in each window. The residual energy divided by the tested demand bounds its
overlap. If a start-domain extreme is in the forbidden overlap interval, the scratch start range
is tightened to the corresponding edge. The time-table/energy sweeps also use the compulsory
start and finish breakpoints as either window boundary. The minimum overlap reservation already
contains compulsory energy and the minimum unavoidable free-part energy, including tasks that
meet only part of the window: compulsory energy must not be added again. On a given window this
reservation is at least as strong as counting the compulsory profile plus the entire free energy
of activities contained in the window. Two bounded sweeps alternate energetic edge bounds with
freshly built compulsory profiles. For fewer than 16 positive-resource activities, the existing
exhaustive endpoint-window filter remains in use. For larger sets the quadratic time-table
edge-finding (TTEF) pass sorts activities once by descending earliest start, then scans those
starts for each distinct latest completion. The scan cumulatively integrates the compulsory
profile and adds the free energy of activities contained in the window, without counting their
compulsory parts twice. A second scan in ascending earliest-start order keeps the minimum slack
among windows with left \<= the tested activity's earliest start. For each noncontained activity
its own compulsory overlap and its extra earliest-start energy depend only on the right
boundary. This derives every eligible contained-free-energy directional bound in quadratic time,
rather than updating only the largest-energy candidate (or losing ties). The backward pass
reflects endpoint coordinates with -1-x (safe at the signed minimum), deriving corresponding
latest-start bounds. Bounds are collected separately until each directional scan finishes. The
scan, profile construction and sorting are O(n<sup>2</sup>) time and O(n) scratch space per
direction. The complete propagator also includes unary edge checks and candidate probes, so its
total cost need not be quadratic. This implements the contained-free-energy overload and
all-candidate forward/backward update rules for these windows; it does not enumerate every
partial-overlap energetic cut or claim every TTEF variant's filtering strength. Large sets can
retain values the old cubic sweep would reject. If the total horizon budget is not representable
the older checked-window sweep is used instead; unrepresentable window budgets are
conservatively skipped. Complete assignments are checked exactly.

The fixed and flexible task propagators first apply the narrowed common mandatory start bounds
to the actual base domains (including all affine aliases). Each cut is trailed, and projections
are rebuilt if domains change before candidate probes. Possible absence prevents this
unconditional start cut. The propagators then cache the unchanged task projections for one pass.
Each candidate fixes every affine occurrence of its cell and recomputes only affected tasks; a
capacity candidate affects all tasks. After a trailed domain change, the affected projections
are refreshed. Mutable timetable/energy bounds are fresh copies, and the caches never survive
the propagation call or backtracking.

For fixed-duration, fixed-demand cumulative/disjunctive constraints, a start cell with more than
64 remaining explicit values uses a different candidate pass. Common energetic and timetable
bounds are still applied first; a compulsory profile is then built once for the cell and reused
for all its candidate values, subtracting each tested task's own compulsory contribution. This
retains pruning of interior timetable holes and checks nonwrapping endpoints, including
zero-demand tasks. It avoids rebuilding energetic windows for every value; it may retain values
that an individual energetic or unary edge probe would reject. Cells with 64 or fewer values use
the original stronger probes, and fully fixed schedules are checked exactly. Affine aliases use
the same snapshot, so the large-domain path is a safe relaxation, not independent support for
every occurrence. This description predates compressed run storage; see [Compressed finite-domain storage](#compressed-finite-domain-storage) and the wide propagation sections for the current representation.

Flexible resources also use a profile-based pass when an explicit cell domain exceeds 64 values.
Each affected activity is projected under the candidate, including start/end, duration/demand,
capacity and presence aliases. Its new compulsory part is checked against the old profile minus
its original contribution; a capacity candidate must also cover the original profile. Other
activities' candidate-induced increases are conservatively relaxed. Pure start candidates of
independent mandatory activities reuse their cached duration/demand minima rather than
rescanning those domains. Candidates requiring explicit-end or aliased local support still use
the local consistency checks. Small domains still run full resource probes, and complete
assignments remain exact.

`FDVarTask(start,duration,demand,presence,next)` supports finite-domain start, duration and
demand, and an FDInt presence flag (0 absent, 1 present); NIL presence means mandatory. Post the
list with `fdCumulativeVars(s,tasks,capacity)`. For constant duration and demand,
`fdOptionalTask(s,start,duration,demand,presence,next)` constructs a list node with singleton
duration/demand cells. The older predicates take a nonnegative constant capacity. All cells must
belong to the same store, and duration and demand are constrained to nonnegative values even if
the task is absent. An absent task has no resource or end-time restriction. For present tasks
the existing interval semantics apply. During propagation, lower bounds on duration and demand
are safe relaxations; only tasks that cannot be absent contribute compulsory load. Testing a
candidate fixes every affine occurrence of its cell, including presence, duration, demand and
start aliases. Once all cells are singleton the checks are exact. All restrictions are trailed,
including forced absence. Stronger filtering may change first-fail labeling order without
changing the assignments.

`fdCumulativeCapacity(s,tasks,capacity)` takes an FDVarTask list and a finite-domain capacity.
`FDResourceTask(start,duration,demand,presence,
finish,next)` adds an optional finite-domain end variable (NIL means implicit end), and
`fdCumulativeResource(s,tasks,capacity)` posts that list with an FDInt capacity. Capacity is
nonnegative even for an empty task list. A present task requires a representable mathematical
end `start+duration` equal to its explicit finish if supplied; an absent task does not constrain
its start or finish. Capacity candidates use the same mandatory-work test; other candidates
relax capacity to its largest nonnegative possible value. For explicit ends or local affine
aliases, exact local support preserves correlations between presence, duration, demand, start,
finish and capacity. A present projection enumerates start/duration pairs, looks up the checked
mathematical end directly, and finds demand support by scanning a shared demand/capacity cell or
taking independent nonnegative extrema. It computes the extrema of all locally supported starts
and the minimum supported duration and demand, conditioned on presence. If absence has no local
support, the task contributes this stronger mandatory work even before presence is filtered. The
start/duration pairs and sparse end membership checks can still be expensive for large domains.
Global resource feasibility uses these projected relaxations until labeling fixes every cell.

### Bounded and variable cardinality propagation

Include `clp-fd-cardinality.led` after `clp-fd-global.led`. The existing
`fdCardinality(s,vars,keys,counts)` with constant counts is unchanged.

- `fdCardinalityBounds(s,vars,keys,lower,upper)` requires the occurrence count of each unique
  key to belong to its corresponding inclusive constant interval. Lists must have equal lengths;
  lower bounds must be nonnegative and upper bounds at least their lower bounds. Values outside
  the key list are forbidden. Upper bounds larger than the number of positions are harmless.
- `fdCardinalityVars(s,vars,keys,counts)` takes an FDVars list of count variables in key order.
  All variables must belong to the same store; the actual count values are constrained to 0
  through the number of input positions. Count domains can be sparse or shifted.
- For independent cells, each key supplies required and optional unit occurrence slots, capped
  by the number of positions that admit it. Augmenting paths match the required slots first and
  then enough optional slots to cover all positions, without losing any already matched required
  slot. Testing each candidate gives exact domain support for constant intervals. A contiguous
  legal count domain is represented by its lower/upper capacities; disjoint count domains branch
  only over their legal counts before flow, not over input tuples. Thus arbitrary sparse counts
  remain exact, even when their Cartesian product makes the search expensive.
- Repeated or shifted input/count aliases fall back to exact joint tuple support. Every
  successful domain write and constraint post is trailed.

For example, with keys 1 and 2, three input variables and two FDInt counts, `fdCardinalityVars`
simultaneously restricts the inputs to the keys, restricts each count to its actual number of
occurrences, and enforces that their sum is three.

### Circuit, subcircuit and regular-language constraints

Include `clp-fd-graph.led` after `clp-fd-global.led`.

- `fdCircuit(s,successors)` requires a Hamiltonian cycle through all positions, numbered 1
  through n. For n=1 the sole successor is 1; an empty full circuit fails.

- `fdSubcircuit(s,successors)` permits omitted vertices represented by self-loops. The remaining
  vertices must form exactly one nontrivial cycle; the all-self-loop assignment (and empty list)
  is allowed. Each feasibility probe filters invalid successor indices and uses a perfect
  matching and alternating-cycle SCC labels to delete arcs unsupported by any permutation.
  Directed SCC labels then delete nonself arcs not on a possible cycle and excludes cycles
  outside the mandatory strongly connected region. Forced successor paths cannot close
  prematurely if mandatory vertices remain outside; once a nontrivial cycle closes, all outside
  vertices must be omitted. These scratch-graph checks iterate to a fixpoint. Two depth-first
  traversals (the graph and its transpose) compute SCC labels in linear graph time rather than
  repeating reachability per vertex. Common graph pruning is intersected with the trailed base
  domains before candidate testing. A candidate fixes all affine occurrences of its base cell;
  matching and SCC filtering relax remaining aliases. Candidate probes share immutable common
  arc lists, intersecting only rows whose base domains have changed. A warm-start matching
  retains still-legal matched edges and augments just the displaced rows. Seeds are copied if
  repair is needed; successful and failed probes cannot mutate the common seed. Both the
  directed and alternating graphs retain immutable SCC snapshots for multi-component graphs
  during a pass. Single-component graphs use the ordinary DFS, since there is no unaffected
  component to reuse. Circuit graphs smaller than 24 vertices also use fresh DFS traversals to
  avoid seed overhead. Deleting only edges between previous components does not change any
  component; deleting internal edges refines only the affected old components, with the
  transpose built inside those components. A changed matching invalidates the alternating
  snapshot, because value-to-owner mapping may have changed. For posted constraints with at
  least 24 vertices, successful multi-component common graphs can now survive a propagation
  pass. The per-constraint snapshot pointer is trailed, so restoring a parent also restores its
  immutable seed. Before using a seed, each raw domain must be a subset of its captured domain;
  an expansion forces a fresh graph. Unchanged common rows retain identity and an unchanged
  filtered graph skips matching/SCC filtering altogether. A failed candidate cannot publish
  state. Small and single-component graphs do not keep cross-pass snapshots. The polynomial
  necessary tests are exact on complete assignments, but do not promise global arc consistency
  for circuits. The extra filtering has a cost on dense graphs.

- With `clp-fd-sequence.led` included after the scheduling and graph libraries,
  `fdSequenceSetup(s,starts,durations,successors,setups)` models a mandatory single-machine job
  sequence with asymmetric transition delays. The starts and constant nonnegative durations are
  in job order. Successors contain one extra vertex: vertex 1 is a dummy depot, and job i
  (one-based) is vertex i+1. A full circuit through the depot represents the path of jobs.
  `FDSetupArc(source,
   target,delay,next)` lists permitted real-to-real transitions with constant nonnegative
  delays; absent transitions are forbidden and identical duplicate entries are allowed.
  Conflicting duplicates, self transitions, depot entries, and wrong arities are invalid. Depot
  arcs are automatically allowed without initial or final setup delays. The empty job sequence
  requires the sole successor to be 1. For a selected transition i-\>j between real jobs,
  start(j) must be at least start(i)+duration(i)+delay(i,j), with representable signed-word
  endpoints (no wrapping). Delays apply only to adjacent jobs, even when the setup matrix is
  nonmetric. Positive duration jobs cannot overlap; zero-duration jobs still have a position in
  the sequence. A time-feasibility graph filters unsupported transitions before matching, SCC
  and subtour propagation. Each candidate fixes all affine aliases; local transition checks also
  correlate the successor cell with either start. Correlations between distinct transitions are
  relaxed until labeling; the tests are exact on complete assignments. All domain writes are
  trailed. This interface covers mandatory jobs, constant durations, constant delays, and no
  initial/final setup time.

- `fdSequenceSetupOptional(s,starts,durations,successors,presences,setups)` extends this model
  with a corresponding FDVars list of presence views (one per real job). NIL entries denote
  mandatory jobs; otherwise the actual FDInt view must be Boolean. A job is absent exactly when
  its successor is itself and its flag is 0. Present jobs have flag 1, must have representable
  endpoints, and must lie on one path through the depot. The depot self-loop represents the
  empty sequence. Disconnected cycles are forbidden, even if all their durations and delays are
  zero. Absent jobs do not constrain their starts or ends. Arc support correlates both presence
  flags with the outgoing successor and time views; distinct arc checks are still a relaxation
  until the cells are labeled. Durations and delays remain nonnegative constants, and depot arcs
  remain delay-free in this interface.

- `fdSequenceSetupVars(s,starts,durations,successors,presences,setups,
   departure,deadline)` retains the optional-job semantics but takes FDInt duration views in an
  FDVars list, and `FDSetupVarArc(source,target,delay,next)` entries with FDInt delay views. All
  nonself arcs, including arcs to and from depot 1, must be listed explicitly; duplicate entries
  must denote the same affine view. All duration and delay views must be nonnegative even for
  absent jobs and unused arcs. The depot self-loop needs no entry. An optional departure view
  imposes departure+delay \<= first start; an optional deadline view imposes last
  start+duration+delay \<= deadline. NIL independently disables either bound; when both are
  supplied, departure \<= deadline also holds for empty routes. Each selected real-job outgoing
  arc requires a representable endpoint, even with NIL deadline. Local arc checks handle affine
  aliases by selecting signed affine piece extrema for shared cells and ordinary extrema for
  independent fields. Distinct arc checks remain a relaxation until complete assignment. A
  sparse per-source index avoids global transition-list searches. Each posted sequence owns a
  trailed immutable snapshot of the common filtered graph, matching/SCC state and raw domains of
  all participating cells. With only domain deletions, a probe rechecks arcs touching changed
  cells (including affine aliases); unchanged rows and successful unchanged graphs are shared.
  Domain expansions invalidate the snapshot, and backtracking restores the parent. Singleton
  cells are checked by the common graph. A wide (at least 64 values) raw cell used exclusively
  in duration/delay views can use a run-endpoint scan and binary search for its supported prefix
  of the compressed domain, provided every view is nonnegative without signed wrap over the raw
  range. This preserves holes and cuts the graph-probe count to logarithmic. General wide time
  cells use the compressed arc-event projection described below; successor/presence aliases are
  first restricted to the finite vertex/Boolean ranges. The original constant interfaces remain
  available for cheaper fixed-time models.

- `fdSequenceCost(s,successors,costs,total)` constrains the sum of selected arc costs to an
  FDInt total independently of travel delays. The square FDRows matrix has nonnegative costs and
  zero diagonal (omitted jobs and an empty depot are free). Each row is an indexed FD element
  constraint; their values are summed by an FD expression. The matrix is rejected if the sum of
  row maxima cannot fit a signed integer, even if a particular route would fit. This constraint
  does not itself enforce the circuit or allowed transitions.

- `FDTransition(source,symbol,target,next)` builds a list of deterministic automaton edges with
  signed integer state and symbol labels. Missing edges reject; conflicting targets for the same
  source and symbol invalidate the automaton. Duplicate identical transitions are harmless.
  `fdRegular(s,vars,initial,finals,transitions)` and its synonym `fdAutomaton` require the input
  word to end in one of the states in the FDValue finals list. Empty words are accepted iff
  initial is final. A forward reachability pass records states reachable before each position. A
  backward pass follows transitions into suffix-accepting states and intersects each position
  with the symbols on complete accepting paths. This shares the work across all candidates and
  obtains generalized arc consistency for independent cells. Affine aliases use exact tuple
  support rather than treating occurrences as independent.

### Nonlinear finite-domain expressions

Include `clp-fd-nonlinear.led` after `clp-fd-expr.led`. The separate `FDNonlinear` class leaves
the optimized linear expression API intact. `fdNonlinear(x)` lifts an affine FDInt and
`fdNonlinearConst(s,n)` makes a constant. Build expressions with `+`, `-`, `*`, `/`, unary
minus, `square()` and `remainder(other)`; post any of the six comparisons or `e.post(f,rel)`, or
reify via `e.reify(f,rel,truth)`. For example:

``` text
if fdNonlinear(x).square() + fdNonlinear(y).square() =
   fdNonlinearConst(s,25) then
    for fdLabel(s,FDVars(x,FDVars(y,NIL)),true,false) do
        print("" + x.value() + " " + y.value() + "\n");
```

Add/subtract/multiply follow native-word modular arithmetic. Division and remainder follow the
standard integer operations, except zero divisors and the unrepresentable signed minimum divided
by -1 reject that assignment (including when reified), instead of trapping. The expression tree
collects distinct base cells and evaluates the exact expression on candidate tuples, preserving
aliases and offsets. Candidate search fixes the tested base cell before exploring any other
cell, using checked interval bounds on every partial assignment to reject impossible extensions.
Bounds support addition, subtraction, multiplication (including tighter square bounds), and
division when the divisor interval excludes zero. Sparse shifted domains are scanned in actual
signed value order. Remainder and potentially wrapping intervals conservatively fall back to
exact evaluation; a fixed operation uses native-word semantics. Reified comparisons also test
the available truth values. This retains generalized arc consistency for each relation, but
worst-case cost may still be exponential. Use `FDExpr` for scalable linear bounds propagation.
There is no nonlinear real solver or automatic conversion of arbitrary Leda syntax.

For the combined libraries use `--clp -s 8000`, e.g.
`lc --clp -s 8000 -m 100000 clp-fd-graph-test.led`. The graph regression covers tours,
disconnected cycles, affine aliases, epsilon/partial automata, cardinality Hall filtering,
signed nonlinear arithmetic and overflow, mixed stores, energetic overloads and candidate
pruning. The small-heap regression checks rollback for combined constraints. An independent
exhaustive oracle generates 60 graph, cardinality, nonlinear/reified and scheduling models and
compares solution sets: `python3 clp-fd-graph-check.py ../platforms/linux/opt/lc -I../Lib` from `Test/`.

The additional propagation suite includes [`clp-fd-propagation-test.led`](../Test/clp-fd-propagation-test.led) and
[`clp-fd-propagation-gc.led`](../Test/clp-fd-propagation-gc.led) (use `--clp -s 10000`). The independent
[`clp-fd-propagation-check.py`](../Test/clp-fd-propagation-check.py) oracle tests 64 bounded/variable cardinality, automaton and nested
nonlinear models against Python exhaustive enumeration, comparing both the projected supported
domains and every labeled assignment. Run from `Test/` with
`python3 clp-fd-propagation-check.py ../platforms/linux/opt/lc -I../Lib`.

### Branch-and-bound optimization

Include `clp-fd-search.led` after `clp-fd-global.led`.
`fdBranchBoundValue(s,vars,objective,minimize)` returns the optimal actual FDInt value
(including offsets), or NIL if there is no feasible assignment. The objective is always labeled
even when omitted from vars. The result is a nonmutating model probe. The search chooses a
smallest nonsingleton domain, maintains an untrailed local incumbent, and restricts subsequent
branches to strictly improving objective values. Those restrictions and their propagated effects
are trailed. It compares actual signed values without incrementing/decrementing machine limits.
Include all decision variables needed for feasibility.

`fdBranchBound(s,vars,objective,minimize)` first performs the improving search, unwinds all
probe bindings, then binds the optimum and enumerates all optimal assignments. The existing
`fdOptimize` remains available for objective-first enumeration; neither algorithm promises
polynomial optimization.

For a simple makespan model, use a variable `finish`, post a disjunctive constraint and
`fdExpr(start).shift(duration) <= fdExpr(finish)` for each task, and call
`fdBranchBound(s,starts,finish,true)`. Two jobs of duration two have minimum makespan four, with
both orderings enumerated.

For programs including all the libraries, increase the method-table static arena with
`lc --clp -s 4000 ...` (the historical default is 800). The heap's separate `-m` option is
unchanged. The regression and GC-stress tests exercise arithmetic, overflow, reification, truth
tables, cumulative and disjunctive scheduling, optimal ties, infeasibility and rollback on both
execution backends. The optional independent exhaustive oracle compares all solutions and
min/max values for 48 sparse-domain, aliased/reified and scheduling models:
`python3 clp-fd-advanced-check.py ../platforms/linux/opt/lc -I../Lib` from `Test/`.

### Linear real constraints

`Lib/clp-linear.led` is a separate persistent linear-real constraint solver, implemented
entirely in CLEDA. It uses Fourier-Motzkin elimination on sparse linear inequalities, not merely
interval narrowing. For example:

```leda
include "std.led";
include "clp-linear.led";
var s : LRStore;
    x, y : LRExpr;
begin
    s := newLRStore(2);
    x := lrVar(s, 1); y := lrVar(s, 2);
    if x+y = lrConst(s, 10.0) & x-y = lrConst(s, 2.0) then
        print(x.bounds().asString() + " " + y.bounds().asString() + "\n");
    // [6, 6] [4, 4]
end;
```

- Create a store with a fixed number of variables (1 through 16). `lrVar(s,i)` refers to
  variable i of that store; repeated calls with the same index refer to the same mathematical
  variable. `lrConst(s,v)` constructs a constant expression. Expressions support addition and
  subtraction with another expression, multiplication and division by a real constant, unary
  minus and `shift(k)` for addition of a real constant. Multiplication of two variable
  expressions is not supported.
- `=`, `<`, `<=`, `>`, `>=` and `<>` post persistent constraints between expressions of the same store.
  Equality posts two non-strict inequalities; disequality searches two strict alternatives.
  `between(lo,hi)` posts inclusive bounds and `bind(v)` posts an equality to a constant.
  Negation, failure and backtracking undo constraint postings.
- `bounds()` projects the entire current constraint system onto an expression and returns
  `LRBounds`, with `hasLower`, `hasUpper`, `lower`, `upper`, `lowerOpen` and `upperOpen`.
  Unbounded endpoints are indicated by the presence flags, not by floating-point infinity
  values. For example, the sum of two individually unbounded variables can be fixed by an
  equation. Projection does not modify the store.
- Each post constructs an immutable candidate row list and eliminates variables to check
  feasibility before trailing the store's row pointer. The original constraints stay active; a
  future post or projection considers the whole system. No extra C primitive or solver-specific
  runtime storage is needed.
- The diagnostic `LRStore.status` after posting, and `LRBounds.status` after projection, are 1
  for success, 0 for inconsistent constraints, and -1 for an invalid expression, incompatible
  store, arithmetic failure or resource limit. A failed post leaves the previous graph intact.
  The store diagnostic is intentionally not reversible and is the result of the last attempted
  posting, not a property of the graph. A -1 failure is **not** proof of unsatisfiability;
  inspect the diagnostic before treating a failed branch as such. Fields of store, expression
  and internal row/term objects are implementation state; do not mutate them directly.
- This is a bounded numerical solver, not exact CLP(R). The elimination algorithm may grow
  exponentially; at most 512 nonconstant rows are retained at any stage (including projection).
  Normal floating-point rounding can change near-degenerate feasibility and endpoint results.
  Nonfinite computations and multiplication/division underflow to zero are rejected where
  checked; this does not guarantee sound results for ill-conditioned or extreme-scale systems.
  Use moderate, well-scaled coefficients. There are no nonlinear constraints, integer
  restrictions, or nonlinear real objective optimization (linear objectives are provided by the
  optional library below).
- [`clp-linear-test.led`](../Test/clp-linear-test.led) exercises simultaneous equations, indirect inequality propagation,
  strict endpoints, infeasibility, disjunctive search, correlated projection, invalid input, and
  reversible restoration. A smaller regression runs with forced garbage collection. An optional
  independent exact-rational oracle checks feasible/infeasible systems and projected bounds for
  32 generated bounded models. Run from `Test/` with Python 3 (no third-party packages):

``` bash
python3 clp-linear-check.py ../platforms/linux/opt/lc -I../Lib
```

### Linear real objectives

Include `clp-linear-opt.led` after `clp-linear.led` to inspect and optimize linear expressions
using the existing projection algorithm. `lrOptimum(expr,minimize)` is nonmutating and returns
`LROptimum`: status 1 is an attained minimum/maximum, 2 a finite but unattained
infimum/supremum, 3 an unbounded objective, 0 an infeasible projection, and -1 an invalid or
unavailable projection. The numeric value is meaningful only for status 1 or 2.
`lrOptimize(expr,minimize)` succeeds only for an attainable optimum and posts its value as a
reversible equality, leaving the other variables on the optimum face.
`lrLexOptimize(s,LRObjectives(expr,minimize,more))` optimizes a list of objectives
lexicographically in the same store. Earlier objective bindings are undone if a later one is
unattainable or invalid.

For example, with 0 \<= x,y \<= 4 and x+y \>= 3, optimizing x+y downward then x upward restricts
the solution to x=3, y=0. A strict bound y\>0 has an unattained minimum (infimum 0) rather than
an optimal solution. The existing Fourier-Motzkin size and floating-point limitations still
apply: this is not an exact or simplex-based LP solver. Inspect status rather than interpreting
an unavailable result as infeasibility.

### Finite-tree unification

`Lib/clp-tree.led` implements first-order finite-tree unification as another user-level CLEDA
domain. Unlike the simple enumeration-variable unification predicate in the paper, it also
unifies two unbound variables, binds variables to compound terms and checks for occurrences
before binding.

```leda
include "std.led";
include "clp-tree.led";
var x, y, xs : FTTerm;
begin
    x := ftVar("X"); y := ftVar("Y");
    xs := ftCons(ftAtom("a"),ftCons(ftAtom("b"),ftNil()));
    for ftAppend(x,y,xs) do
        print(x.asString() + " + " + y.asString() + "\n");
    // nil + cons(a,cons(b,nil))
    // cons(a,nil) + cons(b,nil)
    // cons(a,cons(b,nil)) + nil
end;
```

- `ftVar(name)` creates a fresh logical variable. The name is a display label only; two calls
  with the same label create distinct variables. `ftAtom(name)` and `ftInt(n)` construct atomic
  terms of distinct kinds. `ftCompound(name,args)` constructs a functor of arbitrary arity, with
  arguments built by `ftArg(term,more)` terminated by NIL. A zero-arity functor is an atom.
  `ftUnary`, `ftBinary`, `ftCons` and `ftNil` are convenience constructors; lists are ordinary
  `cons/2` and `nil` terms. NIL itself is not a term; use it only as an argument-list
  terminator.
- The overloaded `=` operator performs structural unification, matching functor name, arity,
  atom and integer value. Distinct unbound variables are joined by reversible union by rank.
  Binding a variable to a term first performs the occurs check on dereferenced subterms,
  rejecting both direct and indirect cyclic terms. Failure and backtracking undo all partial
  bindings and rank changes; a successful committed query retains them. There is deliberately no
  destructive path compression.
- `walk()` follows variable aliases and bindings; `unbound()` tests whether the representative
  is a free variable; `ground()` tests whether the entire term contains no free variables.
  `identical(t)` compares current structures without binding, treating two distinct unbound
  variables as different. Object identity `==` still compares the actual objects, not their
  dereferenced structures.
- `freshCopy()` copies a dereferenced term with fresh variables while retaining variable sharing
  and shared compound subtrees. Use it when reusing a term template; separate invocations of a
  recursive predicate normally allocate their own fresh local variables instead. `asString()`
  prints atoms, integers, free variables prefixed by a question mark, and named compounds in
  functional notation. It is diagnostic notation, not a parser or a unique serialization.
- `ftAppend(a,b,c)` and `ftMember(x,xs)` are ordinary recursive Boolean predicates using
  conjunction, disjunction and unification. They support multi-directional list relations and
  enumerate solutions by the existing depth-first engine. The test also reproduces the three
  `mayStudy` answers in section 3.1 of the CLEDA paper.
- Term construction must use the library constructors with defined arguments. Do not mutate
  internal kind, rank, binding or argument fields directly. Unification, dereferencing and
  occurs/ground checks use iterative work lists; visited-node/pair lists avoid recomparing
  shared subtrees. The simple visited lists can take quadratic time on large structures.
  Rendering and copying recurse over the term and are still subject to ordinary execution-stack
  limits. Rendering a shared DAG expands its occurrences, so its output may be large.
- Disequality `<>` means negation of unifiability **now**: it succeeds only when unification
  fails, rolling back speculative bindings. It is not a delayed finite-tree disequality
  constraint. There is no rational-tree support, automatic Prolog syntax, cut or fair search.

The fixed reference tests cover reversible alias rank, failed deep occurs checks, repeated
variables, mismatching functors and arities, fresh copies, list splits, membership, the paper's
relational program, 200-deep terms and a shared binary DAG. The smaller model is tested under
forced collection. An optional Python-standard-library symbolic oracle checks 96 generated term
pairs and their most general unifier (up to renaming), including restoration after search:

``` bash
python3 clp-tree-check.py ../platforms/linux/opt/lc -I../Lib
```

These are user-level solvers, not a full general CLP(R) or industrial CLP(FD) package. The
finite-domain solver now uses compressed runs and an incremental propagation queue (see below).
Local propagation alone need not detect every unsatisfiable constraint graph; enumerate the
remaining variables to obtain solutions. There is no built-in solver, in keeping with the CLEDA
paper.

## Regression and scheduling examples

The flexible scheduling and circuit regression covers hidden forward and backward edge-finding
conflicts, optional presence and aliased duration/demand, representable endpoints, subtour
elimination and restoration. [`clp-fd-flexible-check.py`](../Test/clp-fd-flexible-check.py) independently enumerates small
scheduling and circuit instances and compares every solution and restored domain size. The
small-heap regression is also run under forced collection in both backends.

[`clp-fd-resource-check.py`](../Test/clp-fd-resource-check.py) independently enumerates variable-capacity, optional and explicit-end
activities, including affine aliases, and checks complete solutions and rollback.
[`clp-fd-resource-bench.py`](../Test/clp-fd-resource-bench.py) reports propagation-only wall times and verifies the retained domain
counts for dense and sparse circuits and a cumulative workload. Run from Test/ with the
interpreter or native-run.sh command as arguments; native timing includes translation and C
compilation.

[`clp-fd-incremental-check.py`](../Test/clp-fd-incremental-check.py) computes exact local activity projections by independent
exhaustive enumeration, comparing start extrema and minimum supported duration/demand for
unfixed and fixed-cell probes. The incremental regression checks forward/backward timetable
bounds, conditional presence, cache refresh for aliases, immutable matching seeds after
successful/failed repairs, and rollback under forced GC.

[`clp-fd-sequence-check.py`](../Test/clp-fd-sequence-check.py) independently tests reachability partitions on deletion-only graph
snapshots (including sibling restoration and matching remapping), validates the energetic
scratch bounds against complete integer schedules, and enumerates setup-sequence assignments
including affine aliases. The focused regression also tests nonmetric/forbidden transitions,
empty sequences, endpoint overflow, and the small-heap combined scheduling/sequence rollback
case.

### Scheduling examples

[`clp-fd-jobshop.led`](../Test/clp-fd-jobshop.led) models three jobs, each with two operations on two machines. Every
machine has its own disjunctive constraint, operation precedences are linear FD expressions, and
branch-and-bound minimizes a makespan variable. The optimum is 5, with six optimal assignments.

[`clp-fd-vrptw.led`](../Test/clp-fd-vrptw.led) models two capacity-2 vehicles serving three unit-demand customers
exactly once. Each vehicle has its own optional setup sequence; the clients share service-start
variables, with a time window for each client. Travel and service times are one unit, capacity
and exact-one assignment are linear constraints, and depot travel is incorporated by
intersecting the start windows with \[1,5\] for a depot horizon of 7. A symmetry break assigns
the first customer to vehicle 1. The model enumerates 16 feasible assignments; this is a small
feasibility example, not a general optimized VRPTW solver. The extended model
[`clp-fd-vrptw-opt.led`](../Test/clp-fd-vrptw-opt.led) uses variable durations, asymmetric depot and intercustomer travel,
explicit depot departure/return bounds, and a separate asymmetric cost matrix. Branch-and-bound
obtains minimum travel cost 19 and 12 optimal assignments. The two routes are depot-2-depot and
depot-3-4-depot. It is still a small exact example, not a specialized large-instance routing
optimizer.

[`clp-fd-seqvars-test.led`](../Test/clp-fd-seqvars-test.led) checks timed depot arcs, optional and aliased views, rollback,
overflow, invalid inputs and cost propagation. [`clp-fd-seqvars-gc.led`](../Test/clp-fd-seqvars-gc.led) combines sequence and
cost labeling under forced collection. [`clp-fd-seqvars-check.py`](../Test/clp-fd-seqvars-check.py) enumerates small raw
assignments independently, comparing all solutions and restored domains.

[`clp-fd-large-schedule.led`](../Test/clp-fd-large-schedule.led) checks a 2001-value start domain with an interior forbidden
interval, both boundary values, wide affine alias rollback and native-word overflow for
zero-demand tasks. The resource benchmark includes a wide-domain cumulative workload with six
200-value domains. The optional-sequence oracle enumerates raw assignments with
presence/successor/start aliases, mixed mandatory and optional jobs, non-Boolean flags and
restoration. The combined small-heap sequence regression also checks optional-job labeling and
rollback.

[`clp-fd-ttef-test.led`](../Test/clp-fd-ttef-test.led) checks directional TTEF bounds, wide-horizon overflow fallback, the
large-task dispatch, wide flexible starts, ends, duration, demand and capacity, and cross-pass
circuit snapshot reuse, expansion rejection and sibling rollback. [`clp-fd-ttef-gc.led`](../Test/clp-fd-ttef-gc.led) repeats
representative paths under forced collection. [`clp-fd-ttef-check.py`](../Test/clp-fd-ttef-check.py) enumerates integer
schedules and compares the exact directional contained-free-energy cuts against an independent
cubic window/all-candidate specification, in addition to checking all feasible assignments. The
resource oracle also includes wide explicit domains for mandatory/optional and affine
activities. The resource benchmark measures wide flexible propagation and isolated
32/64-activity energetic sweeps in addition to the prior workloads.

[`clp-fd-schedule-scale.py`](../Test/clp-fd-schedule-scale.py) exercises propagation and verifies a known feasible witness for
6x4 and 8x4 job shops, two-vehicle routing with 6 and 8 customers, and a 2001-value
duration/delay domain. It is a propagation benchmark, not an optimal-solution search. The
variable-sequence regression additionally checks sparse prefix filtering, signed affine wrap
fallback, persistent depot SCC seeds, time-only graph reuse, expansion invalidation and sibling
restoration.

## Compressed finite-domain storage

The current FDCell.domain holds an immutable canonical `FDDomain` chain of inclusive signed integer
runs. Adjacent runs are coalesced, empty domains are NIL, and a contiguous range (including the
full native signed word) takes one node. `FDValue` continues to represent ordered tuples,
explicit user lists, and sparse graph adjacency. `fdFromValues` sorts and deduplicates these
inputs before packing them. The public FDInt methods and constraint posting APIs remain the
same; clients directly accessing FDCell.domain must use the new range API.

Membership, removal, intersection, restriction, subset checks and cardinality operate on runs.
Shifted intersection translates domains modulo the native word, splitting intervals at signed
wraparound; bounds are signed, not unsigned. Size saturates at the largest native signed integer
if the exact count cannot fit. No-op intersections and filters return the original domain
object. A change replaces the cell's domain on the CLEDA trail; circuit and sequence snapshots
retain the immutable compressed domains and test inclusion before reusing graph state.

Labeling visits runs and values in the original ascending or descending raw order without first
allocating an explicit list. Table constraints project supported rows; circuit construction
visits legal vertices and DFA reachability checks symbols against ranges. Closed cardinality
constraints restrict their keys and legal count ranges before probing. Linear and nonlinear
extrema, nonnegative scheduling extrema and start bounds use run endpoints. Exact candidate
filters construct compressed output directly. Monotone sequence pruning walks run endpoints and
binary searches the first partially supported run, without enumerating the values or probing
holes.

Exact support search and matching stream candidate values using a private cursor. Some flexible
resource and cardinality checks still use `fdDomainValues` as an explicit-list adapter;
arbitrary user predicates can require O(number of values) work. `asString` intentionally retains
its full enumerated output. This representation is not a general interval-consistency solver.
Very wide domains should be restricted by bounds/table constraints before expensive exact
candidate checks. The new [`clp-fd-compressed.led`](../Test/clp-fd-compressed.led) regression uses two-billion-value runs and the
full signed word, checks modular split and merge, equality, holes, rollback identity, search
order, wide table projection and monotone prefix pruning on both backends.

## Incremental propagation queue

Binary equality/disequality edges and every built-in global propagator now register a job
against the unique base FDCells they read. This includes repeated affine views, reification
variables, capacity, presence, duration, demand, end times, successor and variable-setup/depot
fields. Every effective domain narrowing wakes only subscribers to that cell. A new job always
runs once, even when it has no variables. A queued job is coalesced with further notifications
until its next execution; clearing its pending mark before dispatch permits self-rescheduling to
a fixed point. Ordinary posting, exclusion, selection, restriction and branch-and-bound use the
incremental drain rather than scanning the entire model. Equality-path and disequality-cycle
validation at posting still scans the binary edge list.

The queue uses reversible seed events outside propagation. Subscriptions, cell domains, the last
notified domain identity, pending seed pointers and constraint-cache snapshots are trailed.
While draining, FIFO links and queued marks are private scratch, not trailed: retaining every
queue operation in the trail would increase live heap usage substantially over deep search. All
normal and failed drains clear their scratch state. If a drain is undone, its original seed list
is restored. Binary jobs store a traced edge payload instead of a capturing closure frame. A
successful propagation that changes its own subscribed cell schedules itself again; no-op domain
assignments preserve identity.

The low-level `fdSetDomain(cell,d)` operation publishes a trailed domain change and schedules
notifications; `fdDrain(s)` settles pending jobs. Deliberate raw assignments to `FDCell.domain`
must be followed by the public `fdPropagate(s)` entry, which synchronizes the identities of all
watched cells before draining. An unchecked raw domain expansion does not restore values pruned
from other cells: use ordinary backtracking for that. The `fdPostHook(s,vars,run)` internal
extension point requires the complete list of domain dependencies and a deterministic, monotone
callback. Callbacks may narrow with fdSetDomain, but must not post constraints, perform search,
invoke another drain or mutate other solver state. The existing fdGlobal prefix/accept
predicates remain pure tuple predicates.

All built-in updates are routed through fdSetDomain. In particular, state-changing scheduling
cuts, circuit candidate filters and closed cardinality pre-restrictions are tested in committed
positive conditionals, not CLP negation, which would undo their effects. Closed cardinality
count and key cuts are accumulated before the new job is posted rather than draining once per
count variable.

[`clp-fd-queue.led`](../Test/clp-fd-queue.led) observes deterministic job counts: duplicate alias subscriptions, local and
coalesced raw wakes, no-op singleton binds, self-wake, temporary posting rollback, failure
cleanup, reversible seed retry and one execution out of 64 disjoint jobs. It is also run under
forced GC on both backends. The base FD/global regression static arena is now 2000 words (the
added classes exceed the historical 800-word default); the higher-order revised four-queens
example increases its heap from 20000 to 25000 words for the retained subscription and trail
state. The existing 10000-word FD GC regressions retain their heap limit.

### Interval and resource-order search

The optional `fdSplitLabel(s,vars,descending)` and
`fdSplitBranchBoundValue(s,vars,objective,minimize)` /
`fdSplitBranchBound(s,vars,objective,minimize)` in `clp-fd-search.led` partition a selected
domain into two nonempty signed intervals at an overflow-safe midpoint. They operate on
compressed runs, preserve holes, and order by the selected actual (possibly wrapping affine)
view. First-fail still selects the smallest cardinality; a full native-word interval needs at
most one word's worth of binary decisions to reach one endpoint. Incumbent pruning is repeated
after each split, rather than waiting for the entire selected variable to be enumerated.
Existing value-labeling and branch-and-bound entry points are unchanged.

Include `clp-fd-schedule-search.led` after `clp-fd-schedule.led` and `clp-fd-search.led`. Supply
a list of `FDSearchResource(tasks,capacity,next)` descriptors, referring to the **same mandatory
fixed-duration task lists and capacity constants already posted using fdCumulative**. They are
search hints, not a replacement for posting the resource constraints. For example, after posting
`fdCumulative(s,machine,1)`, use `fdScheduleLabel(s,otherVars,FDSearchResource(machine,1,NIL))`.
All resource starts are automatically included in the decision variables; include other
variables needed for feasibility explicitly.

For pairs whose positive demands cannot share capacity and whose durations are positive, the
search tries the two exclusive precedence orientations (earliest release first). Temporary
precedence propagators subscribe to the same reversible queue, use checked signed end times, and
are removed on backtracking. The pair prepass is bounded to 64 ambiguous pairs and 4096 pair
inspections; additional orders remain implicit in the posted cumulative constraints. The
remaining start variables are selected by smallest time-window width, earliest release and
longest duration, then split earliest-first. Other supplied variables use first-fail interval
splitting. This is a complete search for the supplied decision variables, not a polynomial
scheduling algorithm.

`fdScheduleBranchBoundValue(s,vars,resources,objective,minimize)` performs a nonmutating
improving search, always labels the objective, and returns NIL on infeasibility.
`fdScheduleBranchBound` with the same arguments binds the optimum after unwinding the probe and
enumerates all ties. When only non-start decisions remain, the objective, if selected, is split
in the improving direction.

The fixed-task resource-order heuristic does not infer disjunctions from flexible durations,
optional activities, variable capacities or sequence setup times. Flexible resource activities
have their own search library (see below); sequence models can use general interval search. The
fixed-task cumulative propagator now filters large start domains by compressed intervals (see
below); the search depth alone still does not bound the total cost of scheduling propagation.
The job-shop example compares both search strategies, and the schedule-search regression covers
signed-word extrema, sparse domains, aliases, capacity enumeration, optimal ties, rollback and a
wide time window.

### Compressed wide scheduling propagation

`fdDomainSubtract(p,q,shift)` removes the actual-view domain `q` from the raw domain `p`,
preserving sorted disjoint runs, affine wrap and unchanged-domain identity. Both run lists are
traversed without enumerating values.

For a fixed task of positive duration D and demand exceeding the remaining capacity of a
compulsory segment \[L,H), the forbidden integer starts are \[L-D+1,H-1\]. The lower endpoint
saturates at the signed minimum; starts whose finish would exceed the signed maximum are
excluded separately, including zero-demand tasks. The task's original compulsory load is
subtracted before computing remaining capacity. Other activities sharing its base cell keep
their old compulsory loads, as in the previous point predicate. Overlapping and adjacent
forbidden intervals are merged in descending segment order and subtracted in a single run sweep
per activity. Every alias is filtered in its own shifted coordinates. On domains of more than 64
values this is equivalent to the previous wide timetable predicate; the existing stronger
small-domain candidate checks remain in use.

For flexible resource activities, when all affected activities have independent fields and
implicit ends, a wide cell is filtered by its role in each activity:

- Start: the same compulsory-profile subtraction with minimum duration and demand; independently
  absent tasks impose no start condition.
- Duration or demand: nonnegative actual candidates form an accepted prefix under the snapshot
  profile. Binary search finds the cutoff with O(native-word-width) probes, retaining existing
  holes.
- Capacity: intersect with the maximum of compulsory load and mandatory positive-duration
  activity demands.
- Presence: restrict to 0 and 1 before testing the two candidates.

A shared raw cell may have different roles and offsets in different independent activities;
intersect each role's restrictions in raw coordinates. Explicit-end and within-activity alias
projections use a separate private raw-cell projection (see below). Local demand and capacity
minima use compressed nonnegative intersections, including when they share a cell. Absence only
requires a feasible nonnegative witness for each duration/demand/capacity base cell under the
selected presence binding; it no longer enumerates durations.

The permanent schedule-interval regression compares compressed subtraction and both wide
timetable paths with point-wise membership oracles, including shifted and wrapping views, and
checks rollback, whole-signed-word starts and capacity, and billion-value duration and demand
domains. The interval scheduling search regression now uses a billion-value start horizon. Both
are run under GC stress on the interpreter and generated-C backend. There is no change to
posting or search APIs. Additional common partial-overlap energetic filtering is described
below, including the scalable large-set sweep.

The optional [`clp-fd-schedule-scale.py`](../Test/clp-fd-schedule-scale.py) benchmark also exercises the fixed-start and
resource-duration models at 1,000 and 1,000,000,000 upper bounds. Use `LEDA_BENCH_CASE=1k` for a
before/after comparison with previous libraries and `LEDA_BENCH_CASE=1b` for the compressed wide
cases; each verifies a known witness as well as the expected cuts.

### Explicit-end and coupled-variable run projections

The local PRESENT projection no longer expands large start and duration domains into Cartesian
products. It partitions duration into zero and positive cases and keeps one temporary immutable
run chain per distinct raw cell; the projection records themselves are local and mutable. It
intersects each affine view with its nonnegative or Boolean condition, then applies checked
signed Minkowski run sums/differences to `start + duration = finish`. An implicit end uses the
whole signed word. Overflowing mathematical endpoints are clipped, not wrapped; affine
translations of the raw runs still wrap normally. Fully independent fields have exact local
support projections, including holes. Positive duration additionally requires demand \<=
capacity; zero duration and absence do not impose that inequality.

When finish shares the start or duration cell, cancel the raw coefficient to determine the other
field, then enforce the signed time equation. A shared start/duration cell has slope two on each
nonwrapping piece; invert each permitted finish run by monotone bisection in signed coordinates.
A singleton odd finish can thus be rejected without enumerating the start domain. A broadly
varying finish may retain parity holes in its interval hull until later narrowing. Other
shared-field correlations are conservatively intersected in raw coordinates for three bounded
rounds; this is a necessary-condition relaxation, not complete local domain consistency for
arbitrary aliases. The original exact Cartesian predicate is retained when both start/duration
cardinalities are at most 64, including final singleton validation.

For wide cells, union the absent/zero/positive branch projections of each affected activity,
then intersect across activities. A positive branch applies necessary compulsory-profile
exclusions in each selected field: forbidden start intervals, duration ceilings when the latest
start precedes a segment's end, demand ceilings on compulsory overlap and capacity lower bounds.
Old compulsory loads are removed only for the activity being tested. Independent activities
retain their earlier compressed per-role filter even in mixed models. No wide value-wise
fallback remains for explicit ends or aliases. The compressed coupled/profile path can retain
more candidates than the former repeated point predicate; it can also prune more by separating
zero/positive/absent cases and using explicit finish minima for compulsory overlap. Small-cell
energetic checks and exact final feasibility remain in use.

The schedule-interval regression checks signed sum/difference clipping against scalar
arithmetic, local projection bounds against the old point oracle, sparse explicit ends and
rollback, profile cuts reflected through explicit ends, cancellation, doubled-time inversion and
parity conflict, duration/demand coupling and whole-word shifted ends, explicit finish profile
cuts and presence aliases. The exhaustive resource oracle also covers six new wide coupled
models. The scale benchmark includes explicit and coupled models at 1,000 and 1,000,000,000
upper bounds. Specialized flexible scheduling search is described below. Variable-setup search
and additional partial-overlap energetic rules are described below.

### Flexible resource scheduling search

Include `clp-fd-flex-search.led` after `clp-fd-schedule.led` and `clp-fd-search.led`. Supply
`FDSearchFlexResource(tasks,capacity,next)` descriptors referring to the **same** task chains
and capacity views already posted using `fdCumulativeResource`. These are search hints, not a
substitute for resource posting. All start, duration, demand, presence, explicit finish and
capacity base cells are automatically included alongside supplied decision variables.

`fdFlexibleScheduleLabel(s,vars,resources)` first decides presence, then zero versus positive
duration/demand for present activities. The bounded candidate list holds at most 64 potential
pairs after 4096 pair inspections. At each node reconsider presence, positive minimum durations
and demands, maximum capacity and finish/start bounds. Only pairs that cannot coexist at even
maximum capacity are split into exclusive orders. Capacity or demand narrowing may expose new
pairs. An already imposed order is remembered on the current path, including duplicate
descriptors of the same tasks.

Reversible precedence propagators use checked signed end-before-start bounds on variable
duration, start, explicit finish and target start. Shared start/target, duration/target and
finish/target coefficients are cancelled with signed wrap handling; other aliases receive
conservative bounds with exact singleton validation. Remaining live fields use first-fail
interval splitting (duration, start and end before equally sized demand/capacity decisions).
Inactive fields remain in the generic decision list: enumeration is of assignments, not just
distinct present schedules. The pair budget is a heuristic, not a completeness limit.

`fdFlexibleScheduleBranchBoundValue(s,vars,resources,objective,minimize)` returns the optimum or
NIL, restoring the model after the probe. After activation and resource-order decisions, it
splits the actual objective view in the improving direction before other numeric fields,
propagating incumbent bounds at each node. A presence or zero/load decision sharing the
objective also uses the objective's actual view. `fdFlexibleScheduleBranchBound` binds the
optimum after unwinding the probe and enumerates every optimal tie.

`fdFlexibleScheduleMakespan(s,resources,objective)` posts a compressed upper bound on the finish
of each present activity: `start + duration <= objective`, also using explicit finishes. Present
zero-length tasks participate; absent tasks do not. If an optional task's earliest possible
finish exceeds the objective maximum, exclude presence one. This is an upper-bound constraint,
not equality with the maximum finish; minimizing it gives the minimum representable makespan.
Empty resources impose no makespan bound. The original resource constraints must be posted
first.

The focused regression checks independent assignment counts, optimal ties and rollback, dynamic
capacity order eligibility, signed shared cells, optional/zero-length makespan, a billion-value
time horizon and a whole-word objective. Run the independent Python oracle in flexible search
mode using `python3 clp-fd-resource-check.py --flex-search
../platforms/linux/opt/lc -I../Lib` from `Test`. The optional scale benchmark also measures flexible
makespan search.

### Variable-setup sequence search

Include `clp-fd-sequence-search.led` after `clp-fd-sequence.led` and `clp-fd-search.led`. Supply
a chain of
`FDSearchSequence(starts,durations,successors,presences,setups,departure,deadline,next)`
descriptors for the **same** already posted `fdSequenceSetupVars` constraints. A NIL presence
entry denotes a mandatory visit. NIL depot bounds disable the corresponding time inequality.
Each descriptor is validated and indexed once per search, with sparse setup rows and
vertex-indexed views. Descriptors are search hints, not new constraints.

`fdVariableSequenceLabel(s,vars,sequences)` automatically includes all descriptor cells,
including unused setups and inactive task times, alongside the caller's variables. Shared raw
cells are collected only once. Search first decides optional presence (one before zero), then
prefers the open end of a fixed depot-connected path. Among open frontiers it chooses the
smallest remaining successor domain; when none is open it chooses first fail among all
successors. Try the arc with lowest minimum setup, breaking ties by earliest latest-start/depot
deadline, then exclude it as the complementary alternative. These are heuristics, not extra
ordering constraints. Propagation still checks routing, time feasibility and aliased views.

After route topology is fixed, selected setup times and active task and depot fields use
compressed interval splits, with first fail within each group. A final generic split labels all
remaining cells, including unused setup variables. This enumerates assignments, not just
distinct routes. A descriptor can share cells with other routes.

`fdVariableSequenceBranchBoundValue(s,vars,sequences,objective,minimize)` returns the optimum or
NIL, with all model changes unwound. At every node it applies the improving incumbent bound;
after topology decisions it splits the actual objective view in the improving direction, before
the remaining time decisions. A presence or successor sharing the objective uses its actual
signed view for the split. Setup ranking is not an estimate of arbitrary route costs; post
`fdSequenceCost` or other objective constraints separately. `fdVariableSequenceBranchBound`
binds the optimum and enumerates all optimum assignments, including ties.

The two-vehicle routing example uses this search. Focused regression covers optional and
mandatory routes, shifted objectives, aliases, unused delays, rollback, a billion-value delay
and a whole-word objective. Run the independent exhaustive 48-model oracle for all assignments
and both directions of optimization with
`python3 clp-fd-seqvars-check.py --sequence-search ../platforms/linux/opt/lc -I../Lib` from `Test`. Wide
variable-setup time-field propagation is now compressed as described below.

### Additional partial-overlap energetic projection

The common fixed-resource and flexible-resource passes now apply a bounded family of additional
energy windows after the existing timetable/edge checks, before per-cell filtering. Each window
reserves the minimum unavoidable overlap of every mandatory positive-resource activity,
including those without a compulsory part. The immutable scratch projection is shared by all
window cuts; an earlier cut never increases the reservation used by a later window.

For at most 15 contributing activities, consider **all four** start and completion extrema as
both possible window boundaries, whether or not an activity has a compulsory part. For at most
eight activities also include the balance breakpoint `ect - left = right - lst` for each fixed
left or right endpoint, whenever the opposite endpoint falls inside the activity's feasible
execution envelope. These windows capture changes of the minimum overlap between the
earliest/latest placements and can expose cuts missed by endpoint-only sweeps. This is a bounded
family, not a complete energetic separation algorithm. Larger activity sets retain the existing
directional TTEF and timetable paths and add the shared partial-overlap sweep described below.

For a window of width w, subtract the other activities' reservations from its capacity budget.
Let a be the resulting residual budget divided by the tested activity's minimum positive demand
(rounded down), and d its minimum positive duration. If a is less than both d and w, no start in
the inclusive interval `[left-d+a+1,right-a-1]` is possible. Subtract the entire interval from
the actual affine view, including interior holes, not just its extreme values. All cuts use
compressed domains, clip mathematical lower endpoints at MIN, and preserve shifted/wrapping raw
coordinates. The wide-domain work is independent of horizon length.

The same reservation bounds variable capacity from below by the ceiling of total minimum energy
divided by window width, and bounds a mandatory activity's demand from above by its residual
budget divided by its own positive minimum overlap. If the latest possible start precedes
`right-a` and a is less than w, the activity must finish by `max(start,left)+a`. This yields a
duration ceiling `max(0,left-est)+a` and an explicit finish ceiling `max(left,lst)+a`.
Intermediate lengths and time ceilings are checked for signed overflow. Unrepresentable window
widths are skipped; when only the budget overflows, a representable reserved energy still gives
a capacity lower bound, but not residual field cuts. No positive-energy cut is made for a
possibly absent or zero-minimum-resource activity. Shared raw fields receive all necessary cuts
through the same trailed domain; exact singleton validation and the existing small-domain
support checks remain in use.

[`clp-fd-partial-energy-test.led`](../Test/clp-fd-partial-energy-test.led) checks balanced-window holes, a billion-scale shifted start
domain with no compulsory load, variable capacity/duration/demand/finish cuts, absence and
rollback, signed clipping and overflowing budgets. The independent Python oracle
`python3 clp-fd-partial-energy-check.py ../platforms/linux/opt/lc -I../Lib` (from `Test`) compares 144
models against exhaustive per-window candidate support and checks complete feasible schedules
including explicit finishes. The focused regression also runs under interpreter and generated-C
GC stress.

### Compressed variable-setup time projections

All selected time inequalities have the form `left + duration + delay <= right`, with NIL
duration/delay denoting zero and NIL right denoting the largest representable signed endpoint.
Because duration and delay must be nonnegative, satisfying the mathematical inequality also
guarantees that both intermediate time sums are representable. Existing checked signed
arithmetic still validates each selected witness; modular affine FDInt views are not themselves
prohibited from wrapping.

Within a local inequality, intersect each repeated raw cell with all its nonnegative
duration/delay views and split its sparse domain at every participating signed wrap boundary
(`MIN-offset` modulo the native word). On a nonwrapping piece all those views have unit slope,
so the coefficient of a shared raw cell is its number of left-side occurrences minus its number
of right-side occurrences. Its best contribution comes from the first actual value for a
nonnegative coefficient or the last actual value for a negative coefficient. Holes between the
extrema cannot affect that choice. Test the finite combinations of piece extrema for repeated
cells; the independent fields retain their ordinary extrema. This replaces the old Cartesian
search of repeated raw values, including cancellation and two- or three-term shared
inequalities. It is exact for each local arc predicate, not a simultaneous solve of every
selected arc.

For a wide raw cell (at least 64 values), first intersect all its nonnegative duration and delay
views and all its discrete successor (1..n) or presence (0..1) views. Discrete aliases then use
the exact finite candidate filter, bounded by the vertex count or two, instead of the original
raw numeric width. Pure duration/delay cells with nonwrapping nonnegative views retain the
existing fast prefix projection.

For a remaining time-only cell, each arc in the deletion-only common graph has at most one
feasibility transition on each nonwrapping piece: other time variables can minimize their
contributions independently, while the selected cell has a constant coefficient. Use the same
successor/presence bindings as the graph's arc test. Compute the transition from endpoint
predicates by signed-safe binary search if their truth differs. A zero coefficient needs no
transition probe within a piece. Include the signed wrap boundaries and the transitions of the
unconditional depot-window inequality when both bounds are supplied. A transition may lie in a
sparse domain hole; searching that mathematical coordinate is safe because only the local
inequality is tested there, not graph support.

The union of these events partitions the raw domain into regions where the allowed arc graph is
unchanged. Probe the original matching, SCC, depot connectivity and circuit filtering once at
the first ****actual**** value of each region, retaining its supported interval hull. Intersect
the result with the original compressed raw domain, restoring every sparse hole and no-op domain
identity. The per-arc binary searches take at most native-word-width steps; the number of graph
probes depends on distinct arc events, not on the numeric horizon. The ordinary trailed graph
snapshots, deletion checks, dirty aliases and exact singleton validation are unchanged. This
computes the same graph-support relaxation as the point filter; it does not assert global time
feasibility of a partial route or domain consistency across all selected arcs.

[`clp-fd-seqprojection-test.led`](../Test/clp-fd-seqprojection-test.led) covers billion-value start/depot and coupled variables,
objective search, a whole-word cancellation conflict, wrap-only support, disjoint alternative
route regions, discrete aliases and rollback. Run the independent oracle with
`python3 clp-fd-seqprojection-check.py ../platforms/linux/opt/lc -I../Lib` from `Test`. It compares 240
signed/aliased local time predicates against full point enumeration, and compares compressed
graph projections with the existing graph point oracle, including dirty probes on a prior seed
and sparse values at MIN/MAX.

The scale benchmark includes independent start/departure and coupled three-term sequence models,
at horizons of 1,000 and 1,000,000,000. Run `LEDA_BENCH_CASE='sequence interval' python3 clp-fd-schedule-scale.py ../platforms/linux/opt/lc -I../Lib` from `Test`; each case verifies the
projected domain size and a known feasible assignment. Select the 1k cases individually for
comparison with the previous point-filter implementation.

### Scalable partial-overlap energetic sweep

For at least 16 mandatory positive-resource activities, the common partial-overlap pass no
longer skips the additional projection or reserves every task afresh on every window. Fix a left
boundary l. For any right boundary h, a task's minimum overlap is
`max(0,min(duration,ect-l,h-max(l,lst)))`. Its minimum energy therefore forms a ramp of slope
demand beginning at `max(l,lst)`, saturating after `min(duration,ect-l)` positive time units.
The start and end events are sorted by a private linked-list merge sort; a single sweep
integrates their combined slopes and processes all four activity endpoints and the interior
balance events. Between successive events the reserved energy is linear, so checking overload
and integer capacity density at the boundaries suffices for that fixed left endpoint. Reflect
times using `-1-x` for the fixed-right sweep.

Every visited window with representable budget is checked for overload, and every window with
representable energy and width contributes a capacity lower bound. Full field projection uses at
most two windows per row: smallest absolute slack and strongest rounded-up energy density, with
smaller slack as the secondary density criterion. Ties prefer the wider window. This bounded
selection retains the large-set start-hole, duration, demand and explicit-finish rules without
an all-windows-by-all-activities scan. The residual rules reuse the integrated slack of the
selected window, not another scan of the reservations. Their own-activity contribution is
computed from the same immutable snapshot, including in reflected windows. Apply the strongest
capacity lower bound once per direction. All changed raw domains are still trailed.

For n activities there are O(n) distinct left endpoints; each row constructs O(n) events, sorts
them in O(n log n), and merges them with the endpoint stream in linear time. The two directions
therefore cost O(n<sup>2</sup> log n) for overload and capacity bounds, O(n<sup>2</sup>) task
visits for residual projections (plus compressed-domain intersections), and O(n) live scratch
per row. These bounds describe the additional common pass, not the complete cumulative
propagator: pre-existing unary edge checks, TTEF fallback and small-domain candidate checks
retain their original complexity. Residual cuts are selective, not exhaustive over all large-set
windows. The separate small-set projection and TTEF directional sweeps remain in use.

If the total slope (sum of demands) is not representable, conservatively skip the new large
sweep and retain the original timetable/TTEF checks. If a positive segment integral overflows
while its budget is representable, report overload. If only the maximum-capacity budget
overflows, continue deriving capacity bounds while energy and width remain representable; no
residual cut uses an overflowing budget. Stop a row when its width or both its energy and budget
cannot be represented, since these quantities cannot decrease for later right boundaries. The
small direct window pass likewise computes a capacity bound when the reserved energy fits but
the budget does not.

[`clp-fd-large-energy-test.led`](../Test/clp-fd-large-energy-test.led) checks large partial-only overload, a billion-scale interior
start hole, variable capacity, residual field cuts, reflection, rollback and signed/overflow
cases. Run `python3 clp-fd-large-energy-check.py ../platforms/linux/opt/lc -I../Lib` from `Test` to
compare the event integral, directional row selections and full selected-window projection
against scalar overlap sums for 32 models of 16–40 activities. The oracle also checks known
feasible witnesses and conflicts. The focused regression runs under both interpreter and
generated-C GC stress. The isolated 32, 64, 128 and 256 activity benchmark is available with
`LEDA_BENCH_CASE='partial sweep' python3 clp-fd-resource-bench.py ../platforms/linux/opt/lc -I../Lib`; it
verifies a known witness at each scale.

### Joint temporal projection of selected route segments

The variable-setup sequence hook now performs a separate joint time pass after the original
compressed arc-graph projection. Singleton rows in the matching/SCC-filtered graph are forced,
even if the corresponding raw successor has not yet been bound. Bind their successors and
source/target presence views consistently in raw-cell space and trail those cuts. Omission loops
add no time constraints. Follow each forced path from its head, treating depot departure and
return as different endpoints. A forced non-depot cycle is invalid. Do not connect two fragments
across an undecided arc. A missing depot departure still disables the outgoing time inequality;
a missing deadline still requires a representable endpoint on return.

For a fixed raw candidate, maintain the earliest reachable time throughout all selected
fragments: take the maximum of the previous ready time and the next start's minimum, then add
nonnegative duration and setup minima using checked native-word arithmetic. Reject if a right
endpoint cannot accommodate it. With sparse domains, round the intermediate start up to its
first actual value at or above the ready time. All occurrences of the candidate cell, even
across different legs or fragments, share the candidate value. Other cells are relaxed
independently, so failure is conclusive but success is not a complete joint assignment. The
initial hole-aware sweep also detects conflicts without fixing any cell. Small candidate domains
are filtered exactly against this relaxation. Wide nonwrapping duration/setup-only cells still
use a hole-aware monotone prefix search.

For a wide mixed time cell, split its raw domain at selected affine view wrap boundaries and
enforce nonnegative cost views first. Use the hull of each intermediate start domain for this
projection: each earliest bound is the maximum of affine functions of the candidate raw value,
and each right bound is affine or constant. The resulting feasible set on a nonwrapping piece is
an interval. Track the coefficient of an attaining earliest bound; an unsatisfied inequality
with positive coefficient requires a smaller candidate, with negative coefficient a larger one,
and with zero coefficient is impossible throughout the piece. A checked positive overflow
violates the upper bound MAX in the same way. These separating inequalities locate an interior
witness even when neither extreme is feasible. Binary search both boundaries, then intersect
with the original raw runs to restore all holes. Each probe costs a linear walk over selected
arcs plus domain operations; the number of probes per affine piece is bounded by the native word
width, not the time horizon. The joint projection does not add transitions to the existing
per-arc graph event partition.

All cuts use the ordinary trail and worklist; immutable graph seeds are not mutated. With
several unfixed aliased cells the method is a relaxation, and the wide mixed-cell hull can
retain support that depends on an intermediate domain hole. Alternative nonselected arcs are not
tested as a joint path; the existing graph filter and search still handle those choices.

[`clp-fd-seqchain-test.led`](../Test/clp-fd-seqchain-test.led) covers repeated billion-range costs, sparse intermediate starts,
coupled depot endpoints and durations, two-sided whole-word projection, wrap and overflow,
distinct routes and trail rollback. The independent Python scalar oracle in
[`clp-fd-seqchain-check.py`](../Test/clp-fd-seqchain-check.py) compares the compressed mixed-cell hull and hole-aware projections on
signed, sparse and aliased domains, and enumerates actual raw assignments to check that no true
support is removed. Run it from `Test` with
`python3 clp-fd-seqchain-check.py ../platforms/linux/opt/lc -I../Lib`.

The isolated scale cases exercise an eight-job fixed route at horizons 1,000 and 1,000,000,000
and a 24-job route at the latter horizon. All setup and duration views share the same raw cell,
so the common projected bound is horizon divided by (2\*jobs+1). Run `LEDA_BENCH_CASE='sequence joint' python3 clp-fd-schedule-scale.py ../platforms/linux/opt/lc -I../Lib` from `Test`.
