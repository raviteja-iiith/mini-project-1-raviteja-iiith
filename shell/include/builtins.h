#ifndef BUILTINS_H
#define BUILTINS_H

#include "parser.h"
#include "jobs.h"
#include <signal.h>

int run_builtin(token_t *tokens, const char *rawline, int background_allowed);
int handle_signals_init();

// Global variable for foreground process group
extern volatile sig_atomic_t child_pid_foreground;

#endif