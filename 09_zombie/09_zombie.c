//----------------------------------------------------------------------
// 09_zombie.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/exit.c:974     do_exit() frees the memory and
//   kernel/exit.c:981     closes the files of a process that ends, but
//   kernel/exit.c:760     exit_notify() keeps its struct task_struct, in
//                         state EXIT_ZOMBIE: the process ID, the exit
//                         status and the CPU times stay for the parent.
//   fs/proc/array.c:136   "Z (zombie)": what ps and /proc show.
//   kernel/exit.c:1184    wait_task_zombie(): when the parent waits, it
//   kernel/exit.c:1291    calls release_task(), which frees the rest and
//   kernel/exit.c:248     the process ID.

//----------------------------------------------------------------------

// Main function: Make a zombie. The child exits at once, but the
// parent does not wait for it, so the child stays in the process table
// as a zombie: "Z" in the STAT column of ps. Only waitpid() removes
// it. A program that starts many children and never waits fills the
// process table with zombies until fork() fails.
int main(void) {
    printf("columns: PID, parent, group, state, name\n");
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        exit(7);
    }

    sleep(1);  // the child has exited by now
    printf("child exited, parent has not waited:\n");
    showProcess(pid);

    int status;
    if (waitpid(pid, &status, 0) < 0) die("waitpid");
    printStatus("waitpid()", status);
    printf("after waitpid():\n");
    showProcess(pid);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 09_zombie 09_zombie.c ../lib/proc.c -I../lib
// ./09_zombie
// columns: PID, parent, group, state, name
// child exited, parent has not waited:
// 26612 26611 26611 Z+   <defunct>
// waitpid(): status 0x0700, exited with status 7
// after waitpid():
//   (no process 26612)
//
// On Linux, ps shows the zombie as "Z    09_zombie".
