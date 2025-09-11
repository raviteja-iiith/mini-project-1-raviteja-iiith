#define _GNU_SOURCE
#include "history.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <pwd.h>

#define MAX_HISTORY 15

static char *hist[MAX_HISTORY];
static int hist_count = 0;
static char *histfile = NULL;

static char *get_histfile(){
    if(histfile) return histfile;
    struct passwd *pw = getpwuid(getuid());
    const char *home = pw ? pw->pw_dir : getenv("HOME");
    if(!home) home = ".";
    histfile = join_paths(home, ".simple_shell_history");
    return histfile;
}

void history_init(){
    for(int i=0;i<MAX_HISTORY;i++){ if(hist[i]){ free(hist[i]); hist[i]=NULL; } }
    hist_count = 0;
    // load from file
    FILE *f = fopen(get_histfile(), "r");
    if(!f) return;
    char *line = NULL;
    size_t sz = 0;
    while(getline(&line, &sz, f)!=-1){
        trim_trailing_newline(line);
        if(hist_count==0 || strcmp(hist[ (hist_count-1)%MAX_HISTORY ], line) != 0){
            if(hist_count < MAX_HISTORY) hist[hist_count++] = strdup_safe(line);
            else {
                // shift left
                free(hist[0]);
                for(int i=1;i<MAX_HISTORY;i++) hist[i-1] = hist[i];
                hist[MAX_HISTORY-1] = strdup_safe(line);
            }
        }
    }
    free(line);
    fclose(f);
}

static void write_history_file(){
    FILE *f = fopen(get_histfile(), "w");
    if(!f) return;
    // Write existing entries in stored array order
    int written = 0;
    for(int i=0;i<MAX_HISTORY;i++){
        if(hist[i]){ fprintf(f, "%s\n", hist[i]); written++; }
    }
    fclose(f);
    (void)written;
}

void history_store(const char *cmdline){
    if(!cmdline) return;
    // do not store if name of first atomic is "log"
    // naive check: if starts with "log" token
    const char *p = cmdline;
    while(*p==' '||*p=='\t') p++;
    if(strncmp(p, "log", 3)==0 && (p[3]==' '||p[3]=='\0')) return;
    // avoid duplicates with last
    if(hist_count>0){
        int last_idx = (hist_count-1) % MAX_HISTORY;
        if(hist[last_idx] && strcmp(hist[last_idx], cmdline)==0) return;
    }
    if(hist_count < MAX_HISTORY) hist[hist_count++] = strdup_safe(cmdline);
    else {
        free(hist[0]);
        for(int i=1;i<MAX_HISTORY;i++) { hist[i-1]=hist[i]; }
        hist[MAX_HISTORY-1] = strdup_safe(cmdline);
    }
    write_history_file();
}

void history_print(){
    // print oldest->newest
    for(int i=0;i<MAX_HISTORY;i++){
        if(hist[i]) printf("%s\n", hist[i]);
    }
}

void history_purge(){
    for(int i=0;i<MAX_HISTORY;i++){
        if(hist[i]){ free(hist[i]); hist[i]=NULL; }
    }
    hist_count = 0;
    // overwrite file
    FILE *f = fopen(get_histfile(), "w");
    if(f) fclose(f);
}

char *history_get_execute(int index_from_newest){
    // index 1 => newest
    int available = 0;
    for(int i=0;i<MAX_HISTORY;i++) if(hist[i]) available++;
    if(index_from_newest <=0 || index_from_newest > available) return NULL;
    // compute newest index
    int newest_idx = available - 1;
    int target = newest_idx - (index_from_newest - 1);
    // gather into array then pick
    char **tmp = malloc(sizeof(char*)*available);
    int j=0;
    for(int i=0;i<MAX_HISTORY;i++) if(hist[i]) tmp[j++]=hist[i];
    char *res = strdup_safe(tmp[target]);
    free(tmp);
    return res;
}