//----------------------------------------------------------------------
// 19_spawn.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

#define SIZE (512L * 1024 * 1024)
#define RUNS 200

// In the Linux kernel (v7.3):
// posix_spawn() is in the C library. glibc makes the child with clone()
// and the flags CLONE_VM | CLONE_VFORK:
//   kernel/fork.c:1591    copy_mm(): with CLONE_VM, the child uses the
//                         parent's memory as it is. No page tables are
//                         copied, however large the parent is.
//   kernel/fork.c:2818    With CLONE_VFORK, the parent sleeps in
//   kernel/fork.c:1445    wait_for_vfork_done() while the child, on the
//                         parent's memory, does the file actions and
//                         calls execve(). The new program gets memory of
//   kernel/fork.c:1508    its own, and complete_vfork_done() wakes the
//                         parent.
// macOS has posix_spawn() as a system call of its own.

extern char **environ;

//----------------------------------------------------------------------

// Return the time in milliseconds from a fixed point.
static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

static char *trueArgs[] = { "true", NULL };

// Run /usr/bin/true RUNS times with fork() and execv(); return the
// time per run in milliseconds.
static double timeFork(void) {
    double t = now();
    for (int i = 0; i < RUNS; i++) {
        pid_t pid = fork();
        if (pid < 0) die("fork");
        if (pid == 0) {
            execv("/usr/bin/true", trueArgs);
            _exit(127);
        }
        waitpid(pid, NULL, 0);
    }
    return (now() - t) / RUNS;
}

// Run /usr/bin/true RUNS times with posix_spawn(); return the time per
// run in milliseconds.
static double timeSpawn(void) {
    double t = now();
    for (int i = 0; i < RUNS; i++) {
        pid_t pid;
        int err = posix_spawn(&pid, "/usr/bin/true", NULL, NULL,
                              trueArgs, environ);
        if (err != 0) {
            fprintf(stderr, "posix_spawn: %s\n", strerror(err));
            exit(EXIT_FAILURE);
        }
        waitpid(pid, NULL, 0);
    }
    return (now() - t) / RUNS;
}

//----------------------------------------------------------------------

// Main function: Start a program with posix_spawn(), which does fork()
// and exec in one call. What the child would do between the two, such
// as redirecting its output, is given as a list of "file actions".
// Then compare the speed of fork() + execv() and posix_spawn() in a
// process that uses 512 MiB: fork() must copy the page tables for all
// of it, posix_spawn() does not.
int main(void) {
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "spawn.txt",
                                     O_WRONLY | O_CREAT | O_TRUNC, 0644);
    char *args[] = { "echo", "written", "by", "echo", NULL };
    pid_t pid;
    int err = posix_spawnp(&pid, "echo", &actions, NULL, args, environ);
    if (err != 0) {
        fprintf(stderr, "posix_spawnp: %s\n", strerror(err));
        return EXIT_FAILURE;
    }
    posix_spawn_file_actions_destroy(&actions);
    int status;
    waitpid(pid, &status, 0);
    printStatus("echo", status);

    FILE *f = fopen("spawn.txt", "r");
    if (f == NULL) die("spawn.txt");
    char line[128];
    if (fgets(line, sizeof line, f) != NULL) printf("spawn.txt: %s", line);
    fclose(f);

    for (int heavy = 0; heavy <= 1; heavy++) {
        char *mem = NULL;
        if (heavy) {
            mem = malloc(SIZE);
            if (mem == NULL) die("malloc");
            memset(mem, 1, SIZE);
        }
        printf("process with %3ld MiB more: fork() + execv() %6.3f ms, "
               "posix_spawn() %6.3f ms\n", heavy ? SIZE >> 20 : 0L,
               timeFork(), timeSpawn());
        free(mem);
    }
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 19_spawn 19_spawn.c ../lib/proc.c -I../lib
// ./19_spawn
// echo: status 0x0000, exited with status 0
// spawn.txt: written by echo
// process with   0 MiB more: fork() + execv()  1.081 ms, posix_spawn()  0.871 ms
// process with 512 MiB more: fork() + execv()  1.263 ms, posix_spawn()  0.971 ms
//
// On Linux:
// process with   0 MiB more: fork() + execv()  0.208 ms, posix_spawn()  0.203 ms
// process with 512 MiB more: fork() + execv()  0.343 ms, posix_spawn()  0.196 ms
//
// The times change from run to run. Here Linux keeps the 512 MiB in
// 2 MiB "transparent huge pages", so fork() copies only 256 page table
// entries for it. With 4 KiB pages (madvise() with MADV_NOHUGEPAGE on
// the memory), it copies 131072, and fork() + execv() takes 2.8 ms
// while posix_spawn() still takes 0.2 ms.
