//----------------------------------------------------------------------
// proc.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

//----------------------------------------------------------------------

void die(const char *msg) {
    perror(msg);
    exit(EXIT_FAILURE);
}

//----------------------------------------------------------------------

void printStatus(const char *msg, int status) {
    printf("%s: status 0x%04x, ", msg, (unsigned) status);
    if (WIFEXITED(status)) {
        printf("exited with status %d\n", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        printf("killed by signal %d (%s)%s\n", sig, strsignal(sig),
               WCOREDUMP(status) ? ", core dumped" : "");
    } else if (WIFSTOPPED(status)) {
        int sig = WSTOPSIG(status);
        printf("stopped by signal %d (%s)\n", sig, strsignal(sig));
    } else if (WIFCONTINUED(status)) {
        printf("continued\n");
    } else {
        printf("unknown\n");
    }
}

//----------------------------------------------------------------------

void showProcess(pid_t pid) {
    char arg[32];
    snprintf(arg, sizeof arg, "%d", (int) pid);

    // Empty the stdout buffer, or the child gets a copy of it.
    fflush(stdout);
    pid_t ps = fork();
    if (ps < 0) die("fork");
    if (ps == 0) {
        // "pid=" asks for the column without a heading.
        execlp("ps", "ps", "-o", "pid=", "-o", "ppid=", "-o", "pgid=",
               "-o", "stat=", "-o", "comm=", "-p", arg, (char *) NULL);
        die("exec ps");
    }
    int status;
    if (waitpid(ps, &status, 0) < 0) die("waitpid");
    // ps exits with status 1 when no process has this ID.
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        printf("  (no process %d)\n", (int) pid);
    }
}
