//----------------------------------------------------------------------
// 27_fexecve.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "27_fexecve needs Linux: it uses memfd_create() and "
                    "execveat().\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE  // for memfd_create() and fexecve()
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#include "proc.h"

#define PROGRAM "/bin/sh"

// In the Linux kernel (v7.3):
//   mm/memfd.c:503        SYSCALL_DEFINE2(memfd_create): a file that
//   mm/memfd.c:339        lives only in memory, named "memfd:" + name.
//   fs/exec.c:2042        SYSCALL_DEFINE5(execveat): fexecve() in glibc
//                         calls execveat(fd, "", argv, envp,
//   fs/exec.c:781         AT_EMPTY_PATH), and do_open_execat() takes the
//                         open file of fd as the program. From there on
//                         it is the same as execve() (see 12_execv).
//   fs/proc/base.c:1761   proc_exe_link(): /proc/PID/exe names the file
//                         the process runs.

extern char **environ;

//----------------------------------------------------------------------

// Main function: Run a program that is not in any directory. Copy the
// program file /bin/sh into a file that exists only in memory, then run
// it with fexecve(), which takes a file descriptor instead of a path.
// The shell that starts shows, through /proc, which file it runs.
int main(void) {
    // MFD_CLOEXEC: the new program does not get the descriptor.
    int mem = memfd_create("sh-in-memory", MFD_CLOEXEC);
    if (mem < 0) die("memfd_create");
    int in = open(PROGRAM, O_RDONLY);
    if (in < 0) die(PROGRAM);

    char buf[65536];
    ssize_t n;
    long long total = 0;
    while ((n = read(in, buf, sizeof buf)) > 0) {
        if (write(mem, buf, (size_t) n) != n) die("write");
        total += n;
    }
    if (n < 0) die("read");
    close(in);
    printf("process %d: copied %lld bytes of %s to memfd fd %d\n",
           (int) getpid(), total, PROGRAM, mem);
    fflush(stdout);

    char *args[] = {
        "sh", "-c",
        "echo \"sh: process $$ runs $(readlink /proc/$$/exe)\"",
        NULL
    };
    fexecve(mem, args, environ);
    die("fexecve");
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 27_fexecve 27_fexecve.c ../lib/proc.c -I../lib
// ./27_fexecve
// process 15: copied 199256 bytes of /bin/sh to memfd fd 3
// sh: process 15 runs /memfd:sh-in-memory (deleted)
//
// "(deleted)": the file has no name in any directory. /bin/sh is dash
// here; its size differs from system to system.
