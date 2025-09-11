#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>

typedef enum {JOB_RUNNING, JOB_STOPPED, JOB_DONE} job_state;

typedef struct job {
    int job_id;
    pid_t pid;
    char *cmdline;
    job_state state;
    struct job *next;
} job_t;

void jobs_init();
int jobs_add(pid_t pid, const char *cmdline, job_state st);
job_t *jobs_find_by_pid(pid_t pid);
job_t *jobs_find_by_jid(int jid);
void jobs_remove_done();
void jobs_list();
job_t *jobs_latest();

#endif
