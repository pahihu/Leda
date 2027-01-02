#ifndef LEDA_NET_H
#define LEDA_NET_H
#include <stdint.h>
intptr_t leda_tcp_open(const char *host, intptr_t port, int listen_only);
intptr_t leda_tcp_accept(intptr_t id);
intptr_t leda_tcp_port(intptr_t id);
int leda_tcp_close(intptr_t id);
int leda_tcp_send(intptr_t id,const char *text);
char *leda_tcp_read(intptr_t id,intptr_t limit);
const char *leda_tcp_error(void);
char *leda_http_encode(const char *start,const char *headers,const char *body);
char *leda_http_read(intptr_t id,int response);
char *leda_http_part(const char *message,const char *part);
#endif
