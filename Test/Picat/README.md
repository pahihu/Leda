# Picat examples in CLEDA

These examples are independent CLEDA formulations of problems from the supplied
`picat_codes.zip`, accompanying *Constraint Solving and Planning with Picat*
(Neng-Fa Zhou, Håkan Kjellerstrand and Jonathan Fruhman, Springer). They are
organized by the original chapter, not by CLEDA library module. The original
Picat sources, generated binaries and batch script are not vendored here.

**Scope:** CLEDA is an extension of a statically typed multiparadigm language,
not a Picat implementation or competitor. The purpose is to demonstrate
CLEDA's existing facilities, including procedural and object-oriented code
alongside logic programming and CLP. Where an idiomatic explicit algorithm is
useful, it is shown as such; it does not imply a corresponding language or
solver feature. No new compiler or library APIs are introduced by these ports.

## Running

From the repository root:

```sh
make test-picat
make test-picat-native
platforms/linux/opt/lc -ILib -ITest/Picat --clp -s 10000 -m 100000 Test/Picat/ch2-sudoku.led
```

The first target runs the interpreter and the second compiles each example
to C99 and runs it against the native runtime. Use the usual host-specific
build options (e.g. `BUILDENV=msys`). Python 3 is required for the batch
runner. Each executable checks known results; the driver fails on timeouts,
missing or unexpected PASS markers, FAIL markers, or abnormal exit. The
6x6 knight tour and compilation of larger models can take longer than the
other examples. To change the per-program timeout, run from Test:

```sh
python3 Picat/run.py --timeout 600 -- ../platforms/linux/opt/lc -I../Lib
```

The test instances are small enough to serve as regression examples rather
than solver benchmarks. They are not timing comparisons against Picat.
Several source files deliberately contain multiple related examples. A
PASS label identifies the check, not necessarily a verbatim source port.
`check.led` and `fd-support.led` are example-local helpers.

## Chapter-by-chapter inventory

Names below are original Picat filenames (without `.pi`).
**Port**: corresponding problem or key operation demonstrated with CLEDA.
**Adapted**: different implementation, smaller instance, or partial
demonstration; see notes. **Not ported**: missing feature or out of scope.
All 60 chapter files are accounted for.

### Chapter 1 — language fundamentals (16)

Original | CLEDA file | Status and differences
--- | --- | ---
array_map | [ch1-structures.led](ch1-structures.led) | Adapted: typed arrays and linked key/value records; no Picat map literal or heterogeneous implicit terms.
assign | [ch1-basics.led](ch1-basics.led) | Port: ordinary mutable assignment.
edge | [ch1-basics.led](ch1-basics.led) | Port: backtracking relation and two-step paths.
fib | [ch1-basics.led](ch1-basics.led) | Adapted: explicit iteration, not automatic tabling.
gen | [ch1-basics.led](ch1-basics.led) | Port: lazy recursive goals; enumerates first 100 integers.
if_then_else | [ch1-basics.led](ch1-basics.led) | Port: conditional grading.
list | [ch1-structures.led](ch1-structures.led) | Adapted: typed linked lists, concatenation and filtered iteration; not Picat's full list syntax, general comprehensions, fresh-term lists or range syntax.
matrix_multi | [ch1-structures.led](ch1-structures.led) | Port: matrix multiplication with nested loops.
min_max | [ch1-basics.led](ch1-basics.led) | Port: min/max loop over an array.
qsort | [ch1-structures.led](ch1-structures.led) | Port: recursive linked-list quicksort.
rect | [ch1-basics.led](ch1-basics.led) | Adapted: typed Rect class instead of a Picat module.
test_rect | [ch1-basics.led](ch1-basics.led) | Adapted: construction and call combined with Rect.
transpose | [ch1-structures.led](ch1-structures.led) | Port: matrix transpose.
unification | [ch1-unification.led](ch1-unification.led) | Port: trailed binding and finite-tree unification, including list structures and arity failure; not general dynamically typed Picat terms.
var_scope | [ch1-basics.led](ch1-basics.led) | Adapted: explicit declarations and loop scope, rather than implicit logic-variable scope.
zip | [ch1-basics.led](ch1-basics.led) | Adapted: parallel indexing, not zipped generator comprehension syntax.

### Chapter 2 — basic constraint models (9)

Original | CLEDA file | Status and differences
--- | --- | ---
coins_grid | [ch2-coins-grid.led](ch2-coins-grid.led) | Adapted: same weighted diagonal distance objective with binary cells, 5x5 with 2 coins per row/column instead of 31x31 with 14; FD search, optimum 6.
diet | [ch2-diet.led](ch2-diet.led) | Adapted: original linear coefficients, bounded nonnegative integer variables (0..10), FD branch-and-bound, minimum 90. No MIP backend; this is a mathematical optimization example, not nutritional advice.
diet2 | [ch2-diet.led](ch2-diet.led) | Adapted: combined with diet; typed coefficient arrays and linear expressions rather than MIP model variants.
minesweeper | [ch2-minesweeper.led](ch2-minesweeper.led) | Port: original 6x6 clue grid; verifies all clues on a solution.
nqueens1 | [ch2-queens.led](ch2-queens.led) | Adapted: pairwise FD model, N=8 rather than large benchmark; 92 solutions.
nqueens2 | [ch2-queens.led](ch2-queens.led) | Adapted: global all-different on columns/diagonals, N=8.
nqueens3 | [ch2-queens.led](ch2-queens.led) | Adapted: 4x4 Boolean grid with FD sum constraints, two solutions; not a SAT backend.
send_more_money | [ch2-send-more-money.led](ch2-send-more-money.led) | Port: alphametic, unique 9567 + 1085 = 10652.
sudoku | [ch2-sudoku.led](ch2-sudoku.led) | Port: original 4x4 puzzle, row/column/box constraints.

### Chapter 3 — global constraints and optimization (11)

Original | CLEDA file | Status and differences
--- | --- | ---
alldifferent_except_0 | [ch3-global.led](ch3-global.led) | Port: pairwise custom FD relation allowing repeated zero; 209 assignments.
global_contiguity | [ch3-global.led](ch3-global.led) | Port: regular language 0*1*0*, 22 words of length six.
langford | [ch3-langford.led](ch3-langford.led) | Port: inverse positions, K=4, two arrangements.
langford2 | [ch3-langford.led](ch3-langford.led) | Adapted: same inverse model and explicit reversal canonicalization (one arrangement); fdElement only supports lists of constants, not an array of FD variables.
magic_sequence | [ch3-global.led](ch3-global.led) | Adapted: N=4, two solutions; variable-count cardinality with aliases and redundant linear equations.
magic_square | [ch3-magic-square.led](ch3-magic-square.led) | Adapted: N=3 rather than N=7 benchmark, all eight solutions; no time-limit/heuristic benchmark.
knight_tour | [ch3-knight-tour.led](ch3-knight-tour.led) | Port: closed 6x6 tour, sparse successor domains, circuit and split labeling; fix orientation at corner to eliminate reversal.
furniture | [ch3-furniture.led](ch3-furniture.led) | Adapted: shelf, bed, piano, chair subset of ten tasks, times scaled to five-minute units, strict precedence, capacity 4, minimum 15 scaled units; not original optimum.
nurse_rostering | [ch3-nurses.led](ch3-nurses.led) | Adapted: original six-state DFA, 3 nurses x 4 days instead of 7 x 14; one day and one night nurse minimum.
nurse_rostering2 | [ch3-nurses.led](ch3-nurses.led) | Adapted: original three weekly patterns and cyclic rotations as allowed tuples; 7 nurses x 7 days instead of 14 x 7; coverage reduced to 1/1.
who_killed_agatha | [ch3-agatha.led](ch3-agatha.led) | Port: fictional logic puzzle using reified implications; 8 assignments, unique culprit.

### Chapter 4 — tabling and dynamic programming (12)

Automatic variant/mode-directed tabling and answer subsumption are not CLEDA
features. These examples show explicit alternative algorithms, not simulations
of the table engine.

Original | CLEDA file | Status and differences
--- | --- | ---
coins | — | Not ported: optimal counterfeit-coin decision tree uses tabled state search; no generic table/decision-tree engine.
edge | [ch4-graphs.led](ch4-graphs.led) | Adapted: explicit transitive closure on the cyclic graph, nine reachable pairs.
edit | [ch4-dynamic.led](ch4-dynamic.led) | Adapted: insertion/deletion edit distance, explicit DP, result 4.
egg | [ch4-dynamic.led](ch4-dynamic.led) | Adapted: DP by number of attempts, 10 eggs/100 floors takes 7 attempts.
hanoi | [ch4-hanoi.led](ch4-hanoi.led) | Adapted: explicit BFS and parent links for original three-disk start/goal, 7 moves.
knapsack | [ch4-dynamic.led](ch4-dynamic.led) | Adapted: original 0/1 items and capacity 100, explicit DP, optimum 33.
knapsack2 | [ch4-dynamic.led](ch4-dynamic.led) | Adapted: same DP with subset reconstruction; no mode-directed answer table.
lis | [ch4-dynamic.led](ch4-dynamic.led) | Adapted: deterministic small longest-increasing-subsequence length, explicit quadratic DP rather than randomized large benchmark.
route | [ch4-dynamic.led](ch4-dynamic.led) | Adapted: explicit DP counts 70 monotone paths through 5x5 grid.
sp1 | [ch4-graphs.led](ch4-graphs.led) | Adapted: explicit all-pairs shortest-path DP, a to c cost 8.
sp2 | [ch4-graphs.led](ch4-graphs.led) | Adapted: tracks hop count, with cost then hop tie-breaking; no tabled path term.
table_mode | [ch4-graphs.led](ch4-graphs.led) | Adapted: explicit per-key maximum aggregation.

### Chapter 5 — planning (3)

Original | CLEDA file | Status and differences
--- | --- | ---
klotski | — | Not ported: sliding-block planner, generic state canonicalization and plan search are not provided.
missionaries_and_cannibals | [ch5-river.led](ch5-river.led) | Adapted: explicit finite-state BFS, 11 crossings, no planning API.
sokoban | — | Not ported: puzzle-specific movement and reverse-state planner would be a separate application.

### Chapter 6 — resource-bounded planning (4)

Original | CLEDA file | Status and differences
--- | --- | ---
15_puzzle | — | Not ported: heuristic best-plan search and resource limits not available as generic planner APIs.
blocks_world | [ch6-blocks.led](ch6-blocks.led) | Adapted: explicit three-block support-state BFS, three moves; no generic symbolic planner.
deadfish | [ch6-deadfish.led](ch6-deadfish.led) | Adapted: explicit bounded BFS for target 10, five compute actions plus output.
logistics | — | Not ported: planner resource budgeting and tabled shortest distances; users can combine explicit graph search with CLP as needed.

### Chapter 7 — traveling salesperson (5)

Original | CLEDA file | Status and differences
--- | --- | ---
tsp_cp | [ch7-tsp.led](ch7-tsp.led) | Port: original six-city costs and missing edges, successor circuit, constant element costs and FD branch-and-bound; optimum 22.
tsp_cp2 | [ch7-tsp.led](ch7-tsp.led) | Adapted: same CP problem, ordinary labeling rather than Picat's custom value-order attribute/hook.
tsp_mip | — | Not ported: no dedicated MIP backend. The same instance is solved by the CP model above.
tsp_sat | — | Not ported: no dedicated SAT backend; CP model above is an alternative, not a SAT translation.
tsp_planner | — | Not ported: no generic weighted planner, same problem covered by CP.

### Batch support

`gen_run_all.pi` and `run_all` are replaced by the two make targets and
`run.py`; the compiled `rect.qi` is not needed. No Picat installation is
required.

## Notes for CLEDA programmers

- FD constraints are Boolean goals that post to a store. Conjoin them with
  `&`, and use a successful branch when constructing a model imperatively.
  Do not negate a posting goal merely to detect failure: negation unwinds
  its logical effects. Keep ordinary mutable state (e.g. solution counters)
  distinct from trailed bindings.
- Arrays are one-based in these models unless explicitly constructed with
  lower bound zero. `fdElement` uses one-based indices into a constant
  FDValue list. FD cardinality keys describe the allowed value alphabet,
  including values with lower count zero.
- Use `fdBranchBoundValue` to determine the optimum, then constrain the
  objective and label again to obtain an optimal assignment. This is not
  Picat's MIP/SAT selection or custom labeling interface.
- For library interface details and dependency order see
  [CLP.md](../../Doc/CLP.md). For syntax and dialect behavior see
  [CLEDA.md](../../Doc/CLEDA.md).
