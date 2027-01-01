# Standard collections

The four basic structures in `Lib/std.led` are the generic array, singly
linked list, separate-chaining hash table, and ordinary binary search tree.
They follow Rob Pike's rules of programming: choose a suitable simple
representation, compose data structures, and measure before tuning. There
is no container hierarchy, implicit conversion, special iterator protocol,
balancing policy, or dependency on the CLP libraries. The interfaces are
available in both Leda and CLEDA (legacy generic syntax is shared by the
two dialects). Existing book utilities remain unchanged.

Include `std.led` once, before other libraries. Constructors below use
explicit type arguments in square brackets. The capitalized `Std` names
avoid collisions with the original book's `List`, `Tree` and `Table` classes.

## Arrays

The existing `array[T]` (`T : object`) is an inclusive-bounds, mutable
indexed collection.

```leda
function newArray[T : object](lb,hb:integer)->array[T];

{ Methods of array[T]: }
size()->integer;
at(index:integer)->T;
atPut(index:integer, newVal:T);
items(byRef val:T)->relation;
onEach(visit:function(T));
```

Indices need not start at one or zero. A valid singleton now allocates one
element; an inverted bound (`hb < lb`) returns NIL as before. Array slots
initially contain NIL. Out-of-bounds `at` returns NIL and `atPut` does
nothing. This retains the existing array contract. `onEach` is an ordinary
imperative traversal in ascending index order, including NIL slots; the
existing `items` goal remains available for relational enumeration.
CLEDA's separate fixed-array syntax and semantics are unchanged.

```leda
include "std.led";
var a:array[integer]; sum:integer;
begin
    a:=newArray[integer](0,2);
    a.atPut(0,2); a.atPut(1,3); a.atPut(2,5);
    sum:=0;
    a.onEach(function(n:integer); begin sum:=sum+n; end);
    print(""+sum+"\n");
end;
```

## Singly linked lists

```leda
function newStdList[T : object]()->StdList[T];

{ Methods of StdList[T]: }
size()->integer;
prepend(value:T);
append(value:T);
removeFirst(byRef value:T)->boolean;
onEach(visit:function(T));
```

The list keeps its head, tail and number of elements. Append and prepend
take constant time. `removeFirst` returns false for an empty list and
leaves the output variable untouched; a stored NIL is a successful
removal, not an empty-list indication. Traversal follows the links in
list order. This small API supports stacks (prepend/removeFirst), queues
(append/removeFirst), and ordinary sequences without separate classes.

`StdLink[T]` is also available for custom linked structures, with fields
`value:T` and `next:StdLink[T]`; construct one with
`StdLink[T](value,next)` and use NIL for the end of a chain.
`StdList[T]` exposes its chain as `head` and `tail` because Leda has no
private fields. Treat these, the links of a managed list, and its `count`
as read-only implementation state. Do not splice a managed list directly.

```leda
include "std.led";
var work:StdList[string]; item:string;
begin
    work:=newStdList[string]();
    work.append("second"); work.prepend("first");
    while work.removeFirst(item) do print(item+"\n");
end;
```

## Associative collections

Both associative structures expose the same operations:

```leda
size()->integer;
at(key:K)->V;
find(key:K, byRef value:V)->boolean;
atPut(key:K, value:V);
removeKey(key:K)->boolean;
onEach(visit:function(K,V));
```

- `atPut` inserts or replaces one value per key; replacement does not
  change size.
- `at` returns NIL for an absent key. Use `find` to distinguish an
  absent key from a stored NIL: on a miss, the result is false and the
  output variable is unchanged.
- `removeKey` returns true exactly when a key was present.
- `onEach` invokes the callback once per pair. Its order depends on the
  structure.
- Keys must be defined and their equality/order/hash must not change
  while in a collection. Values can be any object, including NIL.

### Hash table

```leda
function newStdHashTable[K : equality, V : object]
    (capacity:integer, hashKey:function(K)->integer)->StdHashTable[K,V];

function stdHashInteger(key:integer)->integer;
function stdHashString(key:string)->integer;
```

The positive initial capacity is the number of buckets (zero or negative
returns NIL). Each bucket is a singly linked chain of entries. Collisions
are resolved by the key's `=` operator, not by identity or by the hash
alone. When an insertion would exceed one entry per bucket on average,
the capacity becomes `2*old+1` and the chains are redistributed. There is
no shrink policy, probing, prime-size search or randomized hashing.
Iteration order is unspecified and can change after growth.

Pass a hash callback for custom key types. It must return the same hash
for equal keys, be stable, and not mutate or re-enter the collection. All
signed integer results, including negative values, are valid. The
subscript is the nonnegative remainder modulo the positive bucket count.
`stdHashInteger` returns the input unchanged; `stdHashString` computes
a simple polynomial hash over unsigned string bytes, including the empty
string, using native-width wrapping arithmetic. Hashes are not portable
serialized IDs or security primitives.

```leda
include "std.led";
var words:StdHashTable[string,integer]; n:integer;
begin
    words:=newStdHashTable[string,integer](7,stdHashString);
    words.atPut("leda",1);
    if words.find("leda",n) then words.atPut("leda",n+1);
    print(""+words.at("leda")+"\n");
end;
```

### Binary search tree

```leda
function newStdBinaryTree[K : ordered, V : object]()->StdBinaryTree[K,V];
```

The tree uses only left and right child links. The key must provide a
strict total order using `<`; two keys are equivalent when neither is
less than the other. Lookup and insertion follow the corresponding child.
Deletion of a two-child node replaces it with its in-order successor,
then unlinks that successor. In-order traversal visits entries in
ascending key order, using a linked stack instead of recursive traversal.

There is deliberately no balancing, rotation or splaying. Sorted inputs
can produce a degenerate tree with linear-time operations; if ordering is
unneeded and this matters, use the hash table. Measure real workloads
before introducing a more elaborate ordered representation.

```leda
include "std.led";
var index:StdBinaryTree[integer,string];
begin
    index:=newStdBinaryTree[integer,string]();
    index.atPut(2,"two"); index.atPut(1,"one");
    index.onEach(function(k:integer,v:string); begin print(v+"\n"); end);
end;
```

## Composition

Above all, choose the representation to fit the problem. Pike's example
of a symbol table is directly expressible as a hash table containing
linked lists of arrays of characters:

```leda
include "std.led";
var symbols:StdHashTable[string,StdList[array[character]]];
    spellings:StdList[array[character]];
    token:array[character];
begin
    symbols:=newStdHashTable[string,StdList[array[character]]](7,stdHashString);
    spellings:=newStdList[array[character]]();
    token:=newArray[character](1,2);
    token.atPut(1,'i'); token.atPut(2,'d');
    spellings.append(token);
    symbols.atPut("identifier",spellings);
    symbols.at("identifier").onEach(function(w:array[character]);
        begin w.onEach(function(c:character); begin print(c); end); end);
end;
```

Compile this example with `--clp` for character literals. Store object
references rather than making deep copies: aliases of the same list,
array, or map see the same changes. Use `newStdList`,
`newStdHashTable`, and `newStdBinaryTree` rather than raw constructors
to initialize internal state. Hash buckets, entries, tree nodes, counts,
and helper methods such as `grow`, `findEntry` and `findNode` are internal
implementation details, not additional client protocols.

All `onEach` callbacks may accumulate external results or mutate
referenced payload objects, but must not structurally modify the
collection being traversed. There is no snapshot or concurrent mutation
protocol. The operations are ordinary imperative mutations, not
backtrackable CLP constraints; in particular, successful mutation does
not roll back on a later failed logical goal. The Boolean results of
`find` and removal operations are status results, not generators.

## Complexity

Structure | Lookup | Insert | Remove | Traverse
--- | --- | --- | --- | ---
Array | O(1) by index | O(1) overwrite | No size-changing removal; O(1) clear slot | O(n)
Singly linked list | O(n) scan | O(1) at either end (prepend/append) | O(1) at head | O(n)
Hash table | Expected O(1), worst O(n) | Expected amortized O(1), worst O(n) | Expected O(1), worst O(n) | O(n + buckets)
Binary search tree | O(h), worst O(n) | O(h), worst O(n) | O(h), worst O(n) | O(n), auxiliary O(h)

Here `n` is the number of elements and `h` is the tree height. Hash
costs assume a reasonably distributed hash and constant cost of hashing
and comparing a key; hashing a string takes O(length). No performance
claims are made against other libraries, algorithms or implementations.

## Verification and sizing

The portable regression [std-collections.led](../Test/std-collections.led)
exercises all four structures in both dialects; the CLEDA-specific
[character-array example](../Test/std-collections-characters.led) checks
the compound symbol table. They run under `make test` and
`make test-native`, including forced-GC checks in the GC targets.
Run the small suite directly with `make -C Test std-collections` after
building the compiler.

The standard library's new classes increased the static method-table
footprint; the compiler default static arena is now 1600 slots instead
of 800. Explicit `-s` sizes are still respected, so large programs or
scripts that select very small static arenas may need a higher value.
This does not change `-m` (dynamic heap), collector policy or numeric
width.
