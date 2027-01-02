# SQL and object persistence

Two optional source libraries provide a small synchronous database binding
and a joined-table ORM for Leda/CLEDA. They are independent of CLP and of
each other except that the ORM uses the SQL binding. The design is explicit:
ordinary objects, simple lists, parameterized SQL, and no reflection,
automatic lazy loading, query language or schema migration framework.

## Building

The normal build has no database dependencies. Build with SQLite (3.37 or
newer) and PostgreSQL's libpq development libraries installed:

```sh
# Debian/Ubuntu
sudo apt install pkg-config libsqlite3-dev libpq-dev
make DB=1
make DB=1 test-db
make DB=1 test-db-native
```

On macOS install SQLite, libpq and pkg-config (e.g. Homebrew), and make their
pkg-config files visible through PKG_CONFIG_PATH. On MSYS2 install matching
SQLite and PostgreSQL client development packages for the compiler target,
and use BUILDENV=msys. No server is required for SQLite; libpq is a client
library. DB_CFLAGS and DB_LIBS may override pkg-config. DB=1 adds a separate
`-db` suffix to build directories, also when using GC=boehm or
TARGET=sanitize.

From the repository root, interpreted and generated C examples:

```sh
platforms/linux/opt-db/lc -ILib --clp Test/db-orm.led
platforms/linux/opt-db/lc -ILib --clp -C /tmp/db-demo.c Test/db-orm.led
cc -std=c99 -ISrc /tmp/db-demo.c platforms/linux/opt-db/libleda.a \
  $(pkg-config --libs sqlite3 libpq) -o /tmp/db-demo
printf 'sqlite\n:memory:\n' | /tmp/db-demo
```

The example reads two newline-terminated lines (driver and DSN). Both
dialects use the same source API. If the optional support is not built,
dbAvailable() is false, dbOpen() returns NIL, and dbOpenError() explains
the missing build option.

## SQL binding — Lib/db.led

Include std.led and db.led once, in that order. A connection is explicitly
opened and closed; there are no global implicit transactions.

| Interface | Meaning |
|---|---|
| dbAvailable() -> boolean | Is the optional binding compiled in? |
| dbOpen(driver, dsn:string) -> DbConnection | Driver "sqlite" (path, or ":memory:") or "postgresql" (libpq conninfo/URI). NIL on failure. |
| dbOpenError() -> string | Most recent open error, copied into a Leda string. |
| DbConnection.query(sql, encoded:string) -> DbResult | Execute **one** SQL statement; NIL on failure. Every successful statement has a result, including DDL and DML. |
| DbConnection.execute(sql, encoded:string) -> boolean | Same operation, immediately releases its result. |
| DbConnection.error() -> string | Last SQL error, empty after successful query. |
| DbConnection.transactionState() -> integer | 0 = idle; 1 = active/failed transaction; -1 = invalid or unusable. |
| DbConnection.close() -> boolean | Close connection, invalidate its outstanding results; false for stale handle. |
| DbResult.rows(), columns() -> integer | Number of returned rows/columns, -1 if closed. |
| DbResult.affected() -> integer | Directly affected rows for DML, otherwise zero; -1 if closed. |
| DbResult.at(row,col:integer) -> string | Zero-based cell, NIL for SQL NULL, invalid coordinates or released result. |
| DbResult.close() | Release materialized rows. Safe to repeat. |

The only common value representation is text or NIL. Explicit SQL CASTs
are useful for parameters whose type PostgreSQL cannot infer. Dates, numbers
and booleans can be converted explicitly by the application; returned text
format is the database's format. SQLite binary BLOB results and embedded NUL
bytes are rejected, and PostgreSQL bytea is returned in its textual form.
SQLite foreign keys are enabled on open. The SQLite runtime recognises
numeric $1, $2, etc. placeholders, including repeated or out-of-order
occurrences. Supply exactly the required number of values in numeric
order. PostgreSQL uses PQexecParams with text parameters. For portability,
use PostgreSQL-compatible placeholders, not SQLite ? or named parameters.

```leda
include "std.led";
include "db.led";

var db:DbConnection; r:DbResult;
begin
    db:=dbOpen("sqlite",":memory:");
    if defined(db) then begin
        if db.execute("CREATE TABLE notes (id INTEGER PRIMARY KEY, message TEXT)","") then
            if db.execute("INSERT INTO notes VALUES ($1,$2)",
                dbField("1")+dbField("O'Reilly")) then begin
                r:=db.query("SELECT message FROM notes WHERE id=$1",dbField("1"));
                if defined(r) then begin
                    if r.rows()=1 then print(r.at(0,0));
                    r.close();
                end;
            end;
        if db.close() then print("\n");
    end else print(dbOpenError());
end;
```

Never concatenate user-provided values into SQL. SQL identifiers are not
parameters: choose them from trusted schema definitions. SQL results are
materialized, not streaming: close them promptly. No managed-heap pointers
are kept by the C binding. Tokens are process-local, not addresses; do not
persist them. There is no connection pool, thread API, prepared-statement
cache, async I/O or COPY protocol. An attempted PostgreSQL COPY marks the
connection unusable; close/reopen it. SQLite statements with additional SQL
or trailing non-whitespace after the first statement are rejected.

Use SQL BEGIN, COMMIT and ROLLBACK for application-managed transactions.
With libpq use the usual connection options for authentication and TLS.
Don't log a DSN that contains credentials.

### Serialization and parameters

dbField(value:string) -> string frames one string using its decimal byte
length followed by a colon and the value. NIL is encoded as "-1:"; an empty
string is "0:". Concatenate fields in the agreed order. Empty encoding
represents zero fields. This format needs neither escaping nor a database
and can be nested (for example an address serialized into one outer field).
Strings are byte strings; use UTF-8 for portable text.

dbReader(encoded:string) -> DbReader constructs an independent cursor.
next() -> string returns the next field, which may be NIL; valid:boolean
indicates whether decoding succeeded. done() -> boolean means exactly the
whole input was consumed without errors. A malformed stream sets valid to
false. Always check done() when restoring a fixed number of fields. Do not
infer failure from a NIL field.

## ORM — Lib/orm.led

Include std.led, db.led and orm.led once, in that order. Define classes
derived from OrmObject. The inheritance mapping is joined-table inheritance:

```text
leda_object (id PK, kind, parent_id FK, data)
    |
    +-- leda_part_employee (id PK/FK leda_object.id, data)
            |
            +-- leda_part_manager (id PK/FK leda_part_employee.id, data)
```

The root holds **every** persistent identity, the discriminator, parent
reference and common root state. Every extra inheritance layer has its own
table containing just the additional serialized state, joined by the same
identity. A SELECT of one concrete object joins its declared inheritance
tables, not referenced objects. This intentionally uses one TEXT payload
per layer, not a reflected column per Leda field. If application-specific
searchable columns or indexes are required, use explicit SQL and a suitable
schema alongside the ORM.

### OrmObject mapping contract

| Member | Contract |
|---|---|
| id:string | NIL for new objects, generated decimal ID on successful save. Treat as immutable while persistent. Strings preserve BIGINT identities even on 32-bit Leda. |
| parent:OrmObject | Optional in-memory parent reference. |
| parentId:string | Stored parent identity; NIL for no parent. On load only this ID is populated (parent is NIL). |
| link(item:OrmObject) | Register another object to be included in graph saves; not itself a persisted relationship. |
| attach(child:OrmObject) | Set child's parent to self and register child in self's graph. |
| kind()->string | Stable concrete type identifier; default "object". Override for each stored type. |
| layers()->string | Concatenated dbField names of additional inheritance tables superclass-first, excluding leda_object. Default empty. |
| sleep()->boolean | Called exactly once prior to updating persistent contents, after IDs have been assigned to the graph. Use to transform in-memory fields or record reference IDs; false aborts the transaction. |
| awake()->boolean | Called once after all data for a selected object is restored. False reports load failure. Use to reconstruct derived in-memory fields. |
| getdata()->string | User-defined serialization of object contents for embedding (default empty). |
| rootdata()->string | Serialized common/root fields; defaults to getdata(). Override when getdata() includes derived-layer state. |
| partdata(layer:string)->string | Serialize that inheritance layer only; must return a non-NIL string. |
| restore(layer,value:string)->boolean | Restore root fields when layer="", or the named subclass payload; false rejects invalid data. |

All methods return ordinary values (not relations). A mapping must not change
kind, layers, identity, parent pointers or graph membership during a save.
Override getdata() for the complete serialization of a derived object if it
will also be embedded; override rootdata() separately so derived data is
not duplicated in the root. Embedded objects have no independent database
identity unless explicitly mapped and linked as persistent objects instead.
Nested serialized data can include freely chosen field formats.

Persist arbitrary non-parent associations by storing their target IDs in
the relevant payload during sleep(); register unsaved targets with link().
Parent has a database foreign key; other IDs in payloads are application
managed. To detach an object, clear both parent and parentId and adjust the
owner's edges list if needed. No relationship is traversed during reads.

### OrmStore CRUD

```leda
store:=ormStore(db);
ok:=store.init();
ok:=store.createLayer("employee","");
ok:=store.createLayer("manager","employee");
```

| Member | Meaning |
|---|---|
| ormStore(db:DbConnection)->OrmStore | Wrap an open connection; caller retains ownership. |
| init()->boolean | Create leda_object if absent. |
| createLayer(name,base:string)->boolean | Create one named layer referencing the immediate superclass's table. Empty base means root. Call in superclass-first order. |
| save(root:OrmObject)->boolean | Insert/update the complete registered graph, in a single transaction on an idle connection. |
| load(item:OrmObject, identity:string)->boolean | Load one object into the supplied instance of the correct concrete type. |
| remove(item:OrmObject)->boolean | Delete that object, clearing its identity on success. |
| children(identity:string)->DbResult | Select IDs and kinds of direct children (two columns, ordered by ID). Close returned result. |
| message:string | Error description for the latest store operation, or empty on success. |

Names are 1–53 ASCII lowercase letters, digits or underscores, prefixed with
`leda_part_` for table names. The schema definitions and discriminator must
remain stable. Existing schema definitions are not migrated or introspected.
Neither kind nor the kind's superclass declarations are inferred from Leda
reflection; the application supplies the mapping. See the executable
[Person, Employee, Manager and Address example](../Test/db-orm.led).

### Graph write and single-level read

Saving uses a work list and identity comparisons to discover distinct
in-memory objects reachable via explicit links and parent pointers.
After validating their mappings, it opens a transaction, inserts placeholder
root rows for new objects to establish all IDs, then calls sleep() and updates
each object's root and inheritance rows in superclass-first order. This
supports shared objects and cycles, including forward references between
new objects. Two distinct in-memory objects with the same already-assigned
ID are rejected. No hook is called during graph discovery. Any failure
rolls back SQL changes and restores the original id/parentId values.
Application fields changed by a hook are **not** rolled back; hooks should
not perform their own DB transactions or irreversible external actions.
Connections with an already-active transaction are rejected by save().

Loading uses one joined SELECT, restoring parentId, the root payload and
each subclass payload before awake(). It clears the in-memory parent and
edge list; application reference pointers should also be cleared in
restore() or awake(). The caller chooses the correct concrete class
(or queries its kind using SQL). There is no identity map or implicit
follow-up SELECT. If loading fails during restore/awake, the supplied object
may be partially populated; load into a fresh object and discard it on
failure. Concurrent updates are last-writer-wins; no version checking is
implied.

Deletion checks both ID and kind. SQL cascades through inheritance tables.
Other persistent children survive, with their parent_id set to NULL;
unrelated references embedded in serialized payloads are not automatically
rewritten. Existing in-memory references are not rewritten either. A caller
that wants ownership-cascade deletion must make that policy explicit.

### Testing

`make DB=1 test-db` and `make DB=1 test-db-native` run the common SQL/ORM
regression using an isolated in-memory SQLite database. For PostgreSQL use
a **fresh disposable database** with permission to create tables; do not
point the regression at application data. Provide a one-line DSN under 255
bytes through LEDA_PG_DSN. Use a fresh database for each run:

```sh
LEDA_PG_DSN='dbname=leda_test' make DB=1 test-db-postgres
LEDA_PG_DSN='dbname=leda_test_native' make DB=1 test-db-postgres-native
```

The same tests cover native and interpreted execution; the ordinary
regression also checks the dependency-free build's disabled binding.
