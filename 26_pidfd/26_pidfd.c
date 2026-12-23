//----------------------------------------------------------------------
// 26_pidfd.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "26_pidfd needs Linux: pidfd_open() is a Linux system "
                    "call.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/pidfd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/pid.c:697      SYSCALL_DEFINE2(pidfd_open): a descriptor for
//                         one process, a file of the pidfs file system.
//   fs/pidfs.c:873        Its name in /proc/self/fd: "anon_inode:[pidfd]".
//   fs/pidfs.c:306        pidfd_poll(): the descriptor becomes readable
//   fs/pidfs.c:324        when the process ends, so poll() and epoll can
//                         wait for it with other descriptors.
//   kernel/signal.c:4140  SYSCALL_DEFINE4(pidfd_send_signal): kill()
//                         through the descriptor.
//   kernel/exit.c:1781    waitid(P_PIDFD, fd, ...): wait for it.
//   kernel/fork.c:2079    clone3() with CLONE_PIDFD returns a pidfd for
//                         the new child at once.
// A process ID is a number that the kernel gives out again after the
// process is gone, so kill(pid) can hit a new process by mistake. A
// pidfd refers to one process and never to another.

//----------------------------------------------------------------------

// Start a child process that sleeps for seconds and exits with code.
// Return a pidfd for it.
static int startChild(int seconds, int code, pid_t *pid) {
    fflush(stdout);
    *pid = fork();
    if (*pid < 0) die("fork");
    if (*pid == 0) {
        sleep((unsigned) seconds);
        _exit(code);
    }
    int fd = pidfd_open(*pid, 0);
    if (fd < 0) die("pidfd_open");
    return fd;
}

// Wait for the process of pidfd fd and print how it ended.
static void waitFor(int fd) {
    siginfo_t info;
    memset(&info, 0, sizeof info);
    if (waitid(P_PIDFD, (id_t) fd, &info, WEXITED) < 0) die("waitid");
    if (info.si_code == CLD_EXITED) {
        printf("waitid(): process %d exited with status %d\n",
               (int) info.si_pid, info.si_status);
    } else {
        printf("waitid(): process %d was killed by signal %d (%s)\n",
               (int) info.si_pid, info.si_status, strsignal(info.si_status));
    }
}

//----------------------------------------------------------------------

// Main function: Refer to child processes with file descriptors. Open a
// pidfd for a child that sleeps for 1 second, and wait for it with
// poll(), first with a timeout, then until it ends. Then kill a second
// child through its pidfd. Last, signal a process that has been waited
// for: the pidfd still exists, but the call fails with ESRCH.
int main(void) {
    pid_t pid;
    int fd = startChild(1, 5, &pid);
    char path[64], name[64];
    snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
    ssize_t n = readlink(path, name, sizeof name - 1);
    name[n > 0 ? n : 0] = '\0';
    printf("pidfd_open(%d) = fd %d, %s\n", (int) pid, fd, name);

    struct pollfd p = { .fd = fd, .events = POLLIN };
    printf("poll() for 300 ms: %d, still running\n", poll(&p, 1, 300));
    int ready = poll(&p, 1, -1);
    printf("poll() with no timeout: %d, revents 0x%x: it ended\n",
           ready, (unsigned) p.revents);
    waitFor(fd);

    pid_t pid2;
    int fd2 = startChild(60, 0, &pid2);
    if (pidfd_send_signal(fd2, SIGTERM, NULL, 0) < 0) {
        die("pidfd_send_signal");
    }
    printf("pidfd_send_signal(fd %d, SIGTERM)\n", fd2);
    waitFor(fd2);

    if (pidfd_send_signal(fd, SIGTERM, NULL, 0) < 0) {
        printf("pidfd_send_signal() to process %d after waitid(): %s\n",
               (int) pid, strerror(errno));
    }
    close(fd);
    close(fd2);
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 26_pidfd 26_pidfd.c ../lib/proc.c -I../lib
// ./26_pidfd
// pidfd_open(16) = fd 3, anon_inode:[pidfd]
// poll() for 300 ms: 0, still running
// poll() with no timeout: 1, revents 0x1: it ended
// waitid(): process 16 exited with status 5
// pidfd_send_signal(fd 4, SIGTERM)
// waitid(): process 17 was killed by signal 15 (Terminated)
// pidfd_send_signal() to process 16 after waitid(): No such process
//
// revents 0x1 is POLLIN. pidfd_open(), pidfd_send_signal() and
// P_PIDFD need glibc 2.36 or later.
