#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include "prompt.h"
#include "parser.h"
#include "exec.h"
#include "jobs.h"
#include "history.h"
#include "builtins.h"
#include "utils.h"
#include <unistd.h>
#include <sys/wait.h>

static int job_completion_pending = 0;

int main(){
    jobs_init();
    history_init();
    handle_signals_init();

    char *line = NULL;
    size_t len = 0;

    while(1){
        // reap any finished background processes
        int status;
        pid_t pid;
        job_completion_pending = 0;
        
        // Non-blocking check for completed background jobs
        while((pid = waitpid(-1, &status, WNOHANG)) > 0){
            job_t *j = jobs_find_by_pid(pid);
            if(j){
                if(WIFEXITED(status) && WEXITSTATUS(status) == 0) { 
                    printf("%s with pid %d exited normally\n", j->cmdline, pid); 
                } else { 
                    printf("%s with pid %d exited abnormally\n", j->cmdline, pid); 
                }
                j->state = JOB_DONE;
                job_completion_pending = 1;
            }
        }
        if(job_completion_pending) {
            fflush(stdout);
        }
        
        show_prompt();
        ssize_t nread = getline(&line, &len, stdin);
        if(nread == -1){
            // EOF - Ctrl-D
            printf("logout\n");
            // kill all child processes
            // For safety, send SIGKILL to process group
            kill(0, SIGKILL);
            // Before exit(0);
            jobs_remove_done(); // Clean up finished jobs
            job_t *j = jobs_latest();
            while (j) {
                kill(-j->pid, SIGKILL);
                j = j->next;
            }
            exit(0);
        }
        
        trim_trailing_newline(line);
        if (line[0] == '\0') {
            continue;
        }
        
        // Handle log execute expansion - improved parsing
        char *original_line = NULL;
        char *expanded_line = NULL;
        
        // Look for "log execute" at start of line or after operators
        char *log_pos = strstr(line, "log execute ");
        if (log_pos != NULL) {
            // Check if it's at start or after a valid separator
            int valid_position = 0;
            if (log_pos == line) {
                valid_position = 1;
            } else {
                // Check character before "log execute"
                char *before = log_pos - 1;
                while (before >= line && (*before == ' ' || *before == '\t')) before--;
                if (before < line || *before == '|' || *before == ';' || *before == '&') {
                    valid_position = 1;
                }
            }
            
            if (valid_position) {
                char *rest = log_pos + 12; // Skip "log execute "
                char *endptr;
                int idx = strtol(rest, &endptr, 10);
                
                if (endptr != rest && idx > 0) {
                    // Skip whitespace after the number
                    while (*endptr == ' ' || *endptr == '\t') endptr++;
                    
                    // Get the command from history
                    char *hist_cmd = history_get_execute(idx);
                    if (hist_cmd && strlen(hist_cmd) > 0 && !is_all_whitespace(hist_cmd)) {
                        // Store original line for history
                        original_line = strdup_safe(line);
                        
                        // Calculate sizes for new line
                        size_t prefix_len = log_pos - line;
                        size_t hist_len = strlen(hist_cmd);
                        size_t suffix_len = strlen(endptr);
                        
                        expanded_line = malloc(prefix_len + hist_len + suffix_len + 4);
                        if (expanded_line) {
                            // Copy prefix (everything before "log execute")
                            strncpy(expanded_line, line, prefix_len);
                            expanded_line[prefix_len] = '\0';
                            
                            // Add history command
                            strcat(expanded_line, hist_cmd);
                            
                            // Add suffix (everything after the index)
                            if (*endptr && (*endptr == '|' || *endptr == ';' || *endptr == '&')) {
                                strcat(expanded_line, " ");
                            }
                            strcat(expanded_line, endptr);
                            
                            // Replace the line
                            free(line);
                            line = expanded_line;
                            len = strlen(line) + 1;
                        }
                        free(hist_cmd);
                    } else {
                        printf("Invalid history index!\n");
                        if (hist_cmd) free(hist_cmd);
                        continue;
                    }
                }
            }
        }
        
        if(is_all_whitespace(line)) {
            if (original_line) free(original_line);
            continue;
        }
        
        // tokenise & validate
        token_t *toks = tokenize(line);
        if(!toks || toks->type==TOKEN_INVALID){
            printf("Invalid Syntax!\n");
            if(toks) free_tokens(toks);
            if (original_line) free(original_line);
            continue;
        }
        
        if(!validate_syntax(toks)){
            printf("Invalid Syntax!\n");
            free_tokens(toks);
            if (original_line) free(original_line);
            continue;
        }
        
        // Store original command in history (the log execute command, not the expanded one)
        if (original_line) {
            history_store(original_line);
            free(original_line);
        } else {
            history_store(line);
        }
        
        // execute
        if (execute_line(toks, line) < 0) {
            // If execution failed critically, clean up but don't exit
            fprintf(stderr, "Execution failed\n");
            fflush(stderr);
        }
        
        free_tokens(toks);
        jobs_remove_done();
        
        // After each command, check for completed jobs again
        while((pid = waitpid(-1, &status, WNOHANG)) > 0){
            job_t *j = jobs_find_by_pid(pid);
            if(j && j->state != JOB_DONE){
                if(WIFEXITED(status) && WEXITSTATUS(status) == 0) { 
                    printf("%s with pid %d exited normally\n", j->cmdline, pid); 
                } else { 
                    printf("%s with pid %d exited abnormally\n", j->cmdline, pid); 
                }
                j->state = JOB_DONE;
                fflush(stdout);
            }
        }
    }
    
    free(line);
    return 0;
}