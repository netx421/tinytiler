#include "util.h"
#include <unistd.h>
#include <stdlib.h>

void spawn(const char *cmd) {
    if (!cmd || !cmd[0]) return;
    if (fork() == 0) {
        setsid();
        execl("/bin/sh", "sh", "-lc", cmd, (char*)NULL);
        _exit(127);
    }
}
