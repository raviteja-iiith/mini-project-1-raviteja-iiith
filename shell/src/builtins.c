#define _GNU_SOURCE
#include "builtins.h"
#include "utils.h"
#include "jobs.h"
#include "history.h"
#include "prompt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>

extern char *get_home_dir();
static char *prev_pwd = NULL;
volatile sig_atomic_t child_pid_foreground = 0;
void update_prompt(void);

// Signal handlers
static void sigint_handler(int sig) {
    (void)sig;
    if (child_pid_foreground > 0) {
        kill(-child_pid_foreground, SIGINT);
    }
}

static void sigtstp_handler(int sig) {
    (void)sig;
    if (child_pid_foreground > 0) {
        kill(-child_pid_foreground, SIGTSTP);
        job_t *j = jobs_find_by_pid(child_pid_foreground);
        if (j) {
            j->state = JOB_STOPPED;
            printf("\n[%d] Stopped %s\n", j->job_id, j->cmdline);
            fflush(stdout);
        }
    }
}

int handle_signals_init() {
    struct sigaction sa_int, sa_tstp;
    
    // Handle SIGINT
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa_int, NULL);
    
    // Handle SIGTSTP  
    sa_tstp.sa_handler = sigtstp_handler;
    sigemptyset(&sa_tstp.sa_mask);
    sa_tstp.sa_flags = SA_RESTART;
    sigaction(SIGTSTP, &sa_tstp, NULL);
    
    // Ignore SIGPIPE to prevent crashes on broken pipes
    signal(SIGPIPE, SIG_IGN);
    
    return 0;
}

static int builtin_echo(token_t *tokens) {
    int stdout_backup = dup(STDOUT_FILENO);
    
    // Handle redirections first
    for (token_t *t = tokens->next; t && t->type != TOKEN_END && t->type != TOKEN_PIPE; t = t->next) {
        if (t->type == TOKEN_REDIR_OUT) {
            if (!t->next || t->next->type != TOKEN_NAME) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            int fd = open(t->next->text, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            dup2(fd, STDOUT_FILENO);
            close(fd);
        } else if (t->type == TOKEN_REDIR_APPEND) {
            if (!t->next || t->next->type != TOKEN_NAME) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            int fd = open(t->next->text, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (fd < 0) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            dup2(fd, STDOUT_FILENO);
            close(fd);
        }
    }
    
    // Print arguments, excluding quotes - stop at pipes and other operators
    int first = 1;
    for (token_t *t = tokens->next; t && t->type != TOKEN_END && t->type != TOKEN_PIPE && t->type != TOKEN_SEMI && t->type != TOKEN_AMP; t = t->next) {
        if (t->type == TOKEN_NAME) {
            char *text = t->text;
            // Remove quotes if present
            if ((text[0] == '"' && text[strlen(text)-1] == '"') ||
                (text[0] == '\'' && text[strlen(text)-1] == '\'')) {
                if (strlen(text) > 2) {
                    if (!first) printf(" ");
                    // Print without quotes
                    printf("%.*s", (int)(strlen(text)-2), text+1);
                    first = 0;
                }
                // Empty string case - print nothing but still count as argument
            } else {
                if (!first) printf(" ");
                printf("%s", text);
                first = 0;
            }
        } else if (t->type == TOKEN_REDIR_OUT || t->type == TOKEN_REDIR_APPEND || t->type == TOKEN_REDIR_IN) {
            if (t->next && t->next->type == TOKEN_NAME) {
                t = t->next;
            }
        }
    }
    printf("\n");
    
    dup2(stdout_backup, STDOUT_FILENO);
    close(stdout_backup);
    return 0;
}

static int builtin_hop(token_t *tokens) {
    int changed = 0;
    char *original_pwd = getcwd(NULL, 0);

    if (!tokens->next || tokens->next->type == TOKEN_END) {
        char *home = get_home_dir();
        if (chdir(home) != 0) {
            printf("No such directory!\n");
            free(original_pwd);
            return -1;
        }
        if (original_pwd) {
            if (prev_pwd) free(prev_pwd);
            prev_pwd = original_pwd;
        }
        changed = 1;
    } else {
        for (token_t *t = tokens->next; t && t->type != TOKEN_END; t = t->next) {
            if (t->type == TOKEN_NAME) {
                char *target = t->text;
                if (strcmp(target, "~") == 0) {
                    target = get_home_dir();
                } else if (strcmp(target, ".") == 0) {
                    continue;
                } else if (strcmp(target, "..") == 0) {
                    target = "..";
                } else if (strcmp(target, "-") == 0) {
                    if (!prev_pwd) {
                        // Stay in current directory - don't change
                        continue;
                    }
                    target = prev_pwd;
                }
                char *current_pwd = getcwd(NULL, 0);
                if (chdir(target) != 0) {
                    printf("No such directory!\n");
                    free(current_pwd);
                    free(original_pwd);
                    return -1;
                }
                if (current_pwd) {
                    if (prev_pwd) free(prev_pwd);
                    prev_pwd = current_pwd;
                }
                changed = 1;
            }
        }
        free(original_pwd);
    }
    if (changed) update_prompt();
    return 0;
}

static int compare_strings(const void *a, const void *b) {
    return strcmp(*(const char**)a, *(const char**)b);
}

static int builtin_reveal(token_t *tokens) {
    int show_hidden = 0;
    int long_format = 0;
    char *target_dir = ".";
    int arg_count = 0;
    int stdout_backup = dup(STDOUT_FILENO);
    
    for (token_t *t = tokens->next; t && t->type != TOKEN_END; t = t->next) {
        if (t->type == TOKEN_NAME) {
            if (t->text[0] == '-') {
                for (int i = 1; t->text[i]; i++) {
                    if (t->text[i] == 'a') show_hidden = 1;
                    else if (t->text[i] == 'l') long_format = 1;
                }
            } else {
                arg_count++;
                if (arg_count > 1) {
                    printf("reveal: Invalid Syntax!\n");
                    dup2(stdout_backup, STDOUT_FILENO);
                    close(stdout_backup);
                    return -1;
                }
                if (strcmp(t->text, "~") == 0) {
                    target_dir = get_home_dir();
                } else if (strcmp(t->text, "-") == 0) {
                    if (!prev_pwd) {
                        printf("No such directory!\n");
                        dup2(stdout_backup, STDOUT_FILENO);
                        close(stdout_backup);
                        return -1;
                    }
                    target_dir = prev_pwd;
                } else {
                    target_dir = t->text;
                }
            }
        } else if (t->type == TOKEN_REDIR_OUT) {
            if (!t->next || t->next->type != TOKEN_NAME) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            int fd = open(t->next->text, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            dup2(fd, STDOUT_FILENO);
            close(fd);
            t = t->next;
        } else if (t->type == TOKEN_REDIR_APPEND) {
            if (!t->next || t->next->type != TOKEN_NAME) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            int fd = open(t->next->text, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (fd < 0) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            dup2(fd, STDOUT_FILENO);
            close(fd);
            t = t->next;
        }
    }
    
    DIR *dir = opendir(target_dir);
    if (!dir) {
        printf("No such directory!\n");
        dup2(stdout_backup, STDOUT_FILENO);
        close(stdout_backup);
        return -1;
    }
    
    char **entries = NULL;
    int count = 0, capacity = 16;
    entries = malloc(capacity * sizeof(char*));
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (!show_hidden && entry->d_name[0] == '.') continue;
        if (count >= capacity) {
            capacity *= 2;
            entries = realloc(entries, capacity * sizeof(char*));
        }
        entries[count++] = strdup_safe(entry->d_name);
    }
    closedir(dir);
    
    qsort(entries, count, sizeof(char*), compare_strings);
    
    if (long_format) {
        for (int i = 0; i < count; i++) {
            printf("%s\n", entries[i]);
        }
    } else {
        for (int i = 0; i < count; i++) {
            if (i > 0) printf(" ");
            printf("%s", entries[i]);
        }
        if (count > 0) printf("\n");
    }
    
    for (int i = 0; i < count; i++) free(entries[i]);
    free(entries);
    dup2(stdout_backup, STDOUT_FILENO);
    close(stdout_backup);
    return 0;
}

static int builtin_log(token_t *tokens) {
    int stdout_backup = dup(STDOUT_FILENO);
    // Handle output redirection if present
    for (token_t *t = tokens->next; t && t->type != TOKEN_END; t = t->next) {
        if (t->type == TOKEN_REDIR_OUT) {
            if (!t->next || t->next->type != TOKEN_NAME) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            int fd = open(t->next->text, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) {
                fprintf(stderr, "Unable to create file for writing\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            dup2(fd, STDOUT_FILENO);
            close(fd);
            t = t->next;
        }
    }

    if (!tokens->next || tokens->next->type == TOKEN_END) {
        history_print();
    } else if (tokens->next->type == TOKEN_NAME) {
        if (strcmp(tokens->next->text, "purge") == 0) {
            history_purge();
        } else if (strcmp(tokens->next->text, "execute") == 0) {
            if (!tokens->next->next || tokens->next->next->type != TOKEN_NAME) {
                printf("Invalid arguments for log execute!\n");
                dup2(stdout_backup, STDOUT_FILENO);
                close(stdout_backup);
                return -1;
            }
            int index = atoi(tokens->next->next->text);
            char *cmd = history_get_execute(index);
            if (cmd) {
                printf("%s\n", cmd); // Only print, do NOT execute!
                free(cmd);
            } else {
                printf("Invalid history index!\n");
            }
            dup2(stdout_backup, STDOUT_FILENO);
            close(stdout_backup);
            return 0;
        }
    }
    dup2(stdout_backup, STDOUT_FILENO);
    close(stdout_backup);
    return 0;
}
                                //############## LLM Generated Code Begins ##############


    static int builtin_activities(token_t *tokens) {
        int stdout_backup = dup(STDOUT_FILENO);
        for (token_t *t = tokens->next; t && t->type != TOKEN_END; t = t->next) {
            if (t->type == TOKEN_REDIR_OUT) {
                if (!t->next || t->next->type != TOKEN_NAME) {
                    fprintf(stderr, "Unable to create file for writing\n");
                    dup2(stdout_backup, STDOUT_FILENO);
                    close(stdout_backup);
                    return -1;
                }
                int fd = open(t->next->text, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) {
                    fprintf(stderr, "Unable to create file for writing\n");
                    dup2(stdout_backup, STDOUT_FILENO);
                    close(stdout_backup);
                    return -1;
                }
                dup2(fd, STDOUT_FILENO);
                close(fd);
                t = t->next;
            }
        }
        jobs_list();
        dup2(stdout_backup, STDOUT_FILENO);
        close(stdout_backup);
        return 0;
    }
                                //############## LLM Generated Code ends ##############


                                //############## LLM Generated Code Begins ##############


static int builtin_ping(token_t *tokens) {
    if (!tokens->next || !tokens->next->next || 
        tokens->next->type != TOKEN_NAME || tokens->next->next->type != TOKEN_NAME) {
        printf("Invalid syntax!\n");
        return -1;
    }
    pid_t pid = atoi(tokens->next->text);
    int signal_num = atoi(tokens->next->next->text);
    if (pid <= 0 || signal_num < 0) {
        printf("Invalid syntax!\n");
        return -1;
    }
    int actual_signal = signal_num % 32;
    if (kill(pid, actual_signal) == 0) {
        printf("Sent signal %d to process with pid %d\n", signal_num, pid);
    } else {
        printf("No such process found\n");
    }
    return 0;
}

                                //############## LLM Generated Code ends ##############


static int builtin_fg(token_t *tokens) {
    job_t *job = NULL;
    if (!tokens->next || tokens->next->type == TOKEN_END) {
        job = jobs_latest();
    } else if (tokens->next->type == TOKEN_NAME) {
        int jid = atoi(tokens->next->text);
        job = jobs_find_by_jid(jid);
    }
    if (!job) {
        printf("No such job\n");
        return -1;
    }
    printf("%s\n", job->cmdline);
    if (job->state == JOB_STOPPED) {
        kill(-job->pid, SIGCONT);
    }
    child_pid_foreground = job->pid;
    int status;
    waitpid(job->pid, &status, WUNTRACED);
    child_pid_foreground = 0;
    if (WIFSTOPPED(status)) {
        job->state = JOB_STOPPED;
    } else {
        job->state = JOB_DONE;
    }
    return 0;
}

static int builtin_bg(token_t *tokens) {
    job_t *job = NULL;
    if (!tokens->next || tokens->next->type == TOKEN_END) {
        job = jobs_latest();
    } else if (tokens->next->type == TOKEN_NAME) {
        int jid = atoi(tokens->next->text);
        job = jobs_find_by_jid(jid);
    }
    if (!job) {
        printf("No such job\n");
        return -1;
    }
    if (job->state == JOB_RUNNING) {
        printf("Job already running\n");
        return 0;
    }
    kill(-job->pid, SIGCONT);
    job->state = JOB_RUNNING;
    printf("[%d] %s &\n", job->job_id, job->cmdline);
    return 0;
}

int run_builtin(token_t *tokens, const char *rawline, int background_allowed) {
    if (!tokens || tokens->type != TOKEN_NAME) return -1;
    const char *cmd = tokens->text;
    if (strcmp(cmd, "echo") == 0) {
        return builtin_echo(tokens);
    } else if (strcmp(cmd, "hop") == 0) {
        return builtin_hop(tokens);
    } else if (strcmp(cmd, "reveal") == 0) {
        return builtin_reveal(tokens);
    } else if (strcmp(cmd, "log") == 0) {
        return builtin_log(tokens);
    } else if (strcmp(cmd, "activities") == 0) {
        return builtin_activities(tokens);
    } else if (strcmp(cmd, "ping") == 0) {
        return builtin_ping(tokens);
    } else if (strcmp(cmd, "fg") == 0) {
        return builtin_fg(tokens);
    } else if (strcmp(cmd, "bg") == 0) {
        return builtin_bg(tokens);
    }
    return -1;
}