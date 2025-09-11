#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>

typedef enum {TOKEN_NAME, TOKEN_PIPE, TOKEN_SEMI, TOKEN_AMP, TOKEN_REDIR_IN, TOKEN_REDIR_OUT, TOKEN_REDIR_APPEND, TOKEN_END, TOKEN_INVALID} token_type;

typedef struct token {
    token_type type;
    char *text; // only for TOKEN_NAME
    struct token *next;
} token_t;
typedef struct token token_t;

token_t *tokenize(const char *line);
void free_tokens(token_t *t);
void free_tokens(token_t *tokens);
bool validate_syntax(token_t *t);

#endif
