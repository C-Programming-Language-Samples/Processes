//----------------------------------------------------------------------
// 16_system.c
//----------------------------------------------------------------------

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/fork.c:2862    fork(),
//   fs/exec.c:2032        execve() and
//   kernel/exit.c:1916    wait4(): system() is these three system calls,
//                         put together in the C library. glibc makes the
//                         child with posix_spawn() (see 19_spawn), which
//                         also ends in fork.c and exec.c.

//----------------------------------------------------------------------

// Run command with "/bin/sh -c command" in a child process, wait for
// it and return its wait status, or -1 if fork() or waitpid() fails.
// The real system() also ignores SIGINT and SIGQUIT and blocks SIGCHLD
// while it waits, so that Ctrl-C stops only the command, and so that a
// SIGCHLD handler in the caller cannot take the child's status first.
static int mySystem(const char *command) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execl("/bin/sh", "sh", "-c", command, (char *) NULL);
        _exit(127);  // the shell itself could not be run
    }
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) return -1;
    }
    return status;
}

//----------------------------------------------------------------------

// Run command with mySystem() and with system(), and print the status
// each one returns.
static void both(const char *command) {
    printf("command: %s\n", command);
    printStatus("  mySystem()", mySystem(command));
    fflush(stdout);
    printStatus("  system()  ", system(command));
}

//----------------------------------------------------------------------

// Main function: Run shell commands from C with system(), and with a
// short version of it made from fork(), execl() and waitpid(). Both
// return a wait status, read with the same macros as for waitpid(). The
// shell's exit status says how the command ended: 127 means that the
// shell did not find the command.
int main(void) {
    both("echo hello from sh");
    both("exit 3");
    both("no-such-command 2>/dev/null");
    both("kill -TERM $$");
    both("echo one two three | wc -w");
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 16_system 16_system.c ../lib/proc.c -I../lib
// ./16_system
// command: echo hello from sh
// hello from sh
//   mySystem(): status 0x0000, exited with status 0
// hello from sh
//   system()  : status 0x0000, exited with status 0
// command: exit 3
//   mySystem(): status 0x0300, exited with status 3
//   system()  : status 0x0300, exited with status 3
// command: no-such-command 2>/dev/null
//   mySystem(): status 0x7f00, exited with status 127
//   system()  : status 0x7f00, exited with status 127
// command: kill -TERM $$
//   mySystem(): status 0x000f, killed by signal 15 (Terminated: 15)
//   system()  : status 0x000f, killed by signal 15 (Terminated: 15)
// command: echo one two three | wc -w
//        3
//   mySystem(): status 0x0000, exited with status 0
//        3
//   system()  : status 0x0000, exited with status 0
//
// $$ in the command is the shell's own process ID: the shell kills
// itself.
