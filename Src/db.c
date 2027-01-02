/* Optional synchronous text SQL binding. No managed heap pointers are retained. */
#include "db.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef LEDA_DB
#include <sqlite3.h>
#include <libpq-fe.h>

typedef struct Connection {
    intptr_t id;
    sqlite3 *sqlite;
    PGconn *pg;
    char error[1024];
    int broken;
    struct Connection *next;
} Connection;
typedef struct Result {
    intptr_t id, owner;
    int rows, cols;
    intptr_t affected;
    char **cells;
    struct Result *next;
} Result;
static Connection *connections;
static Result *results;
static intptr_t last_id;
static char open_error[1024];

static intptr_t next_id(void) {
    if (last_id == INTPTR_MAX) return 0;
    return ++last_id;
}
static void error(Connection *c, const char *s) {
    snprintf(c ? c->error : open_error, sizeof open_error, "%s",
        s && *s ? s : "database operation failed");
}
static Connection *connection(intptr_t id) {
    Connection *c;
    for (c = connections; c; c = c->next) if (c->id == id) return c;
    return NULL;
}
static Result *result(intptr_t id) {
    Result *r;
    for (r = results; r; r = r->next) if (r->id == id) return r;
    return NULL;
}
static void free_result(Result *r) {
    size_t i;
    for (i = 0; i < (size_t)r->rows * r->cols; ++i) free(r->cells[i]);
    free(r->cells);
    free(r);
}
int leda_db_available(void) { return 1; }
const char *leda_db_error(intptr_t id) {
    Connection *c = connection(id);
    return c ? c->error : id == 0 ? open_error : "invalid database connection";
}
intptr_t leda_db_open(const char *driver, const char *dsn) {
    Connection *c = calloc(1, sizeof *c);
    open_error[0] = 0;
    if (!c) { error(NULL, "out of memory"); return 0; }
    if (!strcmp(driver, "sqlite")) {
        if (sqlite3_open(dsn, &c->sqlite) != SQLITE_OK ||
            sqlite3_exec(c->sqlite, "PRAGMA foreign_keys=ON", NULL, NULL, NULL) != SQLITE_OK) {
            error(NULL, c->sqlite ? sqlite3_errmsg(c->sqlite) : "SQLite open failed");
            goto fail;
        }
    } else if (!strcmp(driver, "postgresql")) {
        c->pg = PQconnectdb(dsn);
        if (!c->pg || PQstatus(c->pg) != CONNECTION_OK) {
            error(NULL, c->pg ? PQerrorMessage(c->pg) : "PostgreSQL open failed");
            goto fail;
        }
        if (PQsetClientEncoding(c->pg, "UTF8") != 0) {
            error(NULL, PQerrorMessage(c->pg)); goto fail;
        }
    } else { error(NULL, "unknown database driver"); goto fail; }
    c->id = next_id();
    if (!c->id) { error(NULL, "database handle space exhausted"); goto fail; }
    c->next = connections; connections = c;
    return c->id;
fail:
    if (c->sqlite) sqlite3_close(c->sqlite);
    if (c->pg) PQfinish(c->pg);
    free(c); return 0;
}
int leda_db_close(intptr_t id) {
    Connection **p = &connections, *c;
    Result **rp = &results, *r;
    while (*p && (*p)->id != id) p = &(*p)->next;
    if (!*p) return 0;
    c = *p;
    while (*rp) {
        if ((*rp)->owner == id) {
            r = *rp; *rp = r->next; free_result(r);
        } else rp = &(*rp)->next;
    }
    *p = c->next;
    if (c->sqlite) sqlite3_close(c->sqlite);
    if (c->pg) PQfinish(c->pg);
    free(c); return 1;
}
int leda_db_transaction(intptr_t id) {
    Connection *c = connection(id);
    if (!c || c->broken) return -1;
    if (c->sqlite) return !sqlite3_get_autocommit(c->sqlite);
    switch (PQtransactionStatus(c->pg)) {
        case PQTRANS_IDLE: return 0;
        case PQTRANS_INTRANS: case PQTRANS_INERROR: return 1;
        default: return -1;
    }
}
int leda_db_release(intptr_t id) {
    Result **p = &results, *r;
    while (*p && (*p)->id != id) p = &(*p)->next;
    if (!*p) return 0;
    r = *p; *p = r->next; free_result(r); return 1;
}
intptr_t leda_db_count(intptr_t id, int which) {
    Result *r = result(id);
    if (!r) return -1;
    return which == 0 ? r->rows : which == 1 ? r->cols :
        which == 2 ? r->affected : -1;
}
const char *leda_db_cell(intptr_t id, intptr_t row, intptr_t col) {
    Result *r = result(id);
    if (!r || row < 0 || col < 0 || row >= r->rows || col >= r->cols) return NULL;
    return r->cells[(size_t)row*r->cols+col];
}
static void free_params(char **v, int n) {
    int i; for (i = 0; i < n; ++i) free(v[i]);
    free(v);
}
/* Wire format: concatenated byte-length:value; -1: represents SQL NULL. */
static int params(const char *s, char ***out, int *n) {
    char **v = NULL; size_t len, remaining = strlen(s); int count = 0;
    while (remaining) {
        char *value = NULL, **tmp;
        if (remaining >= 3 && !strncmp(s, "-1:", 3)) {
            s += 3; remaining -= 3;
        } else {
            if (*s < '0' || *s > '9') goto fail;
            len = 0;
            while (*s >= '0' && *s <= '9') {
                unsigned d = *s++ - '0'; --remaining;
                if (len > (SIZE_MAX-d)/10) goto fail;
                len = len*10+d;
            }
            if (!remaining || *s++ != ':') goto fail;
            --remaining;
            if (len > remaining || len > INT_MAX) goto fail;
            value = malloc(len+1);
            if (!value) goto fail;
            memcpy(value, s, len); value[len] = 0; s += len; remaining -= len;
        }
        if (count == INT_MAX || (size_t)count+1 > SIZE_MAX/sizeof *v) { free(value); goto fail; }
        tmp = realloc(v, ((size_t)count+1)*sizeof *v);
        if (!tmp) { free(value); goto fail; }
        v = tmp; v[count++] = value;
    }
    *out = v; *n = count; return 1;
fail:
    free_params(v, count); return 0;
}
static int append_row(Result *r) {
    char **p;
    size_t old = (size_t)r->rows*r->cols, n;
    if (r->rows == INT_MAX || !r->cols ||
        (size_t)r->rows+1 > SIZE_MAX/sizeof *p/(size_t)r->cols) return 0;
    n = ((size_t)r->rows+1)*r->cols;
    p = realloc(r->cells, n*sizeof *p);
    if (!p) return 0;
    r->cells = p;
    memset(p+old, 0, (n-old)*sizeof *p);
    ++r->rows; return 1;
}
static int cell(Result *r, int col, const char *s, size_t n) {
    char *p;
    if (!s || memchr(s, 0, n)) return 0;
    p = malloc(n+1); if (!p) return 0;
    memcpy(p, s, n); p[n] = 0;
    r->cells[(size_t)(r->rows-1)*r->cols+col] = p;
    return 1;
}
static int sqlite_exec(Connection *c, Result *r, const char *sql, char **v, int n) {
    sqlite3_stmt *stmt = NULL;
    const char *tail;
    int i, rc, slots, ok = 0;
    unsigned char *used = NULL;
    sqlite3_int64 changed_before = sqlite3_total_changes64(c->sqlite);
    rc = sqlite3_prepare_v2(c->sqlite, sql, -1, &stmt, &tail);
    if (rc != SQLITE_OK) goto sqlfail;
    if (!stmt) { error(c, "empty SQL statement"); goto done; }
    while (*tail == ' ' || *tail == '\t' || *tail == '\n' || *tail == '\r') ++tail;
    if (*tail) { error(c, "only one SQL statement is allowed"); goto done; }
    slots = sqlite3_bind_parameter_count(stmt);
    used = calloc(n ? (size_t)n : 1, 1);
    if (!used) goto memory;
    for (i = 1; i <= slots; ++i) {
        const char *name = sqlite3_bind_parameter_name(stmt, i);
        char *end; long k;
        if (!name || name[0] != '$' || name[1] < '1' || name[1] > '9') goto bindings;
        k = strtol(name+1, &end, 10);
        if (*end || k < 1 || k > n) goto bindings;
        used[k-1] = 1;
        rc = v[k-1] ? sqlite3_bind_text(stmt, i, v[k-1], -1, SQLITE_TRANSIENT) : sqlite3_bind_null(stmt, i);
        if (rc != SQLITE_OK) goto sqlfail;
    }
    for (i = 0; i < n; ++i) if (!used[i]) goto bindings;
    r->cols = sqlite3_column_count(stmt);
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (!append_row(r)) goto memory;
        for (i = 0; i < r->cols; ++i) {
            int type = sqlite3_column_type(stmt, i);
            if (type == SQLITE_NULL) continue;
            if (type == SQLITE_BLOB) { error(c, "binary SQL values are not supported"); goto done; }
            const unsigned char *s = sqlite3_column_text(stmt, i);
            int bytes = sqlite3_column_bytes(stmt, i);
            if (!cell(r, i, (const char *)s, bytes)) goto memory;
        }
    }
    if (rc != SQLITE_DONE) goto sqlfail;
    if (sqlite3_total_changes64(c->sqlite) != changed_before) {
        sqlite3_int64 count = sqlite3_changes64(c->sqlite);
        if (count > INTPTR_MAX) { error(c, "affected row count overflow"); goto done; }
        r->affected = (intptr_t)count;
    }
    ok = 1; goto done;
bindings: error(c, "parameters must be $1 through $n, all supplied"); goto done;
memory: error(c, "result too large, out of memory or contains NUL"); goto done;
sqlfail: error(c, sqlite3_errmsg(c->sqlite));
done:
    sqlite3_finalize(stmt); free(used); return ok;
}
static int pg_exec(Connection *c, Result *r, const char *sql, char **v, int n) {
    PGresult *p = PQexecParams(c->pg, sql, n, NULL, (const char *const *)v, NULL, NULL, 0);
    int ok = 0, i, j;
    if (!p) { error(c, PQerrorMessage(c->pg)); return 0; }
    if (PQresultStatus(p) != PGRES_TUPLES_OK && PQresultStatus(p) != PGRES_COMMAND_OK) {
        /* COPY changes the protocol state; close/reopen the connection if attempted. */
        if (PQresultStatus(p) == PGRES_COPY_IN || PQresultStatus(p) == PGRES_COPY_OUT ||
            PQresultStatus(p) == PGRES_COPY_BOTH) {
            c->broken = 1; error(c, "COPY is unsupported; close and reopen the connection");
        } else error(c, PQresultErrorMessage(p));
        goto done;
    }
    r->cols = PQnfields(p);
    for (i = 0; i < PQntuples(p); ++i) {
        if (!append_row(r)) goto memory;
        for (j = 0; j < r->cols; ++j) {
            if (PQgetisnull(p,i,j)) continue;
            if (!cell(r,j,PQgetvalue(p,i,j),PQgetlength(p,i,j))) goto memory;
        }
    }
    {
        const char *tag = PQcmdStatus(p);
        const char *s = (!strncmp(tag,"INSERT",6) || !strncmp(tag,"UPDATE",6) ||
            !strncmp(tag,"DELETE",6) || !strncmp(tag,"MERGE",5)) ? PQcmdTuples(p) : "";
        intptr_t x = 0;
        for (; *s; ++s) {
            int d = *s-'0';
            if (d < 0 || d > 9 || x > (INTPTR_MAX-d)/10) { error(c,"affected row count overflow"); goto done; }
            x = x*10+d;
        }
        r->affected = x;
    }
    ok = 1; goto done;
memory: error(c, "result too large, out of memory or contains NUL");
done: PQclear(p); return ok;
}
intptr_t leda_db_exec(intptr_t id, const char *sql, const char *encoded) {
    Connection *c = connection(id);
    Result *r; char **v; int n, ok;
    if (!c) return 0;
    if (c->broken) { error(c,"connection must be closed and reopened"); return 0; }
    c->error[0] = 0;
    if (!params(encoded, &v, &n)) { error(c,"invalid parameter encoding or out of memory"); return 0; }
    r = calloc(1, sizeof *r);
    if (!r) { free_params(v,n); error(c,"out of memory"); return 0; }
    r->id = next_id(); r->owner = id;
    if (!r->id) { error(c,"database handle space exhausted"); ok = 0; }
    else ok = c->sqlite ? sqlite_exec(c,r,sql,v,n) : pg_exec(c,r,sql,v,n);
    free_params(v,n);
    if (!ok) { free_result(r); return 0; }
    r->next = results; results = r; return r->id;
}
#else
int leda_db_available(void) { return 0; }
intptr_t leda_db_open(const char *driver, const char *dsn) { (void)driver; (void)dsn; return 0; }
int leda_db_close(intptr_t h) { (void)h; return 0; }
const char *leda_db_error(intptr_t h) { (void)h; return "database support requires a DB=1 build"; }
intptr_t leda_db_exec(intptr_t h,const char *s,const char *p) { (void)h; (void)s; (void)p; return 0; }
intptr_t leda_db_count(intptr_t h,int w) { (void)h; (void)w; return -1; }
const char *leda_db_cell(intptr_t h,intptr_t r,intptr_t c) { (void)h; (void)r; (void)c; return NULL; }
int leda_db_release(intptr_t h) { (void)h; return 0; }
int leda_db_transaction(intptr_t h) { (void)h; return -1; }
#endif
