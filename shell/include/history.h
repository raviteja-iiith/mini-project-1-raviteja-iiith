#ifndef HISTORY_H
#define HISTORY_H

void history_init();
void history_store(const char *cmdline);
void history_print();
void history_purge();
char *history_get_execute(int index_from_newest); // 1-indexed newest->oldest returns strdup'ed string or NULL

#endif
