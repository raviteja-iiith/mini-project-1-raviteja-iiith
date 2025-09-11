#define _GNU_SOURCE
#include "jobs.h"
#include "utils.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static job_t *head = NULL;
static int next_jid = 1;

void jobs_init(){ head = NULL; next_jid = 1; }

int jobs_add(pid_t pid, const char *cmdline, job_state st){
    job_t *j = calloc(1, sizeof(job_t));
    j->job_id = next_jid++;
    j->pid = pid;
    j->cmdline = strdup_safe(cmdline);
    j->state = st;
    j->next = head;
    head = j;
    return j->job_id;
}

job_t *jobs_find_by_pid(pid_t pid){
    job_t *c = head;
    while(c){ if(c->pid==pid) return c; c = c->next; }
    return NULL;
}

job_t *jobs_find_by_jid(int jid){
    job_t *c = head;
    while(c){ if(c->job_id==jid) return c; c = c->next; }
    return NULL;
}

void jobs_remove_done(){
    job_t **pc = &head;
    while(*pc){
        job_t *j = *pc;
        if(j->state == JOB_DONE){
            *pc = j->next;
            free(j->cmdline);
            free(j);
        } else pc = &((*pc)->next);
    }
}

// Moved cmp outside jobs_list for standard C
static int cmp(const void *a, const void *b){
    job_t *A = *(job_t**)a;
    job_t *B = *(job_t**)b;
    return strcmp(A->cmdline, B->cmdline);
}

void jobs_list(){
    // print [pid] : command_name - State lexicographically by command name
    // simple approach: copy pointers to array, sort by cmdline
    int n=0;
    for(job_t *c=head;c;c=c->next) n++;
    if(n==0) return;
    job_t **arr = malloc(sizeof(job_t*)*n);
    int i=0;
    for(job_t *c=head;c;c=c->next) arr[i++]=c;
    // simple qsort
    qsort(arr, n, sizeof(job_t*), cmp);
    for(i=0;i<n;i++){
        job_t *j = arr[i];
        const char *st = (j->state==JOB_RUNNING)?"Running":(j->state==JOB_STOPPED)?"Stopped":"Done";
        printf("[%d] : %s - %s\n", j->pid, j->cmdline, st);
    }
    free(arr);
}

job_t *jobs_latest(){
    return head;
}