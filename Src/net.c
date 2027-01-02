/* Synchronous text networking. All state is outside the moving heap. */
#include "net.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#if defined(_WIN32) && !defined(__MSYS__) && !defined(__CYGWIN__)
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
typedef int SockLen;
#define BAD INVALID_SOCKET
#define sockclose closesocket
#define INTERRUPTED (WSAGetLastError()==WSAEINTR)
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netdb.h>
#include <netinet/in.h>
#include <unistd.h>
typedef int Sock;
typedef socklen_t SockLen;
#define BAD (-1)
#define sockclose close
#define INTERRUPTED (errno==EINTR)
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#define BODY_MAX (8u*1024u*1024u)
#define HEADER_MAX (64u*1024u)
typedef struct Connection {
    intptr_t id;
    Sock fd;
    int listener;
    size_t pos,end;
    char buffer[8192];
    struct Connection *next;
} Connection;
static Connection *connections;
static intptr_t last_id;
static char error[128];
static void fail(const char *s) { snprintf(error,sizeof error,"%s",s); }
const char *leda_tcp_error(void) { return error; }
static Connection *find(intptr_t id) {
    Connection *c;
    for(c=connections;c;c=c->next) if(c->id==id) return c;
    fail("invalid TCP handle"); return NULL;
}
static intptr_t adopt(Sock fd,int listener) {
    Connection *c;
    if(last_id==INTPTR_MAX || !(c=calloc(1,sizeof *c))) {
        sockclose(fd); fail("cannot allocate TCP handle"); return 0;
    }
#ifdef SO_NOSIGPIPE
    { int one=1; setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,(const void*)&one,sizeof one); }
#endif
    /* Bound stalled reads and writes; connect itself uses the OS timeout. */
#if defined(_WIN32) && !defined(__MSYS__) && !defined(__CYGWIN__)
    { DWORD ms=5000;
      setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,(const char*)&ms,sizeof ms);
      setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,(const char*)&ms,sizeof ms); }
#else
    { struct timeval tv={5,0};
      setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);
      setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv); }
#endif
    c->id=++last_id; c->fd=fd; c->listener=listener;
    c->next=connections; connections=c;
    return c->id;
}
intptr_t leda_tcp_open(const char *host,intptr_t port,int listener) {
    struct addrinfo hints,*list,*a;
    char service[8]; Sock fd=BAD;
    error[0]=0;
#if defined(_WIN32) && !defined(__MSYS__) && !defined(__CYGWIN__)
    { static int initialized; WSADATA data;
      if (!initialized) {
        if (WSAStartup(MAKEWORD(2,2),&data)) { fail("Winsock startup failed"); return 0; }
        initialized=1;
      }
    }
#endif
    if(port<0 || port>65535 || (!listener && !port)) { fail("invalid TCP port"); return 0; }
    snprintf(service,sizeof service,"%u",(unsigned)port);
    memset(&hints,0,sizeof hints);
    hints.ai_family=AF_UNSPEC; hints.ai_socktype=SOCK_STREAM;
    if(getaddrinfo(host,service,&hints,&list)) {
        fail("TCP address lookup failed"); return 0;
    }
    for(a=list;a;a=a->ai_next) {
        fd=socket(a->ai_family,a->ai_socktype,a->ai_protocol);
        if(fd==BAD) continue;
        if(listener) {
            if(!bind(fd,a->ai_addr,(SockLen)a->ai_addrlen) && !listen(fd,16)) break;
        } else if(!connect(fd,a->ai_addr,(SockLen)a->ai_addrlen)) break;
        sockclose(fd); fd=BAD;
    }
    freeaddrinfo(list);
    if(fd==BAD) { fail(listener?"TCP listen failed":"TCP connect failed"); return 0; }
    return adopt(fd,listener);
}
intptr_t leda_tcp_accept(intptr_t id) {
    Connection *c=find(id); Sock fd;
    if(!c || !c->listener) { fail("not a TCP listener"); return 0; }
    do fd=accept(c->fd,NULL,NULL); while(fd==BAD && INTERRUPTED);
    if(fd==BAD) { fail("TCP accept failed or timed out"); return 0; }
    return adopt(fd,0);
}
intptr_t leda_tcp_port(intptr_t id) {
    Connection *c=find(id); struct sockaddr_storage addr; SockLen n=sizeof addr;
    if(!c || getsockname(c->fd,(struct sockaddr*)&addr,&n)) return 0;
    if(addr.ss_family==AF_INET) return ntohs(((struct sockaddr_in*)&addr)->sin_port);
    if(addr.ss_family==AF_INET6) return ntohs(((struct sockaddr_in6*)&addr)->sin6_port);
    return 0;
}
int leda_tcp_close(intptr_t id) {
    Connection **p=&connections,*c;
    while(*p && (*p)->id!=id) p=&(*p)->next;
    if(!*p) { fail("invalid TCP handle"); return 0; }
    c=*p; *p=c->next; sockclose(c->fd); free(c); return 1;
}
int leda_tcp_send(intptr_t id,const char *text) {
    Connection *c=find(id); size_t n=strlen(text);
    if(!c || c->listener) { fail("not a TCP stream"); return 0; }
    while(n) {
        int r=send(c->fd,text,(int)(n>INT_MAX?INT_MAX:n),MSG_NOSIGNAL);
        if(r<0 && INTERRUPTED) continue;
        if(r<=0) { fail("TCP send failed or timed out"); return 0; }
        text+=r; n-=(size_t)r;
    }
    return 1;
}
/* Returns 1 with buffered data, 0 at EOF, -1 on failure. */
static int fill(Connection *c) {
    int r;
    if(c->pos<c->end) return 1;
    do r=recv(c->fd,c->buffer,sizeof c->buffer,0); while(r<0 && INTERRUPTED);
    if(r<0) { fail("TCP read failed or timed out"); return -1; }
    c->pos=0; c->end=(size_t)r; return r>0;
}
static char *slice(const char *p,size_t n) {
    char *s=malloc(n+1); if(s) { memcpy(s,p,n); s[n]=0; } return s;
}
char *leda_tcp_read(intptr_t id,intptr_t limit) {
    Connection *c=find(id); size_t n;
    if(!c || c->listener || limit<=0 || limit>BODY_MAX) { fail("invalid TCP read"); return NULL; }
    switch(fill(c)) {
        case -1:return NULL;
        case 0:return slice("",0);
        default:break;
    }
    n=c->end-c->pos; if(n>(size_t)limit) n=(size_t)limit;
    if(memchr(c->buffer+c->pos,0,n)) { c->pos+=n; fail("NUL in TCP text"); return NULL; }
    { char *r=slice(c->buffer+c->pos,n); c->pos+=n; return r; }
}
typedef struct Buffer { char *p; size_t n,cap; } Buffer;
static int append(Buffer *b,const char *p,size_t n,size_t max) {
    if(n>max-b->n) return 0;
    if(b->n+n+1>b->cap) {
        size_t cap=b->cap?b->cap*2:256; char *q;
        if(cap<b->n+n+1) cap=b->n+n+1;
        q=realloc(b->p,cap); if(!q) return 0;
        b->p=q; b->cap=cap;
    }
    memcpy(b->p+b->n,p,n); b->n+=n; b->p[b->n]=0; return 1;
}
static int line(Connection *c,Buffer *b) {
    for(;;) {
        char ch;
        if(fill(c)!=1) return 0;
        ch=c->buffer[c->pos++];
        if(!ch || !append(b,&ch,1,HEADER_MAX)) return 0;
        if(ch=='\n') return b->n>=2 && b->p[b->n-2]=='\r';
    }
}
static int bytes(Connection *c,Buffer *b,size_t n) {
    while(n) {
        size_t take;
        if(fill(c)!=1) return 0;
        take=c->end-c->pos; if(take>n) take=n;
        if(memchr(c->buffer+c->pos,0,take) || !append(b,c->buffer+c->pos,take,BODY_MAX+HEADER_MAX)) return 0;
        c->pos+=take; n-=take;
    }
    return 1;
}
static int token(unsigned char c) {
    return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') ||
        (c && strchr("!#$%&'*+-.^_`|~",c));
}
static int equal(const char *a,size_t n,const char *b) {
    size_t i;
    if(strlen(b)!=n) return 0;
    for(i=0;i<n;i++) {
        unsigned char x=a[i],y=b[i];
        if(x>='A'&&x<='Z') x+=32;
        if(y>='A'&&y<='Z') y+=32;
        if(x!=y) return 0;
    }
    return 1;
}
static int header(const char *p,const char *e,const char **colon,const char **v,const char **end) {
    const char *q=p;
    while(q<e && token((unsigned char)*q)) ++q;
    if(q==p || q==e || *q!=':') return 0;
    *colon=q++; while(q<e && (*q==' '||*q=='\t')) ++q;
    *v=q;
    for(;q<e;q++) if(((unsigned char)*q<32 && *q!='\t') || (unsigned char)*q==127) return 0;
    while(e>*v && (e[-1]==' '||e[-1]=='\t')) --e;
    *end=e; return 1;
}
static int decimal(const char *p,const char *e,size_t *n) {
    *n=0; if(p==e) return 0;
    for(;p<e;p++) {
        unsigned d=(unsigned)(*p-'0');
        if(d>9 || *n>(BODY_MAX-d)/10) return 0;
        *n=*n*10+d;
    }
    return 1;
}
static int start_ok(const char *p,size_t n,int response) {
    const char *end=p+n,*a,*b,*q;
    for(q=p;q<end;q++) if((unsigned char)*q<32 || (unsigned char)*q==127) return 0;
    a=memchr(p,' ',n); if(!a) return 0;
    if(response) {
        if(!equal(p,(size_t)(a-p),"HTTP/1.1") && !equal(p,(size_t)(a-p),"HTTP/1.0")) return 0;
        if(end-a<4 || a[1]<'1'||a[1]>'5'||a[2]<'0'||a[2]>'9'||a[3]<'0'||a[3]>'9') return 0;
        return end-a==4 || a[4]==' ';
    }
    if(a==p) return 0;
    for(q=p;q<a;q++) if(!token((unsigned char)*q)) return 0;
    b=memchr(a+1,' ',(size_t)(end-a-1));
    return b && a+1<b && a[1]=='/' &&
        (equal(b+1,(size_t)(end-b-1),"HTTP/1.1") || equal(b+1,(size_t)(end-b-1),"HTTP/1.0"));
}
char *leda_http_encode(const char *start,const char *headers,const char *body) {
    Buffer b={0}; const char *p=headers,*e,*c,*v,*end; char framing[100];
    size_t n=strlen(body); int bodyless=0,host=0;
    if(n>BODY_MAX || !start_ok(start,strlen(start),!strncmp(start,"HTTP/",5))) goto bad;
    if(!strncmp(start,"HTTP/",5)) {
        const char *status=strchr(start,' ')+1;
        bodyless=status[0]=='1' || !strncmp(status,"204",3) || !strncmp(status,"304",3);
        if(bodyless && n) goto bad;
    }
    if(!append(&b,start,strlen(start),HEADER_MAX) || !append(&b,"\r\n",2,HEADER_MAX)) goto bad;
    while(*p) {
        e=strstr(p,"\r\n");
        if(!e || !header(p,e,&c,&v,&end) ||
            equal(p,(size_t)(c-p),"Content-Length") ||
            equal(p,(size_t)(c-p),"Transfer-Encoding") ||
            equal(p,(size_t)(c-p),"Connection")) goto bad;
        if(equal(p,(size_t)(c-p),"Host")) {
            if(host || v==end) goto bad;
            host=1;
        }
        if(!append(&b,p,(size_t)(e+2-p),HEADER_MAX)) goto bad;
        p=e+2;
    }
    if(bodyless) strcpy(framing,"Connection: close\r\n\r\n");
    else snprintf(framing,sizeof framing,"Connection: close\r\nContent-Length: %u\r\n\r\n",(unsigned)n);
    if(!append(&b,framing,strlen(framing),HEADER_MAX) || !append(&b,body,n,BODY_MAX+HEADER_MAX)) goto bad;
    return b.p;
bad: free(b.p); fail("invalid or oversized HTTP message"); return NULL;
}
char *leda_http_read(intptr_t id,int response) {
    Connection *s=find(id); Buffer b={0},l={0};
    const char *p,*e,*c,*v,*end; size_t n=0,body_start; int length=0,chunked=0,status=0;
    if(response<0 || response>2 || !s || s->listener || !line(s,&b) || !start_ok(b.p,b.n-2,response)) goto bad;
    if(response) { p=strchr(b.p,' ')+1; status=(p[0]-'0')*100+(p[1]-'0')*10+p[2]-'0'; }
    for(;;) {
        size_t start=b.n;
        if(!line(s,&b)) goto bad;
        if(b.n-start==2) break;
        p=b.p+start; e=b.p+b.n-2;
        if(!header(p,e,&c,&v,&end)) goto bad;
        if(equal(p,(size_t)(c-p),"Content-Length")) {
            if(length || !decimal(v,end,&n)) goto bad;
            length=1;
        } else if(equal(p,(size_t)(c-p),"Transfer-Encoding")) {
            if(chunked || !response || !equal(v,(size_t)(end-v),"chunked")) goto bad;
            chunked=1;
        }
    }
    if(length && chunked) goto bad;
    body_start=b.n;
    if(response && (status<200 || status==204 || status==304 || response==2)) {
        if(status<200) goto bad; /* no informational responses */
        return b.p;
    }
    if(chunked) {
        for(;;) {
            size_t k=0; int digits=0;
            l.n=0; if(!line(s,&l)) goto bad;
            for(p=l.p;p<l.p+l.n-2 && *p!=';';p++) {
                unsigned d;
                if(*p>='0'&&*p<='9') d=(unsigned)(*p-'0');
                else if(*p>='a'&&*p<='f') d=(unsigned)(*p-'a'+10);
                else if(*p>='A'&&*p<='F') d=(unsigned)(*p-'A'+10);
                else goto bad;
                if(k>(BODY_MAX-d)/16) goto bad;
                k=k*16+d; digits=1;
            }
            if(!digits || k>BODY_MAX-(b.n-body_start)) goto bad;
            if(!k) {
                size_t trailers=0;
                do {
                    l.n=0; if(!line(s,&l) || l.n>HEADER_MAX-trailers) goto bad;
                    trailers+=l.n;
                    if(l.n!=2 && !header(l.p,l.p+l.n-2,&c,&v,&end)) goto bad;
                } while(l.n!=2);
                break;
            }
            if(!bytes(s,&b,k)) goto bad;
            l.n=0; if(!line(s,&l) || l.n!=2) goto bad;
        }
    } else if(length) {
        if(!bytes(s,&b,n)) goto bad;
    } else if(response) {
        int r;
        while((r=fill(s))==1) {
            size_t k=s->end-s->pos;
            if(k>BODY_MAX-(b.n-body_start) || !bytes(s,&b,k)) goto bad;
        }
        if(r<0) goto bad;
    }
    free(l.p); return b.p;
bad:
    free(b.p); free(l.p); fail("invalid, incomplete or oversized HTTP message"); return NULL;
}
char *leda_http_part(const char *message,const char *part) {
    const char *p=message,*e=strstr(p,"\r\n"),*c,*v,*end;
    if(!e) return NULL;
    if(!strcmp(part,"@start")) return slice(p,(size_t)(e-p));
    p=e+2;
    while((e=strstr(p,"\r\n"))) {
        if(e==p) return !strcmp(part,"@body")?slice(e+2,strlen(e+2)):NULL;
        if(!header(p,e,&c,&v,&end)) return NULL;
        if(equal(p,(size_t)(c-p),part)) return slice(v,(size_t)(end-v));
        p=e+2;
    }
    return NULL;
}
