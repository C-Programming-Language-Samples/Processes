//----------------------------------------------------------------------
// 25_clone.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "25_clone needs Linux: clone() is a Linux system "
                    "call.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE  // for clone() and gettid()
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

#define STACK_SIZE (256 * 1024)

// In the Linux kernel (v7.3):
//   kernel/fork.c:2907    SYSCALL_DEFINE5(clone): fork() with flags that
//   kernel/fork.c:2727    say what to share. kernel_clone() is the same
//                         for fork() (line 2862), which shares nothing,
//                         and for pthread_create(), which shares nearly
//                         everything.
//   kernel/fork.c:1591    copy_mm(): CLONE_VM shares the memory instead
//                         of copying it.
//   kernel/fork.c:1686    copy_files(): CLONE_FILES shares the table of
//                         descriptors.
//   kernel/fork.c:1703    copy_sighand(): CLONE_SIGHAND shares the
//                         signal handlers.
//   kernel/fork.c:2397    CLONE_THREAD: the new task gets the caller's
//                         tgid, so getpid() returns the same number in
//                         both. It is a thread of the same process.

static int counter = 0;
static atomic_int done;

//----------------------------------------------------------------------

// The function the new task runs: add 1 to counter, open a file, print
// what it sees, and end. arg is the task's name.
static int child(void *arg) {
    counter++;
    int fd = open("/dev/null", O_RDONLY);
    printf("  %s: PID %d, thread ID %d, counter %d, opened fd %d\n",
           (const char *) arg, (int) getpid(), (int) gettid(), counter, fd);
    fflush(stdout);
    atomic_store(&done, 1);
    return 0;
}

//----------------------------------------------------------------------

// Start child() with clone() and flags, wait until it is done, and
// print what the parent sees of its changes.
static void run(const char *title, int flags) {
    printf("%s\n", title);
    fflush(stdout);
    counter = 0;
    atomic_store(&done, 0);

    int next = dup(STDIN_FILENO);  // the number open() will return
    close(next);

    // The new task needs a stack of its own. The stack grows down, so
    // clone() gets its top. It is never freed: a thread can still be on
    // it for a moment after it says it is done.
    char *stack = malloc(STACK_SIZE);
    if (stack == NULL) die("malloc");
    pid_t tid = clone(child, stack + STACK_SIZE, flags, "child ");
    if (tid < 0) die("clone");

    if (flags & CLONE_THREAD) {
        // A thread cannot be waited for with waitpid().
        while (!atomic_load(&done)) usleep(1000);
    } else {
        waitpid(tid, NULL, 0);
    }
    printf("  parent: PID %d, thread ID %d, counter %d, fd %d is %s\n",
           (int) getpid(), (int) gettid(), counter, next,
           fcntl(next, F_GETFD) >= 0 ? "open" : "not open");
    close(next);
}

//----------------------------------------------------------------------

// Main function: Make new tasks with clone() and choose what they share
// with the parent. With no flags, as with fork(), the child changes its
// own copy of counter and its own table of descriptors. CLONE_VM shares
// the memory, so the parent sees counter change. CLONE_FILES shares the
// descriptors too, so the parent sees the file the child opened. With
// CLONE_THREAD and the rest of what pthread_create() uses, the child
// is a thread of the same process: the same PID, another thread ID.
int main(void) {
    run("clone(SIGCHLD), like fork():", SIGCHLD);
    run("clone(CLONE_VM | SIGCHLD):", CLONE_VM | SIGCHLD);
    run("clone(CLONE_VM | CLONE_FILES | SIGCHLD):",
        CLONE_VM | CLONE_FILES | SIGCHLD);
    run("clone(CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | "
        "CLONE_THREAD), a thread:",
        CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD);
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 25_clone 25_clone.c ../lib/proc.c -I../lib
// ./25_clone
// clone(SIGCHLD), like fork():
//   child : PID 16, thread ID 16, counter 1, opened fd 3
//   parent: PID 15, thread ID 15, counter 0, fd 3 is not open
// clone(CLONE_VM | SIGCHLD):
//   child : PID 17, thread ID 17, counter 1, opened fd 3
//   parent: PID 15, thread ID 15, counter 1, fd 3 is not open
// clone(CLONE_VM | CLONE_FILES | SIGCHLD):
//   child : PID 18, thread ID 18, counter 1, opened fd 3
//   parent: PID 15, thread ID 15, counter 1, fd 3 is open
// clone(CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD), a thread:
//   child : PID 15, thread ID 19, counter 1, opened fd 3
//   parent: PID 15, thread ID 15, counter 1, fd 3 is open
//
// SIGCHLD in the flags is the signal the parent gets when the child
// ends, which waitpid() needs. A thread sends none: it is part of the
// process, and the process ends only when its last thread does.
