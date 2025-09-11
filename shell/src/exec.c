#define _GNU_SOURCE
#include "exec.h"
#include "utils.h"
#include "jobs.h"
#include "history.h"
#include "builtins.h"
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>

extern int run_builtin(token_t *tokens, const char *rawline, int background_allowed);
extern int jobs_add(pid_t pid, const char *cmdline, job_state st);
extern volatile sig_atomic_t child_pid_foreground;

// Check if a token sequence contains only a builtin command (no pipes)
static int is_pure_builtin(token_t *tokens) {
    if (!tokens || tokens->type != TOKEN_NAME) return 0;
    
    // Check if we have pipes - if so, it's not a pure builtin
    for (token_t *t = tokens; t && t->type != TOKEN_END && t->type != TOKEN_SEMI && t->type != TOKEN_AMP; t = t->next) {
        if (t->type == TOKEN_PIPE) return 0;
    }
    
    const char *cmd = tokens->text;
    return (strcmp(cmd, "echo") == 0 || strcmp(cmd, "hop") == 0 || 
            strcmp(cmd, "reveal") == 0 || strcmp(cmd, "log") == 0 || 
            strcmp(cmd, "activities") == 0 || strcmp(cmd, "ping") == 0 ||
            strcmp(cmd, "fg") == 0 || strcmp(cmd, "bg") == 0);
}

static int run_external_pipeline(token_t **cmds, int ncmds, int background, const char *rawline){
    int i;
    int pipefds[2*(ncmds-1)];
    for(i=0;i<ncmds-1;i++){
        if(pipe(pipefds + i*2) < 0){ perror("pipe"); return -1; }
    }
    
    pid_t pids[ncmds];
    for(i=0;i<ncmds;i++){
        pid_t pid = fork();
        if(pid==0){
            // child
            // Create new process group for first process in pipeline
            if(i==0) {
                setpgid(0,0);
            } else {
                setpgid(0, pids[0]);
            }
            
            // stdin
            if(i>0){
                dup2(pipefds[(i-1)*2], STDIN_FILENO);
            }
            // stdout  
            if(i < ncmds-1){
                dup2(pipefds[i*2 + 1], STDOUT_FILENO);
            }
            // close all pipe fds
            for(int j=0;j<2*(ncmds-1);j++) close(pipefds[j]);
            
            token_t *t = cmds[i];
            char *argv[128]; int argc=0;

                                            //############## LLM Generated Code Begins ##############

            
            // Process tokens to build argv and handle redirections
            for(token_t *c=t; c && c->type!=TOKEN_END && c->type!=TOKEN_SEMI && c->type!=TOKEN_AMP && c->type!=TOKEN_PIPE; c=c->next){
                if(c->type==TOKEN_NAME){
                    argv[argc++] = c->text;
                } else if(c->type==TOKEN_REDIR_IN){
                    if(!c->next || c->next->type!=TOKEN_NAME){ 
                        fprintf(stderr, "No such file or directory\n"); 
                        _exit(1); 
                    }
                    int fd = open(c->next->text, O_RDONLY);
                    if(fd<0){ 
                        fprintf(stderr, "No such file or directory\n"); 
                        _exit(1); 
                    }
                    dup2(fd, STDIN_FILENO); 
                    close(fd);
                    c = c->next;
                } else if(c->type==TOKEN_REDIR_OUT){
                    if(!c->next || c->next->type!=TOKEN_NAME){ 
                        fprintf(stderr, "Unable to create file for writing\n"); 
                        _exit(1); 
                    }
                    int fd = open(c->next->text, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if(fd<0){ 
                        fprintf(stderr, "Unable to create file for writing\n"); 
                        _exit(1); 
                    }
                    dup2(fd, STDOUT_FILENO); 
                    close(fd);
                    c = c->next;
                } else if(c->type==TOKEN_REDIR_APPEND){
                    if(!c->next || c->next->type!=TOKEN_NAME){ 
                        fprintf(stderr, "Unable to create file for writing\n"); 
                        _exit(1); 
                    }
                    int fd = open(c->next->text, O_WRONLY | O_CREAT | O_APPEND, 0644);
                    if(fd<0){ 
                        fprintf(stderr, "Unable to create file for writing\n"); 
                        _exit(1); 
                    }
                    dup2(fd, STDOUT_FILENO); 
                    close(fd);
                    c = c->next;
                }
            }
                                            //############## LLM Generated Code ends ##############

            argv[argc] = NULL;
            if(argc==0) _exit(0);
            
            // For pipelines, try to execute builtin in child process first
            if(t && t->type == TOKEN_NAME) {
                int result = run_builtin(t, rawline, 1);
                if(result != -1) {
                    _exit(0);
                }
            }
            
            execvp(argv[0], argv);
            fprintf(stderr, "Command not found!\n");
            _exit(127);
        } else if(pid < 0){
            perror("fork");
            for(int j=0;j<2*(ncmds-1);j++) close(pipefds[j]);
            return -1;
        } else {
            // parent - set process group
            if(i==0) {
                setpgid(pid, pid);
            } else {
                setpgid(pid, pids[0]);  
            }
            pids[i]=pid;
        }
    }
    
    // parent closes pipes
    for(int j=0;j<2*(ncmds-1);j++) close(pipefds[j]);
    
    if(background){
        char *line_dup = strdup_safe(rawline);
        int job_id = jobs_add(pids[0], line_dup, JOB_RUNNING);
        printf("[%d] %d\n", job_id, pids[0]);
        free(line_dup);
        
        // Check immediately for completed background jobs
        int status;
        pid_t finished_pid;
        while ((finished_pid = waitpid(-1, &status, WNOHANG)) > 0) {
            job_t *job = jobs_find_by_pid(finished_pid);
            if (job) {
                if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                    printf("%s with pid %d exited normally\n", job->cmdline, finished_pid);
                } else {
                    printf("%s with pid %d exited abnormally\n", job->cmdline, finished_pid);
                }
                job->state = JOB_DONE;
                fflush(stdout);
            }
        }
        
        return 0;
    } else {
        child_pid_foreground = pids[0];
        int status;
        int stopped = 0;
        
        for(int k=0;k<ncmds;k++){
            waitpid(pids[k], &status, WUNTRACED);
            if(WIFSTOPPED(status)){
                char *cmd_dup = strdup_safe(rawline);
                int job_id = jobs_add(pids[0], cmd_dup, JOB_STOPPED);
                printf("\n[%d] Stopped %s\n", job_id, rawline);
                fflush(stdout);
                free(cmd_dup);
                stopped = 1;
                break;
            }
        }
        
        if (!stopped) {
            while(waitpid(-1, &status, WNOHANG) > 0) {
                // Clean up any remaining child processes
            }
        }
        
        child_pid_foreground = 0;
    }
    return 0;
}

                                //############## LLM Generated Code Begins ##############



// Fixed semicolon parsing to handle each command separately
static int execute_single_line(token_t *tokens, const char *rawline) {
    if (!tokens || tokens->type == TOKEN_END) return 0;
    
    // Check if background
    int background = 0;
    token_t *end = tokens;
    while(end && end->type != TOKEN_END && end->type != TOKEN_SEMI) {
        end = end->next;
    }
    // Look backwards from end for & token
    token_t *t = tokens;
    while(t && t->next != end) {
        if(t->type == TOKEN_AMP) {
            background = 1;
            break;
        }
        t = t->next;
    }
    
    // Handle pure builtin (no pipes)
    if (is_pure_builtin(tokens)) {
        int result = run_builtin(tokens, rawline, 1);
        return result;
    }
    
    // Find command segments between pipes
    token_t *segs[128]; 
    int nseg = 1;
    token_t *current = tokens;
    
    // Find end of this command sequence (before ; or END)
    while(end && end->type != TOKEN_END && end->type != TOKEN_SEMI) {
        end = end->next;
    }
    
    // Count pipes to determine number of segments
    segs[0] = current;
    for(token_t *p = current; p && p != end; p = p->next) {
        if(p->type == TOKEN_PIPE) {
            if(!p->next || p->next == end) return -1; // Pipe at end is invalid
            segs[nseg++] = p->next;
        }
    }
    
    // Run external pipeline
    return run_external_pipeline(segs, nseg, background, rawline);
}


                                //############## LLM Generated Code ends ##############



int execute_line(token_t *tokens, const char *rawline){
    if (!tokens || tokens->type == TOKEN_END) {
        return 0;
    }
    
    token_t *current = tokens;
    
    while(current && current->type != TOKEN_END) {
        // Find the next semicolon or end
        token_t *seq_start = current;
        
        // Create a command string for just this sequence
        char cmd_buffer[4096] = {0};
        token_t *t = seq_start;
        int first_token = 1;
        
        while(t && t->type != TOKEN_END && t->type != TOKEN_SEMI) {
            if (t->type == TOKEN_NAME) {
                if (!first_token) strcat(cmd_buffer, " ");
                strcat(cmd_buffer, t->text);
                first_token = 0;
            } else if (t->type == TOKEN_PIPE) {
                strcat(cmd_buffer, " | ");
                first_token = 1;
            } else if (t->type == TOKEN_AMP) {
                strcat(cmd_buffer, " &");
                break;
            } else if (t->type == TOKEN_REDIR_OUT) {
                strcat(cmd_buffer, " > ");
                first_token = 1;
            } else if (t->type == TOKEN_REDIR_APPEND) {
                strcat(cmd_buffer, " >> ");
                first_token = 1;
            } else if (t->type == TOKEN_REDIR_IN) {
                strcat(cmd_buffer, " < ");
                first_token = 1;
            }
            t = t->next;
        }
        
        // Execute this command sequence if it's non-empty
        if(seq_start && seq_start->type != TOKEN_SEMI && strlen(cmd_buffer) > 0) {
            execute_single_line(seq_start, cmd_buffer);
        }
        
        // Move to next sequence
        while(current && current->type != TOKEN_END && current->type != TOKEN_SEMI) {
            current = current->next;
        }
        if(current && current->type == TOKEN_SEMI) {
            current = current->next;
        } else {
            break;
        }
    }
    
    return 0;
}