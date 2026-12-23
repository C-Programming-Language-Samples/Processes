//----------------------------------------------------------------------
// 24_procstates.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "24_procstates needs Linux: it reads /proc.\n"
                    "See ../README.md to run it in Docker.\n");
    return 1;
}
#else

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   include/linux/sched.h:107  TASK_RUNNING: running, or ready to run.
//   include/linux/sched.h:108  TASK_INTERRUPTIBLE: sleeping until an
//                         event or a signal.
//   include/linux/sched.h:110  __TASK_STOPPED: stopped by SIGSTOP.
//   include/linux/sched.h:114  EXIT_ZOMBIE: ended, not yet waited for.
//   fs/proc/array.c:127   task_state_array[]: the letter and the word
//   fs/proc/array.c:143   for each state, which get_task_state() picks,
//   fs/proc/array.c:438   for the "State:" line of /proc/PID/status
//   fs/proc/array.c:466   and the third field of /proc/PID/stat.

//----------------------------------------------------------------------

// Print when, and the State and VmRSS lines of /proc/pid/status.
static void show(pid_t pid, const char *when) {
    char path[64];
    snprintf(path, sizeof path, "/proc/%d/status", (int) pid);
    printf("%-26s", when);
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        printf("%s: %s\n", path, strerror(errno));
        return;
    }
    char line[256], state[64] = "?", rss[64] = "(no memory)";
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        if (strncmp(line, "State:", 6) == 0) {
            snprintf(state, sizeof state, "%s", line + 7);
        } else if (strncmp(line, "VmRSS:", 6) == 0) {
            const char *value = line + 7 + strspn(line + 7, " \t");
            snprintf(rss, sizeof rss, "%s", value);
        }
    }
    fclose(f);
    printf("State: %-16s VmRSS: %s\n", state, rss);
}

// Return the time in seconds from a fixed point.
static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

//----------------------------------------------------------------------

// Main function: Watch a child process go through the states that the
// kernel keeps for it. It computes for half a second (R), then sleeps
// (S). The parent stops it with SIGSTOP (T), lets it go on with
// SIGCONT, and kills it. Until the parent waits for it, it is a zombie
// (Z) with no memory left. After waitpid(), /proc has no entry for it.
int main(void) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        double end = now() + 0.5;
        while (now() < end) {}  // compute
        for (;;) pause();       // sleep until a signal ends it
    }

    usleep(250000);
    show(pid, "computing:");
    usleep(500000);
    show(pid, "in pause():");
    kill(pid, SIGSTOP);
    usleep(100000);
    show(pid, "after SIGSTOP:");
    kill(pid, SIGCONT);
    usleep(100000);
    show(pid, "after SIGCONT:");
    kill(pid, SIGTERM);
    usleep(100000);
    show(pid, "after SIGTERM:");
    int status;
    waitpid(pid, &status, 0);
    show(pid, "after waitpid():");
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 24_procstates 24_procstates.c ../lib/proc.c -I../lib
// ./24_procstates
// computing:                State: R (running)      VmRSS: 732 kB
// in pause():               State: S (sleeping)     VmRSS: 796 kB
// after SIGSTOP:            State: T (stopped)      VmRSS: 796 kB
// after SIGCONT:            State: S (sleeping)     VmRSS: 796 kB
// after SIGTERM:            State: Z (zombie)       VmRSS: (no memory)
// after waitpid():          /proc/16/status: No such file or directory
//
// The zombie has no VmRSS line: its memory is gone, only its struct
// task_struct is left. ps shows the same letters in its STAT column.
