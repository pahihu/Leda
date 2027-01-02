#ifndef LEDA_JSON_H
#define LEDA_JSON_H
/* Returned strings are malloc-owned; NULL means invalid/missing. */
char *leda_json(const char *op, const char *text, const char *key);
#endif
