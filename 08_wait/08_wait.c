//----------------------------------------------------------------------
// 08_wait.c
//----------------------------------------------------------------------

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/exit.c:1916    SYSCALL_DEFINE4(wait4): waitpid() and wait()
//   kernel/exit.c:1857    end here. kernel_wait4() ->
//   kernel/exit.c:1721    do_wait(): looks at the caller's children and
//                         sleeps until one of them has news.
//   kernel/exit.c:1184    wait_task_zombie(): for a child that ended, it
//   kernel/exit.c:1274    reads the status: the exit status << 8 (see
//                         07_exit), or the signal that killed it, then
//   kernel/exit.c:1291    release_task() frees what was left of it.
//   kernel/exit.c:1340    wait_task_stopped(): with WUNTRACED, a stopped
//                         child is news too: status (signal << 8) | 0x7f.

//----------------------------------------------------------------------

// Start a child process that sleeps for ms milliseconds and then exits
// with status code. Return its process ID.
static pid_t startChild(int ms, int code) {
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        usleep((useconds_t) ms * 1000);
        _exit(code);
    }
    return pid;
}

//----------------------------------------------------------------------

// Fork a child that runs f, wait for it and print its status.
static void runAndWait(const char *name, void (*f)(void)) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        f();
        _exit(0);
    }
    int status;
    if (waitpid(pid, &status, 0) < 0) die("waitpid");
    printStatus(name, status);
}

static void exit42(void)  { exit(42); }
static void callAbort(void) { abort(); }
static void badPointer(void) {
    volatile int *p = NULL;
    *p = 1;  // no memory at address 0: the kernel sends SIGSEGV
}

//----------------------------------------------------------------------

// Main function: Wait for child processes and decode the status that
// the kernel reports for each. First, wait() returns the children in
// the order in which they end, not the order in which they started.
// Then waitpid() waits for one given child that exits, is killed by a
// signal, or is stopped and continued.
int main(void) {
    pid_t a = startChild(300, 1);
    pid_t b = startChild(100, 2);
    pid_t c = startChild(200, 3);
    printf("started a = %d (300 ms), b = %d (100 ms), c = %d (200 ms)\n",
           (int) a, (int) b, (int) c);
    int status;
    pid_t pid;
    while ((pid = wait(&status)) > 0) {
        const char *name = pid == a ? "wait(): a" : pid == b ? "wait(): b"
                                                            : "wait(): c";
        printStatus(name, status);
    }
    printf("wait() with no children left: %s\n", strerror(errno));

    runAndWait("exit(42)", exit42);
    runAndWait("abort()", callAbort);
    runAndWait("write to address 0", badPointer);

    // A child that waits for a signal. The parent stops it, lets it go
    // on, and kills it, and waitpid() reports each step.
    fflush(stdout);
    pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        for (;;) pause();
    }
    kill(pid, SIGSTOP);
    waitpid(pid, &status, WUNTRACED);
    printStatus("SIGSTOP", status);
    kill(pid, SIGCONT);
    waitpid(pid, &status, WCONTINUED);
    printStatus("SIGCONT", status);
    kill(pid, SIGTERM);
    waitpid(pid, &status, 0);
    printStatus("SIGTERM", status);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 08_wait 08_wait.c ../lib/proc.c -I../lib
// ./08_wait
// started a = 26475 (300 ms), b = 26476 (100 ms), c = 26477 (200 ms)
// wait(): b: status 0x0200, exited with status 2
// wait(): c: status 0x0300, exited with status 3
// wait(): a: status 0x0100, exited with status 1
// wait() with no children left: No child processes
// exit(42): status 0x2a00, exited with status 42
// abort(): status 0x0006, killed by signal 6 (Abort trap: 6)
// write to address 0: status 0x000b, killed by signal 11 (Segmentation fault: 11)
// SIGSTOP: status 0x117f, stopped by signal 17 (Suspended (signal): 17)
// SIGCONT: status 0x137f, continued
// SIGTERM: status 0x000f, killed by signal 15 (Terminated: 15)
//
// This is on macOS. Signal numbers and names differ between systems:
// on Linux, SIGSTOP is 19 and the stop status is 0x137f, and a
// continued child has status 0xffff.
