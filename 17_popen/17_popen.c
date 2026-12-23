//----------------------------------------------------------------------
// 17_popen.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   fs/pipe.c:1142        pipe(): two descriptors for one buffer.
//   fs/file.c:1462        dup2(): puts the write end of the pipe in the
//                         child's slot 1, standard output, before
//                         execve(). The new program writes to slot 1 and
//                         does not know it is a pipe.
//   fs/pipe.c:445         The reader gets end of file when the last
//                         write end is closed, so each process closes the
//                         end it does not use.
//   fs/pipe.c:536         A writer with no reader left gets SIGPIPE.
// The C library's popen() is pipe(), fork(), dup2() and execve() of
// "/bin/sh -c command"; pclose() is fclose() and waitpid().

//----------------------------------------------------------------------

// Run command with /bin/sh -c in a child process whose standard output
// is the write end of a pipe. Return the read end as a FILE *, and the
// child's process ID in *pid; return NULL on error.
static FILE *myPopen(const char *command, pid_t *pid) {
    int fds[2];
    if (pipe(fds) < 0) return NULL;
    fflush(stdout);
    *pid = fork();
    if (*pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return NULL;
    }
    if (*pid == 0) {
        close(fds[0]);
        if (fds[1] != STDOUT_FILENO) {
            dup2(fds[1], STDOUT_FILENO);
            close(fds[1]);
        }
        execl("/bin/sh", "sh", "-c", command, (char *) NULL);
        _exit(127);
    }
    close(fds[1]);
    return fdopen(fds[0], "r");
}

// Close f, which myPopen() returned, then wait for the child pid and
// return its wait status.
static int myPclose(FILE *f, pid_t pid) {
    fclose(f);
    int status;
    if (waitpid(pid, &status, 0) < 0) return -1;
    return status;
}

//----------------------------------------------------------------------

// Main function: Read the output of a command, and write the input of
// another, through a pipe. popen() from the C library does both. Then
// myPopen() does the same from pipe(), fork(), dup2() and execl(). Last,
// stop reading the output of yes, which never ends: when the read end
// is closed, the next write() of yes gets SIGPIPE.
int main(void) {
    char line[256];

    FILE *in = popen("uname -s", "r");
    if (in == NULL) die("popen");
    if (fgets(line, sizeof line, in) != NULL) printf("uname -s: %s", line);
    printStatus("pclose()", pclose(in));

    // The lines go into the pipe; sort prints them when it reads end of
    // file, which pclose() causes by closing the write end.
    fflush(stdout);
    FILE *out = popen("sort", "w");
    if (out == NULL) die("popen");
    fprintf(out, "pear\napple\nfig\n");
    printStatus("pclose()", pclose(out));

    pid_t pid;
    in = myPopen("echo one; echo two; echo three; exit 4", &pid);
    if (in == NULL) die("myPopen");
    int n = 0;
    while (fgets(line, sizeof line, in) != NULL) {
        printf("line %d: %s", ++n, line);
    }
    printStatus("myPclose()", myPclose(in, pid));

    in = myPopen("yes", &pid);
    if (in == NULL) die("myPopen");
    for (int i = 0; i < 3 && fgets(line, sizeof line, in) != NULL; i++) {
        printf("yes says: %s", line);
    }
    printStatus("myPclose()", myPclose(in, pid));
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 17_popen 17_popen.c ../lib/proc.c -I../lib
// ./17_popen
// uname -s: Darwin
// pclose(): status 0x0000, exited with status 0
// apple
// fig
// pear
// pclose(): status 0x0000, exited with status 0
// line 1: one
// line 2: two
// line 3: three
// myPclose(): status 0x0400, exited with status 4
// yes says: y
// yes says: y
// yes says: y
// myPclose(): status 0x000d, killed by signal 13 (Broken pipe: 13)
//
// The status is the shell's. On macOS, sh runs a single command such as
// yes in its own process, as if with exec, so the status shows the
// signal. On Linux, sh is dash, which runs yes as a child process of
// its own and then exits with 128 + 13, the shell's way to say that
// its command was killed by signal 13:
// myPclose(): status 0x8d00, exited with status 141
