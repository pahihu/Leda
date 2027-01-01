# CLEDA: language dialect and implementation

The implementation follows the continuation-passing inference engine and reversible assignment
semantics described in [A revised Leda language definition](../Papers/A_revised_Leda_language_definition.pdf) (section 7) and
[CLEDA: Leda with constraint logic programming](../Papers/Cleda_Leda_with_constraint_logic_programming.pdf) (sections 3 and 4). The repository
already implemented the later Leda first-class `relation` type, which is a suitable internal
continuation ABI.

For solver APIs and modeling examples, see the [CLP library reference](CLP.md).

## Running the CLP dialect

From `Test/` after `make`:

``` bash
../platforms/linux/opt/lc -I../Lib --clp clp-search.led
../platforms/linux/opt/lc -I../Lib --clp clp-revised-enum.led
../platforms/linux/opt/lc -I../Lib --clp clp-syntax.led
# The same frontend supports C99 output:
../platforms/linux/opt/lc -I../Lib --clp -C /tmp/clp.c clp-search.led
cc -std=c99 -I../Src /tmp/clp.c ../platforms/linux/opt/libleda.a -o /tmp/clp
/tmp/clp
```

Include `std.led` before predicates. Without `--clp` the original Leda language remains the
default. The standard library is compiled in legacy mode even when included by a CLEDA program.

## Predicate and trail semantics

- A declared `function(...)->boolean` (including class methods and function-valued types) in CLP
  source is lowered to a relation. It is invoked as an ordinary function in source, and its
  result is a goal. Boolean variables remain ordinary Boolean values. Built-in Boolean
  operations and standard-library Boolean methods are deterministic.
- `var` is accepted as an alias for `byRef` in parameter declarations.
- Boolean conjunction and disjunction are left-to-right depth-first search, with operands
  deferred until their branch is tried.
- `if` and `while` take the first solution and retain its bindings. `for goal do` tries all
  solutions, undoing reversible assignments between solutions. `for goal to stop do` commits the
  first solution at which the stop expression is true.
- `x <- value` is both a goal expression and a statement. As a statement it immediately writes
  the variable. As a goal it succeeds once and performs the write when searched. In either case
  the old value is retained on the active query's trail. Outside a query a statement is an
  ordinary assignment. `:=` remains non-reversible.
- Negation (~) tests a closed query, undoing its reversible effects even if the inner query
  succeeds. Ordinary side effects are not undone.
- Explicit Boolean assignment and typed Boolean by-value/by-name calls evaluate a goal to its
  first solution. Use a Boolean variable to pass a truth value to untyped/generic consumers.

The trail is a stack of ordinary Leda closures capturing an addressable variable reference and
its old value. Nested query checkpoints retain entries on success and restore them in reverse
order on failure. The outermost checkpoint discards the trail after a commit. Existing
standard-library relation arrows use the same trail while a CLP query is active. The trail is
traced by the existing garbage collectors; it does not retain raw moving-heap addresses in C.
Native reference escape analysis prevents scalar promotion of an address-taken slot.

## Revised syntax

With `--clp`, the frontend also accepts:

- `// comment` through the end of the line.
- `type Name := integer;` as well as the original alias spelling.
- `lazy` as an alias for `byName`, including function-valued types. This is call by name, not
  memoizing call by need.
- `repeat statement until goal` (at least one execution, committing the first successful
  solution of the terminating goal).
- `for i := first downto last do statement`, with unit decrements. Both ascending and descending
  arithmetic loops assign the initial value before testing the limit, and re-evaluate the limit
  each time through the test, as specified by the revised definition. Legacy ascending loops
  continue to use their cached limit. These changes do not add new real or enumeration loop
  semantics.

## Revised literals (sections 2.4.1–2.4.3)

In `--clp` source, integer constants accept decimal, hexadecimal (`0x` or `0X`) and leading-zero
octal notation. The range is the existing native-word bit-pattern range: for example
`0xFFFFFFFF` is -1 on a 32-bit host, but 4294967295 on a 64-bit host. Invalid digits and
overflow are diagnosed; decimal reals such as `08.5` are unaffected.

Single-quoted literals have the predefined `character` type, which is distinct from `integer`
and `string`. Characters are byte-valued (0–255); write a printing ASCII character directly or
use an escape for other bytes. The updated `std.led` provides comparison, `asInteger()`,
`asString()`, cyclic `succ()~/~pred()`, and ascending/descending character loops. Character
loops stop at the byte endpoints rather than wrapping indefinitely. Character values can be held
in ordinary variables, arrays and generic classes, and passed to functions. They cannot be
constructed using the ordinary class constructor or subclassed.

Both string and character literals decode `\b`, `\f`, `\n`, `\r`, `\t`, `\"`, `\'`, `\\`, one or
two hexadecimal digits after `\x`, and one to three octal digits after a backslash. Unknown
escapes, empty hex escapes, out-of-range byte escapes, and empty or multi-byte character
literals are diagnosed. A string may contain at most 255 decoded bytes. Strings retain their
C-string representation: decoded NUL bytes (including escaped zero) are rejected at compile time
rather than silently truncating the literal. `'\0'` is nevertheless a valid character with code
0. Converting that character to a string (including string concatenation and printing it) raises
`cannot convert NUL character to
string`. Input containing a NUL byte raises `NUL byte in input` instead of returning a truncated
string. Input retains its existing 255-byte chunks, including newlines, and EOF returns NIL.
String compare, concat and print primitives diagnose undefined operands rather than
dereferencing NIL. The ordinary `print(NIL)` library function still prints `(undefined)`.

The compiler retains a growable intern pool for tokens and source literals, with no fixed
1000-entry limit. Runtime string values (including concatenations, substrings, character/numeric
conversions and input) own their NUL-terminated bytes in a variable-sized binary object. Both
the copying collector and the optional Boehm collector reclaim the text with the value; only
compiler interned text and static class metadata have process lifetime. The copying collector
may move live string text, so C code must root the owning value and reacquire its text after
allocation. The parser-free `Test/native-string-runtime.c` regression creates and checks 200,000
concatenations and substrings each on a small heap; it can also be run with
`ASAN_OPTIONS=detect_leaks=1` on hosts supporting LeakSanitizer (the full compiler suite
disables exit leak detection). Unicode character literals and embedded-NUL binary strings are
not provided. Legacy source retains decimal integers and legacy string escape behavior (for
example, `"a\0b"` contains the digit 0). In legacy mode, a user declaration named `character`
may shadow the predefined class, including a global variable, type alias, or class. The standard
library retains its original built-in class internally; duplicate user declarations are still
rejected, and in `--clp` mode the predefined global name remains reserved.

`Test/clp-revised-literals.led` and `Test/clp-literal-errors.sh` exercise the interpreter and
native C backend, including both native word widths.

## Revised classes and enumerations

With `--clp`, program-scope declarations also accept the revised forms from sections 4.3.2 and
4.3.3 of *A revised Leda language definition*:

``` leda
type Color := (red, green, blue);
     Point := class
         x, y : real;
     shared
         lengthSquared : method()->real;
     end;
     ColoredPoint := class of Point
         color : Color;
     end;
method Point.lengthSquared()->real;
begin return x*x + y*y; end;
```

- Enumerated constants are singleton objects of a distinct nominal class, initialized in
  declaration order. The library's internal `Leda_enum` template supplies ordering, equality,
  string conversion and cyclic `succ()~/~pred()`; these methods return values of the declared
  enum type, not integers. The compiler builds and links the constants using normal traced
  object references. Constants cannot be assigned, constructed directly or reused across
  enumeration types; enum classes cannot be extended. The internal representation names are
  reserved in CLP sources.
- Instance fields occur in source order, including comma-separated names. A default revised
  constructor accepts either no arguments or exactly one typed argument per inherited and
  declared instance field.
- Shared method signatures reserve virtual method-table slots before bodies are parsed.
  `method Class.member(...);` definitions use the normal method frame and receiver. Inherited
  methods, overriding with matching signatures, and Boolean predicates use the existing virtual
  dispatch and relation ABI. Method declarations without definitions, incompatible signatures
  and duplicate bodies are diagnosed.
- Semicolons between formal parameter groups are accepted in CLP mode.
- `clp-revised-class.led` adapts the Point example in section 2.1 of *CLEDA – Leda With
  Constraint Logic Programming* (squared distance instead of a library square-root call).
  `clp-revised-enum.led` adapts the enumerated Names and recursive study query in section 3.1,
  with all three answers in paper order and restored bindings. Both run in the interpreter and
  generated C; the enumeration example is also checked with forced collection.

### Enumeration arithmetic and loops

- `c + n` and `c - n` (methods `plus` and `minus`) take an integer offset and wrap around, like
  `succ()` and `pred()`.
- `for c := a to b` and `for c := a downto b` work on enumerations. Because `succ()` and
  `pred()` are cyclic, the loop also ends after the body if advancing would wrap around, leaving
  `c` at that constant. The revised definition's test alone (stop when `c` passes the limit)
  would never end a loop whose limit is the last constant.

`clp-revised-enum-loops.led` checks both directions, empty ranges, a single-constant type, limit
re-evaluation and assignments in the body.

### Local enumerations

Functions and methods, including nested ones, may declare enumerations. The names are visible
only there. The type and its constant objects are created once per program, so a constant
compares equal to itself in every activation. Enumerations still cannot be declared inside a
class. `clp-revised-enum-local.led` covers this.

### Local revised classes

Functions and methods may declare revised classes, visible only there. Each is created once per
program. Its methods can use their own fields, program-scope names, and local classes and
enumerations, but not the enclosing subprogram's variables, parameters or constants; that is a
compile-time error. Classes local to a generic subprogram, and forward declarations of local
classes, are not supported. `clp-revised-class-local.led` covers this.

### Declaration order in type sections

In `--clp` mode a superclass or alias target may be declared later in the same `type` section.
The lexer reads the section and hands the parser its declarations in dependency order. Cycles
through inheritance or aliases are errors, including a class whose members use an alias of that
same class. Forward references do not cross separate `type` sections.
`clp-revised-type-order.led` covers this.

### Method-valued instance members

`step : method(integer)->integer;` before `shared` gives each object its own method. The member
holds a function whose first parameter is the receiver (the coercions of section 6.1.1), so
`x.step := f` accepts such a function, `g := x.step` yields one, and `x.step(n)` evaluates `x`
once and passes it first. Inside the class's methods `step(n)` means the current receiver's
member. For a generic member, for example `pick : method:(T)(T)->T;`, the stored value is a
polymorphic function `function:(T)(Class,T)->T`. The method's type parameters are independent of
the class's parameters; bounds may refer to enclosing class parameters. Calls
`x.pick:(integer)(1)` and `x.pick(1)` use explicit and inferred type arguments respectively,
including unqualified calls within methods. Selecting `x.pick` (or specializing
`x.pick:(integer)` without a call) yields an unbound function that takes the receiver
explicitly. Inherited members keep the original declaring class as the receiver type,
specialized with the inherited class arguments. As with other nested polymorphic signatures,
default constructor inference does not deduce class parameters from a polymorphic function
argument alone; supply class arguments explicitly if no other field determines them.

A selected shared method such as `y.describe` is also an unbound function, with the statically
selected receiver class as its first argument. For example, `g := y.describe; g(x)` invokes the
virtual method of `x`, not of `y`. The selector expression is evaluated once, but its value is
not captured or used for dispatch; even a NIL selector with a known class type is valid. In
distinction, `Class.describe` selects a static implementation. Direct calls such as
`y.describe()` evaluate the receiver once and keep their normal virtual dispatch. Unqualified
calls such as `describe()` inside a method continue to use the current receiver, including
inherited method bodies.

**Compatibility change:** Earlier CLEDA programs using `f := y.describe` with a zero-argument
function variable and then `f()` must change the function type to `function(Counter)->string`
(for a `Counter` selector) and call `f(y)`, or retain the zero-argument type and write an
explicit callback, `f := function()->string begin return y.describe(); end;`. This rule applies
only to shared methods of revised classes. The original bound method selections of legacy
classes (including library methods like `1.plus`) are unchanged, even in `--clp` mode.

See `clp-revised-method-members.led`, `clp-revised-generic-method-members.led` and
`clp-revised-method-coercion.led`.

In CLEDA source, function assignment and argument matching are contravariant in value and lazy
parameters, invariant in reference parameters, and covariant in results. For coercion into a
method-valued member the first parameter must match the declaring receiver class exactly and be
passed by value (section 6.1.1). Legacy source retains its original function compatibility rules
when `--clp` is not enabled. The strict rule applies to user source compiled with `--clp` even
when it uses legacy declaration syntax. `clp-revised-function-variance.led` and `clp-errors.sh`
exercise these checks.

## Revised fixed arrays

In CLP mode, arrays may be declared directly, independently of the original library's generic
`array[T]` class:

``` leda
const N := 4;
type Row := array [N] of integer;
     Matrix := array [-2..2] of Row;
var m : Matrix;
begin
    m[-2][1] := 42;
    for m[-2][1] <- 7 | m[-2][1] <- 8 do print(m[-2][1]);
    // m[-2][1] is restored to 42 after search.
end;
```

- `array [N] of T` has indices 1 through N. An explicit inclusive integer range
  `array [L..H] of T` may include zero and negative indices. Bounds are signed integer literals
  or names of nonnegative literal integer constants (optionally preceded by a minus sign).
  Empty/inverted bounds and dimensions beyond the runtime's size limit are diagnosed. Nested
  arrays support up to 64 dimensions; the leaf type may be a non-generic class (including
  primitive types and enums), a revised generic parameter, or an applied revised class. Generic
  substitution preserves every dimension and the invariant element type. Generic calls and
  constructors can infer type arguments from the element types of arrays with matching bounds.
  The arrays themselves are not class types and cannot be supplied as class-bounded generic type
  arguments.
- Program and activation-local variables and omitted array fields in revised class constructors
  receive fresh storage, including all nested dimensions. Leaf elements initially contain NIL.
  Explicit constructor arguments, whole-array assignment, parameters and results share the
  underlying array; no implicit deep copy is performed. Compatibility requires identical bounds
  and invariant element types.
- Subscripts are integer expressions evaluated exactly once. Subscripting provides a normal
  assignable reference, including by-reference arguments, reversible assignment and nested or
  returned arrays. Undefined receivers/indices and out-of-bounds indices are runtime errors in
  both backends. Indexed references remain live across collection, including while evaluating
  the right-hand side of a store.
- Fixed arrays currently use ordinary boxed, traced storage. They do not support class methods,
  class-pattern bindings or the legacy array class's numeric unboxing; the original generic
  library arrays and their methods remain available unchanged. Fixed-array fields require
  revised class declarations.
- `clp-revised-array.led` checks indexing, bounds, aliasing, independent instances, reversible
  assignments and references across collection. `clp-revised-queens.led` adapts the array-based
  finite-domain queens example in figure 15 of the CLEDA paper using a higher-order range
  conjunction. It enumerates both four-queens solutions and verifies restoration of all four
  domains and the constraint store.

## Virtual shared variables

Revised class declarations may mix method signatures and ordinary variables in the `shared`
section, as in section 4.3.2 of the revised language definition:

``` leda
type Counter := class
    tag : integer;
shared
    count : integer;
    read : method()->integer;
end;
    Special := class of Counter
    shared
        count : integer;
    end;
method Counter.read()->integer;
begin return count; end;
var x : Counter;
begin
    Counter.count := 10;
    Special.count := 20;
    x := Special(1);
    print(x.read()); // 20: dynamic shared-member lookup
end;
```

- Each declared shared variable has one binding for the class, initially NIL (or a freshly
  allocated fixed array for a shared array declaration). Shared data is not part of the
  constructor argument list or instance layout. Shared function-valued variables use the
  ordinary closure ABI.
- Inherited shared variables refer to the original binding. Redeclaring a shared variable of the
  same type creates a different binding and preserves the inherited virtual slot. Overrides must
  be invariant in type; replacing a method with a shared variable, or the reverse, is rejected,
  as are collisions with instance members.
- Access through an instance, including an unqualified reference in a method, selects the
  runtime class and is read-only for the binding. Direct assignment, reversible assignment and
  by-reference passing of the binding require a class-qualified name. An inherited variable is
  class-qualified using its declaring class, rather than a subclass that merely inherits it.
  This follows the revised language's distinction between shared members and class-object
  instance members. Reading through NIL is an error. Read-only bindings do not make the objects
  they reference immutable (for example, their array elements can still be updated).
- Virtual table slots contain static reference descriptors pointing to the hidden global frame
  slots, not pointers into moving heap storage. Thus inherited bindings remain aliases across
  collection, and the same reference machinery handles assignment, argument passing and undoing
  reversible assignment on either backend.
- `clp-revised-shared.led` checks constructor layouts, dynamic lookup, inherited aliases and
  independent overrides, calls through a shared function, shared arrays, rollback, access from
  methods and collection during assignment. The negative regressions cover invalid overrides,
  read-only bindings, wrong types and undefined receivers.

## Revised parameterized classes

Use the revised colon-parenthesis syntax for declaring and applying generic classes (sections
4.3.1 and 4.3.2 of the revised definition):

``` leda
type Link := class:(T)
    datum : T;
    next : Link:(T);
shared
    first : method()->T;
end;
method Link.first()->T;
begin return datum; end;
var x : Link:(integer);
begin
    x := Link:(integer)(42, NIL);
    print(x.first());
end;
```

- A class can declare multiple named parameters with optional class bounds, e.g.
  `class:(A, B < integer)`. Unbounded parameters have bound `object`. Type arguments must be
  classes, revised applied classes or in-scope type parameters. The bounds are enforced, but the
  unknown formal type is not interchangeable with its bound. Bounds may refer to enclosing
  formals and earlier parameters in the same list, e.g. `class:(A,B < A)` or
  `function:(X,T < Box:(X))`. Bounds are checked after substituting all actual type arguments; a
  value of `B` can be used as `A`, but not the reverse. Self and forward bounds are not
  introduced by the parameter list.
- Recursive class members, nested applications, typed constructors, member selection, method
  parameters/results and higher-order callbacks retain actual type arguments. Mutable class
  applications are invariant: `Link:(integer)` cannot be assigned to `Link:(object)` or
  `Link:(string)`. By-reference parameters require matching types. Generic-dependent callback
  signatures use contravariant value/name arguments and invariant reference arguments.
- A revised generic subclass can specialize or forward a parent's parameters, e.g.
  `class:(T) of Pair:(integer,T)`. Inherited fields and method signatures are specialized while
  retaining their original storage offsets and virtual slots. Method bodies are written
  separately with the class parameters in scope, not repeated for each application.
- All applications use the same runtime class table and boxed method implementation.
  Type-independent shared variables are common to all applications; shared variables depending
  on a type parameter are rejected. Type-parameter-dependent methods may be overridden after
  specializing the inherited signature (see below).
- The legacy bracket-based generic library retains its original compatibility rules. Revised
  applied types and revised formal parameters cannot be supplied to legacy generic templates.
  Raw revised generic types, class patterns on revised generic templates, and pattern bindings
  involving revised generic values are currently unsupported in type declarations and patterns.
  A raw generic class name in a constructor call can infer class arguments from actuals.
- Revised class member types can refer to later revised classes in the same `type` declaration
  section, including applied generic classes:

``` leda
type Node := class:(T)
    datum:T;
    owner:Chain:(T);
end;
    Chain := class:(U)
        root:Node:(U);
    end;
```

All references share the eventual class identity and actual type arguments; the compiler checks
that the later definition has the required number of parameters and validates application bounds
after completing the section. Undefined forward names and inconsistent arities are compile-time
errors. Forward references in class-member types include arrays, callbacks, shared declarations
and method signatures. Superclasses and aliases may also come later in the same type section
(see below).

- `clp-revised-generics.led` adapts the recursive Link and List examples from figures 3, 5 and 6
  of the CLEDA paper using explicit member names and ordinary default constructors (including
  explicit NIL for absent links). It covers multiple instantiations, nested applications,
  constrained parameters, specialized inheritance, shared data, closures, mutation, backtracking
  and forced collection. See `clp-revised-aliases.led` for the overloaded version.

### Parameterized functions and methods

Named functions and separately defined revised methods may introduce their own type parameters,
independently of class parameters:

``` leda
function identity:(T)(x:T)->T;
begin return x; end;

type Box := class:(X)
    datum:X;
shared
    fold:method:(Z)(Z,function(Z,X)->Z)->Z;
end;
```

The method definition repeats the type parameters and their bounds; it may rename the parameters
provided the signature still matches. Callers may explicitly apply type arguments, for example
`identity:(integer)(7)` or `box.fold:(real)(0.0, fn)`. They may also omit type arguments at a
call when the static value argument types determine them, e.g. `identity(7)` or
`box.fold(0.0, fn)`. A type application without value arguments produces a specialized closure.
Polymorphic function types such as `function:(T)(T)->T` may also be assigned and passed as
higher-order arguments. Their parameter names are immaterial, but their bounds and signatures
must match. Class and function parameter substitution is performed in the shared frontend; the
runtime uses existing boxed closures and method slots.

`clp-revised-reduce.led` adapts figures 6 and 7 of the CLEDA paper, including the integer sum
(7) and real product (24), using explicit insertion methods and a mixed integer/real callback.
It also tests inherited parameterized methods, polymorphic higher-order arguments, recursion,
reference arguments, backtracking and escaped closures under forced collection.

Anonymous functions may also declare type parameters. The header's semicolon is optional in CLP
mode, as in the paper:

``` leda
var id:function:(T)(T)->T;
begin
    id:=function:(U)(x:U)->U begin return x; end;
    print(id:(integer)(42));
end;
```

The closure can capture surrounding variables and class/function type parameters, and can be
passed or returned just like a named function. Explicit specialized closure selections remain
read-only; calls can infer type arguments.

#### Implicit type inference

Inference is local to a call and never changes the declaration, polymorphic variable, runtime
closure or virtual method slot. It collects exact static type evidence from value, lazy and
reference arguments, invariant actual parameters of applied classes (including specialized
ancestors), and ordinary callback parameter and result types. An applied dependent bound can
propagate information from an inferred formal to another, e.g. `readBox:(X,T < Box:(X))(T)->X`
can recover `X` from the known `T`.

All inferred parameters must be present, agree in both directions when repeated, satisfy their
substituted bounds, and pass the normal argument-conformance checks. `NIL` supplies no evidence.
Inference does not invent a superclass for differing actual types, infer from an expected result
or assignment type, infer from nested quantified callback signatures, or specialize a closure
selected without value arguments. A bare dependent bound `B < A` alone does not determine `A`.
In such cases an explicit type application remains available. Distinct storage forms in
overloads are not ranked against one another.

A revised subclass may override a method whose signature depends on its class parameters, or a
method with its own type parameters. Compare against the inherited signature after replacing the
parent's class parameters. Method parameters are alpha-renamed; their count and bounds must
match. The replacement accepts contravariant value/name arguments, invariant reference
arguments, and a covariant result, retaining the inherited virtual slot, alias and
Boolean/relational calling convention. Erasing a method's own quantifiers or narrowing its
accepted types is rejected. Legacy class syntax still cannot override a generic-dependent
method. Dependent method bounds are specialized with the class arguments before checking an
override or selecting a method. Quantifiers are alpha-renamed in nested polymorphic signatures
as well; their bounds must match after renaming.

### Overloaded method aliases and constructors

A revised shared method can have a second name used for overload resolution. Its separately
defined body still uses the declared member name, and its original virtual slot is retained:

``` leda
type List := class:(X)
    datum:X;
shared
    init:method new();
    init2:method new(X);
    add:method plus(X);
end;
```

- Operators use the existing Leda operator names (e.g. `plus`, `times`, `equals`, `negation`).
  The compiler looks for a named member first, then for a matching alias if no named member
  exists. The alias can also be called directly: `lst.plus(x)`. Matching is performed against
  its specialized signature, including parameter storage forms. Among applicable overloads, a
  signature dominates another if all argument forms are identical, every value/name type is
  conformable to the corresponding other type, and at least one is strictly narrower. Reference
  types must match in both directions. A unique undominated overload is required; crossing or
  identical signatures and differing storage forms remain ambiguous. Results and declaration
  order do not break ties.
- Procedure-valued arithmetic, relational and other non-logical binary operators can be used as
  statements in CLP mode, e.g. `lst + x;`. Ordinary expressions still require a result. The
  logical operators retain their predicate behavior.
- `new` or `method new(...)` declares an initializer procedure. When a class supplies one or
  more initializers, its constructor selects a matching initializer, allocates a fresh instance
  with undefined scalar fields and independent fixed-array fields, invokes the initializer, and
  returns that instance. No implicit default constructor is available when initializers exist.
  The receiver remains traced in a private activation across argument evaluation, nested calls
  and collection; reference and lazy arguments retain their normal semantics. Constructors may
  be inherited. A named override inherits its alias if none is repeated; changing an inherited
  alias is rejected.
- Classes without initializers retain the original revised default constructor (zero arguments
  or one argument per instance field). Ambiguous overloads, missing constructor overloads, and
  constructor methods returning a value are diagnosed.

#### Generic constructors

A revised initializer can have independent type parameters, for example:

``` leda
type Convert := class:(X)
    datum:X;
shared
    init:method new:(T)(T,function(T)->X);
end;
method Convert.init:(T)(x:T; fn:function(T)->X);
begin datum:=fn(x); end;
```

Given `toText:function(integer)->string`, these calls all construct `Convert:(string)` instances
initialized by the same method:

- `Convert(42,toText)` infers both class and initializer parameters.
- `Convert:(string)(42,toText)` supplies the class parameter and infers the initializer
  parameter.
- `Convert:(string):(integer)(42,toText)` supplies both parameter lists. For a non-generic
  revised class the first list denotes initializer parameters, e.g.
  `Plain:(integer)(42,toText)`.

Only a procedure may be an initializer, whether or not parameterized. Class and initializer
parameters are inferred together for each candidate, using static argument evidence and
substituted dependent bounds. A named `new` initializer retains priority when applicable;
otherwise the unique most-specific applicable alias is selected. Explicit initializer arguments
filter out non-parameterized candidates. Initialization uses the existing traced receiver and
virtual slots; inference and specialization never evaluate the source arguments.

Default field constructors infer class parameters from all fields, including inherited and
nested applied fields, e.g. `Link(42,NIL)`. The class name may be left unqualified only if every
class parameter can be inferred. No evidence is taken from the assignment target, NIL or omitted
arguments; use explicit class arguments for empty/default construction and explicit initializer
arguments when necessary. Conflicting evidence and equal or incomparable applicable overloads
are diagnosed rather than resolved by the result type.

#### Parameterized method aliases and class-qualified calls

- Parameterized methods may declare aliases, e.g.
  `fold:method reduce:(Z)(Z,function(Z,X)->Z)->Z;`. `lst.reduce:(integer)(0,integer.plus)`
  filters overloads by type parameter count, bounds and specialized argument signature. A
  specialized unbound function may be selected using `lst.reduce:(integer)` if exactly one alias
  matches the type arguments. As with ordinary aliases, a real member name takes precedence and
  ambiguous matches are rejected. Specificity compares the specialized value argument
  signatures, not the strength of the original quantifier bounds. A call without explicit type
  arguments also probes generic aliases using inference before comparing applicable specialized
  signatures. Generic operator methods/aliases can infer their parameters from operands.
- A method body (including a lexically nested function) can use an alias without spelling
  `self.`, e.g. `replace(x)` or `reduce:(integer)(0,integer.plus)`. A real lexical binding,
  including a global name, takes precedence over an implicit alias. Use `self.alias` to
  disambiguate. Explicit and implicit alias selection without value arguments produces an
  unbound function with the receiver as its first argument if exactly one method matches. A
  generic alias without type arguments remains polymorphic. Dispatch uses the receiver supplied
  to the function, not the selector. Ambiguous selections are rejected, even with an expected
  function type. This applies to named methods as well as aliases in revised classes. For an
  explicitly bound callback, use an anonymous function that calls the desired instance. Legacy
  class method selections retain their original semantics.
- Class-qualified revised methods are first-class unbound functions. `Box:(integer).get` has an
  explicit receiver of type `Box:(integer)` as its first source argument.
  `Box:(integer).get(box)` invokes the implementation selected by the named class, not an
  override on the receiver's actual class. This permits explicit parent-method calls. Class
  arguments specialize the receiver and signature; a distinct method parameter list may be
  supplied, e.g. `Box:(integer).choose:(string)(box,"text",42)`. Class-qualified aliases use the
  same overload checks with an explicit receiver. Generic class methods require class type
  arguments; type-independent shared variables still designate the same class storage for all
  applications. The wrapper forwards reference and lazy arguments without evaluating them again
  and retains predicate results.
- `clp-revised-aliases.led` adapts the CLEDA List examples with `method new`, `method plus`,
  operator statements and `lst.plus(x)`. It adds an explicit one-argument Link initializer
  rather than supporting partially filled default constructors, and uses the existing library's
  mixed integer/real multiplication via a callback. It also checks inherited alias dispatch,
  argument storage forms, independently initialized arrays and collection.

## Additional paper examples and polymorphism checks

`clp-revised-polymorphism.led` checks anonymous parameterized closures, captured state surviving
collection, explicit generic alias overloads, specialized method closures, reference arguments,
and virtual dispatch through applied parent types, including a contravariant override.

`clp-revised-method-functions.led` checks implicit aliases, lexical name precedence, explicit
bound callbacks and unbound generic method functions, class-qualified static parent dispatch,
reference/lazy arguments, shared storage, relational alternatives and escaped closures under GC.

`clp-revised-method-coercion.led` checks object-selected methods called with different
receivers, static versus virtual dispatch, generic quantifiers, method-field assignment, alias
selection, lazy and reference arguments, and backtracking. The negative tests reject an unbound
selection with an omitted or incompatible receiver.

The method coercion change updated the previous bound-value tests rather than removing them:
`clp-revised-method-functions.led` passes the receiver to named and alias selections but retains
the explicit lexically bound callback; `clp-revised-polymorphism.led`, `clp-revised-reduce.led`,
`clp-revised-bounds.led` and `clp-revised-generic-arrays.led` pass the receiver to their saved
polymorphic or specialized functions. Their original functional and GC checks remain.
`clp-legacy-method-selection.led` runs in both legacy and `--clp` modes to verify direct and
implicit calls, bound closures from legacy subclass instances after the selector variable
changes, primitive-library methods, and retention through collection.

`clp-revised-bounds.led` checks dependent class, function and method bounds, transitive formal
subtyping, substitution through inheritance, alpha-renamed polymorphic callbacks and static and
virtual closures. `clp-revised-specificity.led` checks constructors, explicit and implicit
aliases, operators, a unique winner over incomparable candidates, lazy arguments and virtual
dispatch. Both run in the interpreter and native C backend, including forced collection.

`clp-revised-inference.led` checks inferred named/anonymous calls, constant and variable
polymorphic closures, applied ancestor and dependent bound inference, callbacks, virtual
methods, static and implicit aliases, operators, lazy/reference arguments, backtracking and
escaped closures. The integer and real reductions in `clp-revised-reduce.led` also use
inference; explicit specialization remains covered by other calls.

`clp-revised-constructors.led` checks inferred default field construction, joint and explicit
initializer parameterization, inherited and overridden generic initializers, applied dependent
bounds, named priority and overload specificity, by-reference and lazy arguments, independent
array fields and receiver survival through nested allocations. The recursive Link and overloaded
List paper adaptations also use inferred construction.

`clp-revised-generic-arrays.led` checks generic fixed-array locals, nested and applied element
types, inherited fields, explicit and inferred signatures, generic virtual methods, constructor
inference, escaped closures, reversible element assignments and references across collection.

`clp-revised-forward.led` checks mutually recursive generic and plain class members, applied
method bounds, callback and array signatures, deferred dependent bounds, virtual dispatch,
inferred constructors and cyclic object graphs through collection.

`clp-revised-family.led` adapts the seven family facts and mother, father and grandfather
inference rules in figures 8–10. It checks forward and reverse queries with restored variable
bindings. The original PROLOG clauses and historical LEDA `suspend` syntax are expressed using
current CLEDA goals and reversible assignment, not a second parser. Existing tests also cover
the paper's map coloring, N-Queens, interval and age examples. The historical library API and
examples are not claimed to be source-identical.

## Compatibility limits

This is a CLP extension to this repository's Leda dialect, not a complete implementation of
every syntactic change in the 1993 revised language definition. The revised declarations above
coexist with the original class and method syntax. Fixed arrays have the restrictions noted
above. Some local revised classes remain unsupported (see [Local revised classes](#local-revised-classes)). Revised polymorphic method
overrides require matching quantifier bounds; legacy generic overriding is not supported.
Existing library names are retained. It does not import the historical CLEDA distribution's
library. Boolean-returning overrides of legacy deterministic Boolean methods retain the
inherited Boolean ABI and evaluate their return expression to the first solution. Boolean values
are not automatically evaluated in every polymorphic or generic context. Like the existing
relation engine, search is depth-first and may be nonterminating; no fairness, tabling, implicit
language-level unification, or built-in real-arithmetic solver is provided (the user-level
linear solver and its objective library are described in [CLP.md](CLP.md)).

Deep continuation searches need additional live GC roots. The runtime root stack is bounded at
4096 entries (up from 250), and every internal root push checks its capacity before writing.
This is not a guarantee of unbounded search depth.

The regression suite runs the CLP examples and revised-syntax tests against independent
reference files in the interpreter and native C backend. It also checks backtracking of small
finite-domain, linear-real and finite-tree models under forced collection.
