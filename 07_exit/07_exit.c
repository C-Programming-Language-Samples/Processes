//----------------------------------------------------------------------
// 07_exit.c
//----------------------------------------------------------------------

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/exit.c:1138    SYSCALL_DEFINE1(exit_group): the system call
//                         behind exit() and _exit(). It keeps only the
//                         low 8 bits of the status: (error_code & 0xff)
//                         << 8.
//   kernel/exit.c:1104    do_group_exit(): stops the other threads, then
//   kernel/exit.c:906     do_exit():
//   kernel/exit.c:974     exit_mm() lets go of the memory,
//   kernel/exit.c:981     exit_files() closes the descriptors, and
//   kernel/exit.c:748     exit_notify() makes the process a zombie (line
//                         760) and sends SIGCHLD to the parent (line 765).
// atexit() handlers and the stdio buffers live in the C library, inside
// the process. exit() runs the handlers and flushes the buffers, then
// calls exit_group(). _exit() calls exit_group() at once.

//----------------------------------------------------------------------

static void first(void)  { printf("  atexit handler: first\n"); }
static void second(void) { printf("  atexit handler: second\n"); }

static void callExit(void)       { exit(3); }
static void callUnderscore(void) { _exit(3); }
static void exit256(void)        { exit(256); }
static void exitMinus1(void)     { exit(-1); }

//----------------------------------------------------------------------

// Run end in a child process, then print how the child ended. With
// handlers, the child first registers two atexit() handlers and puts a
// line in its stdout buffer.
static void run(const char *name, void (*end)(void), bool handlers) {
    printf("%s:\n", name);
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        if (handlers) {
            // Keep all output in the buffer until exit, as stdio does
            // when standard output is a file or a pipe.
            setvbuf(stdout, NULL, _IOFBF, BUFSIZ);
            atexit(first);
            atexit(second);
            printf("  text in the stdout buffer\n");
        }
        end();
    }
    int status;
    if (waitpid(pid, &status, 0) < 0) die("waitpid");
    printStatus("  parent", status);
}

//----------------------------------------------------------------------

// Main function: End child processes in different ways and see what
// each way does. exit() runs the atexit() handlers, the last one
// registered first, and writes out what is left in the stdio buffers;
// returning from main() does the same. _exit() ends the process at
// once: the handlers do not run, and the text in the buffers is lost.
// The parent sees only the low 8 bits of the exit status, so exit(256)
// looks like success, and exit(-1) like exit(255).
int main(void) {
    run("exit(3)", callExit, true);
    run("_exit(3)", callUnderscore, true);
    run("exit(256)", exit256, false);
    run("exit(-1)", exitMinus1, false);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 07_exit 07_exit.c ../lib/proc.c -I../lib
// ./07_exit
// exit(3):
//   text in the stdout buffer
//   atexit handler: second
//   atexit handler: first
//   parent: status 0x0300, exited with status 3
// _exit(3):
//   parent: status 0x0300, exited with status 3
// exit(256):
//   parent: status 0x0000, exited with status 0
// exit(-1):
//   parent: status 0xff00, exited with status 255
