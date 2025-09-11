#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

char *strdup_safe(const char *s){
    if(!s) return NULL;
    char *d = strdup(s);
    if(!d){ perror("strdup"); exit(1); }
    return d;
}

char *join_paths(const char *a, const char *b){
    if(!a || !b) return NULL;
    size_t la = strlen(a), lb = strlen(b);
    int need_slash = (la>0 && a[la-1]!='/');
    char *out = malloc(la + lb + 2);
    if(!out){ perror("malloc"); exit(1); }
    strcpy(out, a);
    if(need_slash) strcat(out, "/");
    strcat(out, b);
    return out;
}

void trim_trailing_newline(char *s){
    if(!s) return;
    size_t l = strlen(s);
    if(l>0 && s[l-1] == '\n') s[l-1] = '\0';
}

int is_all_whitespace(const char *s){
    if(!s) return 1;
    for(; *s; ++s) if(!(*s==' '||*s=='\t'||*s=='\n'||*s=='\r')) return 0;
    return 1;
}
