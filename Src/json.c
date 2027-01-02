#include "json.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>

/* JSON values retain their lexical representation, including exact numbers.
   No pointers into the managed Leda heap survive a primitive call. */
static char *copy(const char *s, const char *e) {
    size_t n = (size_t)(e-s);
    char *r = malloc(n+1);
    if (r) { memcpy(r,s,n); r[n]=0; }
    return r;
}
static const char *ws(const char *p) {
    while (*p && strchr(" \r\n\t",*p)) ++p;
    return p;
}
static int hex(unsigned char c) {
    if (c >= '0' && c <= '9') return c-'0';
    if (c >= 'a' && c <= 'f') return c-'a'+10;
    if (c >= 'A' && c <= 'F') return c-'A'+10;
    return -1;
}
static int digit(char c) { return c >= '0' && c <= '9'; }
static int hex4(const char **p, unsigned *n) {
    int i, h; *n=0;
    for (i=0;i<4;i++) {
        if ((h=hex((unsigned char)**p))<0) return 0;
        *n=*n*16+(unsigned)h; ++*p;
    }
    return 1;
}
/* Strict UTF-8, excluding overlong sequences, surrogates and > U+10FFFF. */
static int utf8(const unsigned char *p) {
    unsigned cp, min; int n,i;
    if (*p<128) return 1;
    if (*p>=0xc2 && *p<=0xdf) { n=2; cp=*p&31; min=128; }
    else if (*p>=0xe0 && *p<=0xef) { n=3; cp=*p&15; min=2048; }
    else if (*p>=0xf0 && *p<=0xf4) { n=4; cp=*p&7; min=65536; }
    else return 0;
    for (i=1;i<n;i++) {
        if ((p[i]&0xc0)!=0x80) return 0;
        cp=(cp<<6)|(p[i]&63);
    }
    return cp>=min && cp<=0x10ffff && !(cp>=0xd800 && cp<=0xdfff) ? n:0;
}
static char *emit(char *out,unsigned cp) {
    if (cp<128) *out++=(char)cp;
    else if (cp<2048) { *out++=(char)(0xc0|(cp>>6)); *out++=(char)(0x80|(cp&63)); }
    else if (cp<65536) {
        *out++=(char)(0xe0|(cp>>12)); *out++=(char)(0x80|((cp>>6)&63)); *out++=(char)(0x80|(cp&63));
    } else {
        *out++=(char)(0xf0|(cp>>18)); *out++=(char)(0x80|((cp>>12)&63));
        *out++=(char)(0x80|((cp>>6)&63)); *out++=(char)(0x80|(cp&63));
    }
    return out;
}
/* If output is requested, NUL cannot be represented in a Leda string. */
static const char *str(const char *p,char *out) {
    if (*p++!='"') return NULL;
    while (*p && *p!='"') {
        unsigned cp=(unsigned char)*p++;
        if (cp<32) return NULL;
        if (cp=='\\') {
            char c=*p++;
            switch(c) {
                case '"': case '\\': case '/': cp=(unsigned char)c; break;
                case 'b': cp=8; break; case 'f': cp=12; break;
                case 'n': cp=10; break; case 'r': cp=13; break; case 't': cp=9; break;
                case 'u':
                    if (!hex4(&p,&cp)) return NULL;
                    if (cp>=0xd800 && cp<=0xdbff) {
                        unsigned low;
                        if (*p!='\\' || p[1]!='u') return NULL;
                        p+=2;
                        if (!hex4(&p,&low) || low<0xdc00 || low>0xdfff) return NULL;
                        cp=0x10000+((cp-0xd800)<<10)+low-0xdc00;
                    } else if (cp>=0xdc00 && cp<=0xdfff) return NULL;
                    break;
                default: return NULL;
            }
            if (out) { if (!cp) return NULL; out=emit(out,cp); }
        } else if (cp>=128) {
            int n=utf8((const unsigned char *)p-1);
            if (!n) return NULL;
            if (out) { memcpy(out,p-1,(size_t)n); out+=n; }
            p+=n-1;
        } else if (out) *out++=(char)cp;
    }
    if (*p!='"') return NULL;
    if (out) *out=0;
    return p+1;
}
static const char *value(const char *p,unsigned depth) {
    char end;
    p=ws(p);
    if (depth>128) return NULL;
    if (*p=='"') return str(p,NULL);
    if (*p=='{' || *p=='[') {
        int object=*p=='{'; end=object?'}':']'; p=ws(p+1);
        if (*p==end) return p+1;
        for (;;) {
            if (object) {
                if (*p!='"' || !(p=str(p,NULL))) return NULL;
                p=ws(p); if (*p!=':') return NULL; ++p;
            }
            if (!(p=value(p,depth+1))) return NULL;
            p=ws(p);
            if (*p==end) return p+1;
            if (*p!=',') return NULL;
            p=ws(p+1);
        }
    }
    if (!strncmp(p,"true",4) || !strncmp(p,"null",4)) return p+4;
    if (!strncmp(p,"false",5)) return p+5;
    if (*p=='-') ++p;
    if (*p=='0') ++p;
    else {
        if (!digit(*p)) return NULL;
        do ++p; while (digit(*p));
    }
    if (*p=='.') {
        ++p; if (!digit(*p)) return NULL;
        do ++p; while (digit(*p));
    }
    if (*p=='e' || *p=='E') {
        ++p; if (*p=='+' || *p=='-') ++p;
        if (!digit(*p)) return NULL;
        do ++p; while (digit(*p));
    }
    return p;
}
static char *quote(const char *s) {
    static const char digits[]="0123456789abcdef";
    size_t len=strlen(s); char *r,*out;
    if (len>(SIZE_MAX-3)/6 || !(r=malloc(len*6+3))) return NULL;
    out=r; *out++='"';
    while (*s) {
        unsigned char c=(unsigned char)*s;
        if (c>=128) {
            int n=utf8((const unsigned char*)s);
            if (!n) { free(r); return NULL; }
            memcpy(out,s,(size_t)n); out+=n; s+=n; continue;
        }
        ++s;
        if (c=='"' || c=='\\') { *out++='\\'; *out++=(char)c; }
        else if (c<32) {
            memcpy(out,"\\u00",4); out+=4; *out++=digits[c>>4]; *out++=digits[c&15];
        } else *out++=(char)c;
    }
    *out++='"'; *out=0; return r;
}
char *leda_json(const char *op,const char *text,const char *key) {
    const char *p,*e; size_t index=0, wanted=0; int sizeMode=!strcmp(op,"size"), keyMode=!strcmp(op,"key");
    if (!strcmp(op,"quote")) return quote(text);
    p=ws(text); e=value(p,0);
    if (!e || *ws(e)) return NULL;
    if (!strcmp(op,"parse")) return copy(p,e);
    if (!strcmp(op,"string")) {
        char *r;
        if (*p!='"' || !(r=malloc((size_t)(e-p)+1))) return NULL;
        if (!str(p,r)) { free(r); return NULL; }
        return r;
    }
    if (!strcmp(op,"at") || keyMode) {
        if (*p!=(keyMode?'{':'[') || !*key) return NULL;
        while (*key) {
            unsigned d=(unsigned)(*key++-'0');
            if (d>9 || wanted>(SIZE_MAX-d)/10) return NULL;
            wanted=wanted*10+d;
        }
    } else if (!strcmp(op,"get")) {
        if (*p!='{') return NULL;
    } else if (sizeMode) {
        if (*p!='{' && *p!='[') return NULL;
    } else return NULL;
    { int object=*p=='{'; p=ws(p+1);
      while (*p!='}' && *p!=']') {
        int match;
        if (object) {
            const char *end=str(p,NULL);
            char *name=malloc((size_t)(end-p)+1);
            if (!name) return NULL;
            match=str(p,name)!=NULL;
            if (keyMode && index==wanted) {
                if (match) return name;
                free(name); return NULL;
            }
            match=match && !sizeMode && !keyMode && !strcmp(name,key);
            free(name); p=ws(ws(end)+1);
        } else match=!sizeMode && index==wanted;
        ++index;
        e=value(p,1);
        if (match) return copy(p,e);
        p=ws(e);
        if (*p!=',') break;
        p=ws(p+1);
      }
    }
    if(sizeMode) {
        char buf[32]; snprintf(buf,sizeof buf,"%zu",index);
        return copy(buf,buf+strlen(buf));
    }
    return NULL;
}
