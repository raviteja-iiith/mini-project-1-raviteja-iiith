#define _GNU_SOURCE
#include "prompt.h"
#include "utils.h"
#include <pwd.h>
#include <unistd.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *home_dir = NULL;
static char *current_display = NULL;

char *get_home_dir(){
    if(home_dir) return home_dir;
    struct passwd *pw = getpwuid(getuid());
    if(pw) home_dir = strdup_safe(pw->pw_dir);
    else {
        char *h = getenv("HOME");
        home_dir = h ? strdup_safe(h) : strdup_safe("/");
    }
    return home_dir;
}

void update_prompt(void) {
    // Free previous display
    if (current_display) {
        free(current_display);
        current_display = NULL;
    }
    
    char cwd[PATH_MAX];
    if(!getcwd(cwd, sizeof(cwd))) return;
    
    char *home = get_home_dir();
    if(strncmp(cwd, home, strlen(home))==0){
        if(strlen(cwd) == strlen(home)) {
            current_display = strdup_safe("~");
        } else {
            size_t len = strlen("~") + strlen(cwd + strlen(home)) + 1;
            current_display = malloc(len);
            snprintf(current_display, len, "~%s", cwd + strlen(home));
        }
    } else {
        current_display = strdup_safe(cwd);
    }
}

void show_prompt(){
    char host[256];
    if(gethostname(host, sizeof(host))!=0) strncpy(host, "unknown", sizeof(host));
    
    char *user = getenv("USER");
    if(!user){
        struct passwd *pw = getpwuid(getuid());
        user = pw ? pw->pw_name : "user";
    }
    
    // Always compute fresh prompt
    if (!current_display) {
        update_prompt();
    }
    
    char *display = current_display ? current_display : "?";
    printf("<%s@%s:%s> ", user, host, display);
    fflush(stdout);
}