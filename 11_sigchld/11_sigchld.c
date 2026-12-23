//----------------------------------------------------------------------
// 11_sigchld.c
//----------------------------------------------------------------------

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

#define CHILDREN 5

// In the Linux kernel (v7.3):
//   kernel/exit.c:765     exit_notify() calls
//   kernel/signal.c:2241  do_notify_parent(), which sends SIGCHLD to the
//                         parent of a process that ends.
//   kernel/signal.c:1041  legacy_queue(): a signal below SIGRTMIN that is
//   kernel/signal.c:1086  already pending is not queued again, so five
//                         children can end with one SIGCHLD.
//   kernel/signal.c:2306  If the parent ignores SIGCHLD (SIG_IGN) or set
//   kernel/signal.c:2323  SA_NOCLDWAIT, the child is "autoreaped": it is
//                         freed at once and never becomes a zombie.

static volatile sig_atomic_t calls = 0;   // times the handler ran
static volatile sig_atomic_t reaped = 0;  // children it waited for
static pid_t reapedPid[CHILDREN];
static int reapedStatus[CHILDREN];

//----------------------------------------------------------------------

// Handle SIGCHLD: wait for every child that has ended, without
// blocking. One signal can stand for several children, so one call to
// waitpid() is not enough. printf() is not safe in a handler: save the
// results and print them in main().
static void onChild(int sig) {
    (void) sig;
    int saved = errno;  // waitpid() can change errno
    calls++;
    pid_t pid;
    int status;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        if (reaped < CHILDREN) {
            reapedPid[reaped] = pid;
            reapedStatus[reaped] = status;
        }
        reaped++;
    }
    errno = saved;
}

//----------------------------------------------------------------------

// Main function: Wait for children without stopping in wait(). The
// kernel sends SIGCHLD to a parent when a child ends, and a handler
// waits for it there. Five children end while SIGCHLD is blocked; the
// handler then runs fewer than five times but finds all five. Last,
// with SIGCHLD set to SIG_IGN, children that end are freed at once and
// leave no zombies, and no exit status, behind.
int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = onChild;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;  // restart system calls the signal breaks
    if (sigaction(SIGCHLD, &sa, NULL) < 0) die("sigaction");

    // Block SIGCHLD while the children start, so that it cannot come
    // between the test "reaped < CHILDREN" and sigsuspend() below.
    sigset_t block, old;
    sigemptyset(&block);
    sigaddset(&block, SIGCHLD);
    sigprocmask(SIG_BLOCK, &block, &old);

    fflush(stdout);
    for (int i = 1; i <= CHILDREN; i++) {
        pid_t pid = fork();
        if (pid < 0) die("fork");
        if (pid == 0) _exit(i);
    }
    usleep(200000);  // all children have ended; SIGCHLD is pending

    // Unblock SIGCHLD and sleep, in one step, until a signal comes.
    while (reaped < CHILDREN) sigsuspend(&old);
    sigprocmask(SIG_SETMASK, &old, NULL);

    printf("children: %d, calls of the handler: %d, children reaped: %d\n",
           CHILDREN, (int) calls, (int) reaped);
    for (int i = 0; i < CHILDREN; i++) {
        char name[32];
        snprintf(name, sizeof name, "  child %d", (int) reapedPid[i]);
        printStatus(name, reapedStatus[i]);
    }

    // SIG_IGN: the kernel frees each child as it ends.
    signal(SIGCHLD, SIG_IGN);
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) _exit(9);
    sleep(1);
    // Back to the default, or showProcess() could not wait for ps.
    signal(SIGCHLD, SIG_DFL);
    printf("SIGCHLD ignored, child %d ended 1 second ago:\n", (int) pid);
    showProcess(pid);
    int status;
    if (waitpid(pid, &status, 0) < 0) {
        printf("waitpid(): %s\n", strerror(errno));
    }
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 11_sigchld 11_sigchld.c ../lib/proc.c -I../lib
// ./11_sigchld
// children: 5, calls of the handler: 1, children reaped: 5
//   child 26703: status 0x0500, exited with status 5
//   child 26702: status 0x0400, exited with status 4
//   child 26701: status 0x0300, exited with status 3
//   child 26700: status 0x0200, exited with status 2
//   child 26699: status 0x0100, exited with status 1
// SIGCHLD ignored, child 26704 ended 1 second ago:
//   (no process 26704)
// waitpid(): No child processes
//
// macOS reaps the children from the last one started, Linux from the
// first one.
