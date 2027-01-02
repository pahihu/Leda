# Leda libraries

This directory contains reusable Leda source modules. Applications and
regression examples are in [Test](../Test/README.md), not here.

The compiler reads includes from its current working directory, then from
each `-I` directory in command-line order. For example, from the repository root:

```sh
make
platforms/linux/opt/lc -ILib Test/chap2a.led
platforms/linux/opt/lc -ILib --clp -s 2000 -m 100000 Test/clp-fd-test.led
```

From inside Test, use `-I../Lib`. The Makefile and native-test wrapper pass
this automatically. Use the same include option when generating C with
`lc -C`; the generated executable needs no library source at runtime.

## Standard library and book utilities

- `std.led` is the standard runtime source, included first in both dialects.
  See the [standard collections reference](../Doc/STD.md) for arrays, linked
  lists, hash tables and binary search trees.
- `intList.led`, `flist.led` and `olist.led` are integer, functional and
  object-oriented list implementations from the book. Choose the appropriate
  one; they are not interchangeable definitions.
- `tree.led`, `dictionary.led`, `table.led`, `random.led`, `event.led`,
  `pattern.led` and `split.led` are reusable data structure and algorithm
  utilities. See the chapter examples in Test for their include order.

## Constraint logic programming

The 16 `clp-*.led` modules require the `--clp` dialect. The
[CLP library reference](../Doc/CLP.md) lists their interfaces, prerequisites,
examples, and limitations; [CLEDA.md](../Doc/CLEDA.md) explains the dialect's
syntax, predicate and reversible assignment semantics.

Include the required modules explicitly, once each, after std.led and in
dependency order. The library modules are pure source includes, with no
separate C solver, package installer or runtime file loader.

## Database access and object persistence

- `db.led` is the optional parameterized SQL interface and text framing codec.
- `orm.led` adds explicit joined-table inheritance, single-level reads and
  transactional graph saves. Include it after db.led. See the
  [database and ORM reference](../Doc/DB.md). Build with DB=1.

## JSON and networking

- `json.led` provides JsonReader, JsonWriter and JsonValue for strict JSON text.
- `tcp.led` provides synchronous text TCP connections and listeners.
- `http.led` (after both modules) adds HTTP/1.1 and JSON REST requests.
  See [JSON, TCP and HTTP REST](../Doc/NET.md). The test-only loopback server
  is in Test/.
