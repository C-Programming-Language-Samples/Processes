//----------------------------------------------------------------------
// 03_environ.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   fs/exec.c:1941        do_execveat_common(): execve() copies the
//                         environment strings it is given into the new
//                         program's memory, next to the arguments
//                         (line 1945).
//   fs/binfmt_elf.c:343   create_elf_tables() records where they are in
//   fs/binfmt_elf.c:355   mm->env_start and mm->env_end. From then on the
//                         environment is ordinary memory of the process:
//                         the kernel does not look at it again.
//   fs/proc/base.c:987    environ_read(): /proc/PID/environ reads that
//                         memory. It shows the strings as they were at
//                         execve(), not later setenv() changes, which the
//                         C library makes elsewhere on the heap.

// The C library sets this to the array of environment strings.
extern char **environ;

//----------------------------------------------------------------------

// Print the value of the variable name in process who.
static void show(const char *who, const char *name) {
    const char *value = getenv(name);
    printf("%-7s %s=%s\n", who, name, value ? value : "(not set)");
}

//----------------------------------------------------------------------

// Main function: Show the environment, a list of "name=value" strings
// that a process gets from the program that started it. getenv(),
// setenv() and unsetenv() read and change the list in this process
// only. A child made with fork() gets a copy, and execve() passes it to
// the next program (see 13_execvariants). Nothing goes back to the
// parent: a program cannot change the environment of its shell.
int main(void) {
    int n = 0;
    while (environ[n] != NULL) n++;
    printf("%d environment strings\n", n);
    printf("environ[0] is at %p, the local variable n at %p\n",
           (void *) environ[0], (void *) &n);
    show("start:", "GREETING");

    if (setenv("GREETING", "set by the parent", 1) < 0) die("setenv");
    show("parent:", "GREETING");
    fflush(stdout);

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        show("child:", "GREETING");  // a copy of the parent's list
        setenv("GREETING", "changed by the child", 1);
        setenv("CHILD_ONLY", "yes", 1);
        show("child:", "GREETING");
        show("child:", "CHILD_ONLY");
        exit(EXIT_SUCCESS);
    }
    waitpid(pid, NULL, 0);

    // The child's changes were made in the child's memory.
    show("parent:", "GREETING");
    show("parent:", "CHILD_ONLY");
    unsetenv("GREETING");
    show("parent:", "GREETING");
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 03_environ 03_environ.c ../lib/proc.c -I../lib
// GREETING=hello ./03_environ
// 62 environment strings
// environ[0] is at 0x16b2cae3d, the local variable n at 0x16b2ca518
// start:  GREETING=hello
// parent: GREETING=set by the parent
// child:  GREETING=set by the parent
// child:  GREETING=changed by the child
// child:  CHILD_ONLY=yes
// parent: GREETING=set by the parent
// parent: CHILD_ONLY=(not set)
// parent: GREETING=(not set)
// echo "GREETING in the shell: $GREETING"
// GREETING in the shell:
//
// "GREETING=hello ./03_environ" sets the variable for one command
// only. The address of environ[0] is just above the local variable:
// the environment strings are at the top of the stack (see
// 02_memlayout). On Linux, this shows the environment of process 1234
// as it was at execve(), one string per line:
// tr '\0' '\n' < /proc/1234/environ
