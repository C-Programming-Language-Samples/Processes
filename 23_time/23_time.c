//----------------------------------------------------------------------
// 23_time.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/exit.c:1916    SYSCALL_DEFINE4(wait4): like waitpid(), and it
//                         also fills a struct rusage for the child.
//   kernel/exit.c:1273    wait_task_zombie() -> getrusage(): the child's
//   kernel/sys.c:1846     CPU time in user mode and in the kernel, its
//                         largest resident memory, its page faults, and
//                         how often it gave up the CPU (voluntary) or
//                         had it taken (involuntary).
//   kernel/exit.c:1247    The parent's cutime and cstime collect the
//                         times of the children it waited for, which
//                         getrusage(RUSAGE_CHILDREN) and times() report.

//----------------------------------------------------------------------

// Return the time in seconds from a fixed point.
static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// Return t in seconds.
static double seconds(struct timeval t) {
    return t.tv_sec + t.tv_usec / 1e6;
}

//----------------------------------------------------------------------

// Main function: Run the command given by the arguments as a child
// process and report what it used, like the time command of the shell.
// "real" is the time on the clock. "user" and "sys" are the CPU time
// in the program itself and in the kernel for it: a process that
// waits uses no CPU time, and one that runs on several CPUs at once can
// use more CPU time than real time. Exit with the command's status.
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s command [argument ...]\n", argv[0]);
        return EXIT_FAILURE;
    }

    double start = now();
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        execvp(argv[1], argv + 1);
        perror(argv[1]);
        _exit(127);
    }
    int status;
    struct rusage ru;
    if (wait4(pid, &status, 0, &ru) < 0) die("wait4");
    double real = now() - start;

    long maxRss = ru.ru_maxrss;
#ifdef __APPLE__
    maxRss /= 1024;  // bytes on macOS, KiB on Linux
#endif
    fprintf(stderr, "real %8.3f s\n", real);
    fprintf(stderr, "user %8.3f s\n", seconds(ru.ru_utime));
    fprintf(stderr, "sys  %8.3f s\n", seconds(ru.ru_stime));
    fprintf(stderr, "max resident memory  %ld KiB\n", maxRss);
    fprintf(stderr, "page faults          %ld without I/O, %ld with I/O\n",
            ru.ru_minflt, ru.ru_majflt);
    fprintf(stderr, "context switches     %ld voluntary, %ld involuntary\n",
            ru.ru_nvcsw, ru.ru_nivcsw);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return WEXITSTATUS(status);
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 23_time 23_time.c ../lib/proc.c -I../lib
// ./23_time sleep 1
// real    1.004 s
// user    0.000 s
// sys     0.000 s
// max resident memory  1292 KiB
// page faults          86 without I/O, 0 with I/O
// context switches     2 voluntary, 0 involuntary
// ./23_time sh -c 'i=0; while [ $i -lt 300000 ]; do i=$((i+1)); done'
// real    0.275 s
// user    0.274 s
// sys     0.001 s
// max resident memory  1384 KiB
// page faults          89 without I/O, 0 with I/O
// context switches     1 voluntary, 2 involuntary
// ./23_time sh -c 'head -c 2000000000 /dev/zero > /dev/null'
// real    0.246 s
// user    0.054 s
// sys     0.192 s
// max resident memory  1384 KiB
// page faults          141 without I/O, 0 with I/O
// context switches     4 voluntary, 2 involuntary
//
// This is on Linux. sleep waits: no CPU time. The shell loop computes:
// user time. Copying 2 GB from /dev/zero to /dev/null is work for the
// kernel: sys time. The report goes to standard error, so that the
// command's own output can be redirected apart from it.
