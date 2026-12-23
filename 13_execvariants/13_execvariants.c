//----------------------------------------------------------------------
// 13_execvariants.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   fs/exec.c:2032        SYSCALL_DEFINE3(execve): the only exec system
//                         call, with execveat() (line 2042) for a
//                         descriptor (see 27_fexecve). It takes a path,
//                         an argument array and an environment array.
// The six exec functions are in the C library, and all of them end in
// execve(). The letters say how they differ:
//   l   the arguments are a list in the call, ending with NULL
//   v   the arguments are an array ("vector"), ending with NULL
//   p   a name without a "/" is looked for in the directories of PATH;
//       the kernel itself never searches PATH
//   e   the last argument is the new environment; without it, the new
//       program gets the caller's environment, environ.

//----------------------------------------------------------------------

// Run f in a child process and wait for it, so that the outputs come
// in order.
static void run(const char *name, void (*f)(void)) {
    printf("%s\n", name);
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        f();
        perror("  exec failed");  // only reached if f() returns
        _exit(127);
    }
    waitpid(pid, NULL, 0);
}

static char *echoArgs[] = { "echo", "  echo got", "an", "array", NULL };
static char *envArgs[] = { "env", NULL };
static char *newEnv[] = { "GREETING=hello", "LANG=C", NULL };

static void doExecl(void) {
    execl("/bin/echo", "echo", "  echo got", "a", "list", (char *) NULL);
}
static void doExecv(void) {
    execv("/bin/echo", echoArgs);
}
static void doExeclp(void) {
    execlp("echo", "echo", "  echo was found in PATH", (char *) NULL);
}
static void doExecvp(void) {
    execvp("echo", echoArgs);
}
static void doExecle(void) {
    execle("/usr/bin/env", "env", (char *) NULL, newEnv);
}
static void doExecve(void) {
    execve("/usr/bin/env", envArgs, newEnv);
}
static void doExecvNoPath(void) {
    execv("echo", echoArgs);  // no p: a file in the current directory
}
static void doExecvpMissing(void) {
    execvp("no-such-program", echoArgs);
}

//----------------------------------------------------------------------

// Main function: Run echo and env with each of the six exec functions,
// each in a child process. echo prints its arguments, and env prints
// its environment: with execle() and execve() it is exactly the two
// strings the caller gave. Then two that fail: execv() does not search
// PATH, and execvp() cannot find a program that is not there.
int main(void) {
    run("execl(\"/bin/echo\", \"echo\", ..., NULL):", doExecl);
    run("execv(\"/bin/echo\", args):", doExecv);
    run("execlp(\"echo\", \"echo\", ..., NULL):", doExeclp);
    run("execvp(\"echo\", args):", doExecvp);
    run("execle(\"/usr/bin/env\", \"env\", NULL, env):", doExecle);
    run("execve(\"/usr/bin/env\", args, env):", doExecve);
    run("execv(\"echo\", args):", doExecvNoPath);
    run("execvp(\"no-such-program\", args):", doExecvpMissing);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 13_execvariants 13_execvariants.c ../lib/proc.c -I../lib
// ./13_execvariants
// execl("/bin/echo", "echo", ..., NULL):
//   echo got a list
// execv("/bin/echo", args):
//   echo got an array
// execlp("echo", "echo", ..., NULL):
//   echo was found in PATH
// execvp("echo", args):
//   echo got an array
// execle("/usr/bin/env", "env", NULL, env):
// GREETING=hello
// LANG=C
// execve("/usr/bin/env", args, env):
// GREETING=hello
// LANG=C
// execv("echo", args):
//   exec failed: No such file or directory
// execvp("no-such-program", args):
//   exec failed: No such file or directory
