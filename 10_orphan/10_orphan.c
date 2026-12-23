//----------------------------------------------------------------------
// 10_orphan.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/exit.c:748     exit_notify() -> forget_original_parent()
//   kernel/exit.c:709     gives each child of the dying process a new
//   kernel/exit.c:647     parent, from find_new_reaper(): another thread
//                         of the same process, or the nearest ancestor
//   kernel/exit.c:656     that is a "child subreaper" (kernel/sys.c:2695,
//                         prctl(PR_SET_CHILD_SUBREAPER)), or else
//                         process 1 of the PID namespace.
//   kernel/exit.c:685     reparent_leader(): a child that is already a
//                         zombie is handed to the new parent to reap.
//   kernel/exit.c:407     kill_orphaned_pgrp(): stopped processes in a
//                         process group that is left with no parent in
//                         the session get SIGHUP and SIGCONT.

//----------------------------------------------------------------------

// Main function: Make an orphan. The parent exits while its child
// still runs. The kernel gives the child a new parent, usually process
// 1 (init on Linux, launchd on macOS), which waits for it when it ends,
// so an orphan does not stay a zombie. The shell waits only for the
// parent, so its prompt comes back before the child prints.
int main(void) {
    printf("columns: PID, parent, group, state, name\n");
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid > 0) {
        usleep(200000);  // let the child print its first line
        printf("parent %d: exits now\n", (int) getpid());
        exit(EXIT_SUCCESS);
    }

    printf("child %d: my parent is %d\n", (int) getpid(), (int) getppid());
    fflush(stdout);
    sleep(1);  // the parent has exited by now
    printf("child %d: my parent is %d\n", (int) getpid(), (int) getppid());
    showProcess(getpid());
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 10_orphan 10_orphan.c ../lib/proc.c -I../lib
// ./10_orphan
// columns: PID, parent, group, state, name
// child 26624: my parent is 26623
// parent 26623: exits now
// $
// child 26624: my parent is 1
// 26624     1 26623 S    ./10_orphan
//
// "$" is the shell's prompt: the shell is back before the child's last
// two lines. Process 1 is launchd on macOS and init or systemd on
// Linux. In a Docker container, process 1 is the container's first
// program, here bash.
