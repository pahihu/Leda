#ifndef LEDA_DB_H
#define LEDA_DB_H
#include <stdint.h>
/* Handles are positive integers, never addresses. Zero indicates failure. */
int leda_db_available(void);
intptr_t leda_db_open(const char *driver, const char *dsn);
int leda_db_close(intptr_t handle);
const char *leda_db_error(intptr_t handle);
intptr_t leda_db_exec(intptr_t handle, const char *sql, const char *encoded);
intptr_t leda_db_count(intptr_t handle, int which);
const char *leda_db_cell(intptr_t handle, intptr_t row, intptr_t col);
int leda_db_release(intptr_t handle);
int leda_db_transaction(intptr_t handle);
#endif
