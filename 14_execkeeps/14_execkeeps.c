//----------------------------------------------------------------------
// 14_execkeeps.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   fs/exec.c:1136        begin_new_exec() changes only some parts of
//                         the process:
//   fs/exec.c:1221        exec_mmap(): new memory;
//   fs/exec.c:1201        do_close_on_exec() (fs/file.c:890): closes the
//                         descriptors that have FD_CLOEXEC set;
//   fs/exec.c:1303        flush_signal_handlers() (kernel/signal.c:526):
//   kernel/signal.c:531   sets every handled signal back to SIG_DFL,
//                         because the handler's code is gone. Ignored
//                         signals stay ignored.
// The rest of struct task_struct stays as it was: the process ID and
// the parent, the other descriptors and their offsets, the working
// directory, the umask, the resource limits, the blocked signals.

//----------------------------------------------------------------------

static void onUsr1(int sig) { (void) sig; }

// The program that the child runs after execl(): a shell script that
// tests what is left of the process.
static const char *script =
    "echo \"sh: PID $$, parent $PPID\"\n"
    "echo \"sh: fd 3 is open\" >&3\n"
    "{ echo \"sh: fd 4 is open\" >&4; } 2>/dev/null"
    " || echo \"sh: fd 4 was closed by exec\"\n"
    "echo \"sh: working directory $(pwd)\"\n"
    "kill -INT $$; echo \"sh: SIGINT is still ignored\"\n"
    "kill -USR1 $$; echo \"sh: not reached\"\n";

//----------------------------------------------------------------------

// Main function: Show what a process keeps when it runs another
// program. The child changes its process before execl(): two more
// descriptors, one of them with FD_CLOEXEC, a new working directory,
// SIGINT ignored and a handler for SIGUSR1. Then it runs a shell that
// tests each one. The handler is gone with the old program, so SIGUSR1
// is back to its default action, which ends the process.
int main(void) {
    printf("parent: PID %d\n", (int) getpid());
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        printf("child:  PID %d\n", (int) getpid());
        fflush(stdout);
        if (dup2(STDOUT_FILENO, 3) < 0) die("dup2");
        if (fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 4) != 4) die("fcntl");
        if (chdir("/tmp") < 0) die("chdir");
        signal(SIGINT, SIG_IGN);
        signal(SIGUSR1, onUsr1);
        execl("/bin/sh", "sh", "-c", script, (char *) NULL);
        die("execl");
    }
    int status;
    if (waitpid(pid, &status, 0) < 0) die("waitpid");
    printStatus("parent: the child", status);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 14_execkeeps 14_execkeeps.c ../lib/proc.c -I../lib
// ./14_execkeeps
// parent: PID 26805
// child:  PID 26806
// sh: PID 26806, parent 26805
// sh: fd 3 is open
// sh: fd 4 was closed by exec
// sh: working directory /private/tmp
// sh: SIGINT is still ignored
// parent: the child: status 0x001e, killed by signal 30 (User defined signal 1: 30)
//
// On macOS /tmp is a link to /private/tmp. On Linux SIGUSR1 is signal
// 10, and the last line is
// parent: the child: status 0x000a, killed by signal 10 (User defined signal 1)
