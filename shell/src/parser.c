#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include "parser.h"

static bool is_input(token_t *t) {
    return t && t->type == TOKEN_REDIR_IN;
}

static bool is_output(token_t *t) {
    return t && (t->type == TOKEN_REDIR_OUT || t->type == TOKEN_REDIR_APPEND);
}

static bool is_pipe(token_t *t) {
    return t && t->type == TOKEN_PIPE;
}

static bool is_amp(token_t *t) {
    return t && t->type == TOKEN_AMP;
}

static bool is_semicolon(token_t *t) {
    return t && t->type == TOKEN_SEMI;
}

static bool is_end(token_t *t) {
    return t && t->type == TOKEN_END;
}

// Grammar validation functions
bool validate_atomic(token_t **cur) {
    if (!(*cur) || (*cur)->type != TOKEN_NAME) {
        return false;
    }
    *cur = (*cur)->next;

    while (*cur && ((*cur)->type == TOKEN_NAME || is_input(*cur) || is_output(*cur))) {
        if (is_input(*cur) || is_output(*cur)) {
            *cur = (*cur)->next; // Skip redirection operator
            if (!(*cur) || (*cur)->type != TOKEN_NAME) {
                return false; // Redirection must be followed by filename
            }
        }
        *cur = (*cur)->next;
    }
    return true;
}

bool validate_cmd_group(token_t **cur) {
    if (!validate_atomic(cur)) return false;

    while (*cur && is_pipe(*cur)) {
        *cur = (*cur)->next;
        if (!validate_atomic(cur)) return false;
    }
    return true;
}

bool validate_syntax(token_t *head) {
    token_t *cur = head;

    // Handle empty input
    if (!cur || is_end(cur)) {
        return true;
    }

    if (!validate_cmd_group(&cur)) {
        return false;
    }

    while (cur && (is_amp(cur) || is_semicolon(cur))) {
        token_type op_type = cur->type;
        cur = cur->next;
        
        // If we hit end after an operator, that's okay for background (&) but not for semicolon
        if (is_end(cur)) {
            return op_type == TOKEN_AMP;
        }
        
        if (!validate_cmd_group(&cur)) {
            return false;
        }
    }

    // Handle optional trailing &
    if (cur && cur->type == TOKEN_AMP) {
        cur = cur->next;
    }

    return is_end(cur);
}

// Debug: print tokens
void print_tokens(token_t *head) {
    token_t *cur = head;
    while (cur) {
        printf("Token Type: %d, Text: %s\n", cur->type, cur->text ? cur->text : "(null)");
        cur = cur->next;
    }
}

static token_t *create_token(token_type type, const char *text) {
    token_t *token = malloc(sizeof(token_t));
    if (!token) return NULL;
    
    token->type = type;
    token->text = NULL;
    token->next = NULL;
    
    if (text) {
        token->text = strdup(text);
        if (!token->text) {
            free(token);
            return NULL;
        }
    }
    
    return token;
}

token_t *tokenize(const char *line) {
    if (!line) return NULL;
    
    token_t *head = NULL;
    token_t *tail = NULL;
    
    const char *p = line;
    
    while (*p) {
        // Skip whitespace
        while (*p && isspace(*p)) p++;
        if (!*p) break;
        
        token_t *token = NULL;
        
        // Check for operators
        if (*p == '|') {
            token = create_token(TOKEN_PIPE, NULL);
            p++;
        } else if (*p == ';') {
            token = create_token(TOKEN_SEMI, NULL);
            p++;
        } else if (*p == '&') {
            // Check if it's && (conditional) - treat as invalid for now
            if (*(p + 1) == '&') {
                token = create_token(TOKEN_INVALID, NULL);
                p += 2;
            } else {
                token = create_token(TOKEN_AMP, NULL);
                p++;
            }
        } else if (*p == '<') {
            token = create_token(TOKEN_REDIR_IN, NULL);
            p++;
        } else if (*p == '>') {
            if (*(p + 1) == '>') {
                token = create_token(TOKEN_REDIR_APPEND, NULL);
                p += 2;
            } else {
                token = create_token(TOKEN_REDIR_OUT, NULL);
                p++;
            }
        } else if (*p == '"') {
            // Handle double-quoted strings - keep the quotes in the token
            const char *start = p;
            p++; // Skip opening quote
            while (*p && *p != '"') {
                if (*p == '\\' && *(p + 1)) {
                    p += 2; // Skip escaped character
                } else {
                    p++;
                }
            }
            if (*p == '"') {
                p++; // Include closing quote
            }
            
            char *name = malloc(p - start + 1);
            if (!name) {
                free_tokens(head);
                return NULL;
            }
            strncpy(name, start, p - start);
            name[p - start] = '\0';
            
            token = create_token(TOKEN_NAME, name);
            free(name);
        } else if (*p == '\'') {
            // Handle single-quoted strings - keep the quotes in the token
            const char *start = p;
            p++; // Skip opening quote
            while (*p && *p != '\'') {
                p++;
            }
            if (*p == '\'') {
                p++; // Include closing quote
            }
            
            char *name = malloc(p - start + 1);
            if (!name) {
                free_tokens(head);
                return NULL;
            }
            strncpy(name, start, p - start);
            name[p - start] = '\0';
            
            token = create_token(TOKEN_NAME, name);
            free(name);
        } else {
            // Read a name token
            const char *start = p;
            while (*p && !isspace(*p) && *p != '|' && *p != ';' && *p != '&' && *p != '<' && *p != '>') {
                p++;
            }
            
            if (p > start) {
                char *name = malloc(p - start + 1);
                if (!name) {
                    // Clean up and return NULL
                    free_tokens(head);
                    return NULL;
                }
                strncpy(name, start, p - start);
                name[p - start] = '\0';
                
                token = create_token(TOKEN_NAME, name);
                free(name);
            }
        }
        
        if (!token) {
            free_tokens(head);
            return NULL;
        }
        
        // Add token to list
        if (!head) {
            head = tail = token;
        } else {
            tail->next = token;
            tail = token;
        }
    }
    
    // Add end token
    token_t *end_token = create_token(TOKEN_END, NULL);
    if (!end_token) {
        free_tokens(head);
        return NULL;
    }
    
    if (!head) {
        head = end_token;
    } else {
        tail->next = end_token;
    }
    
    return head;
}

void free_tokens(token_t *tokens) {
    while (tokens) {
        token_t *next = tokens->next;
        if (tokens->text) {
            free(tokens->text);
        }
        free(tokens);
        tokens = next;
    }
}