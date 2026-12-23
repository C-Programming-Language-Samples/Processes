//----------------------------------------------------------------------
// 22_rlimit.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   include/linux/sched/signal.h:217  rlim[]: the limits, one soft and
//                         one hard value each, kept per process.
//   kernel/sys.c:1563     getrlimit() and
//   kernel/sys.c:1794     setrlimit() -> do_prlimit() (line 1500). Anyone
//                         can lower a limit; only root can raise a hard
//                         limit.
//   kernel/fork.c:1783    copy_signal(): a child gets a copy of the
//                         parent's limits, and execve() keeps them.
// Where the kernel checks them:
//   kernel/time/posix-cpu-timers.c:1049  RLIMIT_CPU, in seconds of CPU
//   kernel/time/posix-cpu-timers.c:1063  time: SIGXCPU at the soft limit,
//   kernel/time/posix-cpu-timers.c:1058  SIGKILL at the hard limit.
//   fs/file.c:621         RLIMIT_NOFILE: no descriptor number at or above
//                         it, so open() fails with EMFILE.
//   fs/read_write.c:1714  RLIMIT_FSIZE: a write() past it is cut short;
//   fs/read_write.c:1718  one that starts at it gets SIGXFSZ and EFBIG.
//   kernel/fork.c:2188    RLIMIT_NPROC: fork() fails with EAGAIN when the
//                         user has that many processes.

//----------------------------------------------------------------------

// Print the soft and the hard limit of resource.
static void showLimit(const char *name, int resource) {
    struct rlimit rl;
    if (getrlimit(resource, &rl) < 0) die("getrlimit");
    printf("  %-14s", name);
    if (rl.rlim_cur == RLIM_INFINITY) printf(" soft unlimited");
    else printf(" soft %-9llu", (unsigned long long) rl.rlim_cur);
    if (rl.rlim_max == RLIM_INFINITY) printf("  hard unlimited\n");
    else printf("  hard %llu\n", (unsigned long long) rl.rlim_max);
}

// Set the soft and the hard limit of resource.
static void setLimit(int resource, rlim_t soft, rlim_t hard) {
    struct rlimit rl = { soft, hard };
    if (setrlimit(resource, &rl) < 0) die("setrlimit");
}

//----------------------------------------------------------------------

// Set the CPU time limits to 1 and 2 seconds, then compute forever.
static void cpuLimit(void) {
    setLimit(RLIMIT_CPU, 1, 2);
    for (volatile unsigned long n = 0; ; n++) {}
}

// Open at most 10 descriptors, then open /dev/null until it fails.
static void fileLimit(void) {
    setLimit(RLIMIT_NOFILE, 10, 10);
    int fd, last = -1;
    while ((fd = open("/dev/null", O_RDONLY)) >= 0) last = fd;
    printf("  opened up to fd %d, then: %s\n", last, strerror(errno));
}

// Write files of 1000 bytes at most.
static void sizeLimit(void) {
    setLimit(RLIMIT_FSIZE, 1000, 1000);
    int fd = open("limit.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die("limit.txt");
    char buf[4096];
    memset(buf, 'x', sizeof buf);
    signal(SIGXFSZ, SIG_IGN);  // to see the error from write()
    printf("  write() of 4096 bytes: %zd\n", write(fd, buf, sizeof buf));
    if (write(fd, buf, sizeof buf) < 0) {
        printf("  write() at byte 1000: %s\n", strerror(errno));
    }
    fflush(stdout);
    signal(SIGXFSZ, SIG_DFL);  // now the signal ends the process
    write(fd, buf, sizeof buf);
}

// Lower the limit on descriptors, then run a shell that prints it.
static void inherited(void) {
    setLimit(RLIMIT_NOFILE, 64, 64);
    execl("/bin/sh", "sh", "-c", "echo \"  sh: ulimit -n is $(ulimit -n)\"",
          (char *) NULL);
}

//----------------------------------------------------------------------

// Run f in a child process with title name, and print how it ended.
static void run(const char *name, void (*f)(void)) {
    printf("%s\n", name);
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        f();
        exit(EXIT_SUCCESS);
    }
    int status;
    waitpid(pid, &status, 0);
    printStatus("  child", status);
}

//----------------------------------------------------------------------

// Main function: Print some of the resource limits of this process,
// then let child processes run into three of them: CPU time, open
// descriptors, and file size. Each child lowers its own limit, which
// does not change the parent's. Last, a limit set before execl() is
// still there in the new program.
int main(void) {
    printf("limits of this process:\n");
    showLimit("RLIMIT_CPU", RLIMIT_CPU);
    showLimit("RLIMIT_FSIZE", RLIMIT_FSIZE);
    showLimit("RLIMIT_NOFILE", RLIMIT_NOFILE);
    showLimit("RLIMIT_NPROC", RLIMIT_NPROC);
    showLimit("RLIMIT_STACK", RLIMIT_STACK);
    showLimit("RLIMIT_CORE", RLIMIT_CORE);

    run("RLIMIT_CPU = 1 s (hard 2 s), then a loop that never ends:",
        cpuLimit);
    run("RLIMIT_NOFILE = 10:", fileLimit);
    run("RLIMIT_FSIZE = 1000 bytes:", sizeLimit);
    run("RLIMIT_NOFILE = 64, then execl() of sh:", inherited);
    unlink("limit.txt");
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 22_rlimit 22_rlimit.c ../lib/proc.c -I../lib
// ./22_rlimit
// limits of this process:
//   RLIMIT_CPU     soft unlimited  hard unlimited
//   RLIMIT_FSIZE   soft unlimited  hard unlimited
//   RLIMIT_NOFILE  soft 1048576    hard unlimited
//   RLIMIT_NPROC   soft 1333       hard 2000
//   RLIMIT_STACK   soft 8372224    hard 67092480
//   RLIMIT_CORE    soft 0          hard unlimited
// RLIMIT_CPU = 1 s (hard 2 s), then a loop that never ends:
//   child: status 0x0018, killed by signal 24 (Cputime limit exceeded: 24)
// RLIMIT_NOFILE = 10:
//   opened up to fd 9, then: Too many open files
//   child: status 0x0000, exited with status 0
// RLIMIT_FSIZE = 1000 bytes:
//   write() of 4096 bytes: 1000
//   write() at byte 1000: File too large
//   child: status 0x0019, killed by signal 25 (Filesize limit exceeded: 25)
// RLIMIT_NOFILE = 64, then execl() of sh:
//   sh: ulimit -n is 64
//   child: status 0x0000, exited with status 0
//
// The limits at the top come from the shell (see ulimit -a) and differ
// from system to system. RLIMIT_CORE is 0: a crash leaves no core file.
// With the soft and the hard CPU limit both 1 second, Linux sends
// SIGKILL instead of SIGXCPU.
