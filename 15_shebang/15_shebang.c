//----------------------------------------------------------------------
// 15_shebang.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   fs/exec.c:1760        search_binary_handler() offers the file to each
//                         format, and
//   fs/binfmt_script.c:34 load_script() takes it if the first two bytes
//   fs/binfmt_script.c:41 are "#!". It reads the interpreter's path and
//   fs/binfmt_script.c:85 at most one argument from the first line, then
//                         rebuilds the argument list from the front:
//   fs/binfmt_script.c:106  it drops argv[0], and puts in front
//   fs/binfmt_script.c:109  the script's path, in front of that
//   fs/binfmt_script.c:116  the argument from the #! line, and in front
//   fs/binfmt_script.c:121  of that the interpreter's path. The list is
//                         now: interpreter, argument, script, argv[1]...
//   fs/binfmt_script.c:132  Then it runs the interpreter instead.
//   fs/exec.c:1790        A file that no format takes: -ENOEXEC.

//----------------------------------------------------------------------

// Create the file path with the given text and make it executable.
static void makeFile(const char *path, const char *text) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0755);
    if (fd < 0) die(path);
    if (write(fd, text, strlen(text)) < 0) die("write");
    close(fd);
}

//----------------------------------------------------------------------

// Run path with execv(), or execvp() if search, in a child process
// with the arguments "anything", "one" and "two", and wait for it.
static void run(const char *path, int search) {
    printf("%s(\"%s\", { \"anything\", \"one\", \"two\" }):\n",
           search ? "execvp" : "execv", path);
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        char *args[] = { "anything", "one", "two", NULL };
        if (search) execvp(path, args);
        else execv(path, args);
        printf("  failed: %s\n", strerror(errno));
        exit(127);
    }
    waitpid(pid, NULL, 0);
}

//----------------------------------------------------------------------

// Main function: Run scripts with execv(). The kernel reads the #! line
// and runs the program named there, with the path of the script as an
// argument. The first script names /bin/echo, which prints the
// argument list exactly as the kernel built it: argv[0] of the call is
// gone. The second names /bin/sh. The third file has no #! line, and
// the kernel refuses it; execvp() in the C library then gives it to
// /bin/sh itself.
int main(void) {
    makeFile("echo.sh", "#!/bin/echo interpreter-argument\n");
    makeFile("sh.sh", "#!/bin/sh\n"
                      "echo \"  sh runs $0 with $# arguments: $*\"\n");
    makeFile("plain.txt", "echo \"  sh runs $0 with $# arguments: $*\"\n");

    run("./echo.sh", 0);
    run("./sh.sh", 0);
    run("./plain.txt", 0);
    run("./plain.txt", 1);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 15_shebang 15_shebang.c ../lib/proc.c -I../lib
// ./15_shebang
// execv("./echo.sh", { "anything", "one", "two" }):
// interpreter-argument ./echo.sh one two
// execv("./sh.sh", { "anything", "one", "two" }):
//   sh runs ./sh.sh with 2 arguments: one two
// execv("./plain.txt", { "anything", "one", "two" }):
//   failed: Exec format error
// execvp("./plain.txt", { "anything", "one", "two" }):
//   sh runs ./plain.txt with 2 arguments: one two
// cat echo.sh
// #!/bin/echo interpreter-argument
//
// echo ran as: /bin/echo interpreter-argument ./echo.sh one two. In
// sh, $0 is the script's path and $1, $2 are the arguments after it.
