#ifndef UTILS_H
#define UTILS_H

#define _GNU_SOURCE
#include <stddef.h>

char *strdup_safe(const char *s);
char *join_paths(const char *a, const char *b);
void trim_trailing_newline(char *s);
int is_all_whitespace(const char *s);

#endif
