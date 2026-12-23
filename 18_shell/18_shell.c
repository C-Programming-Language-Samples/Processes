//----------------------------------------------------------------------
// 18_shell.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

#define MAX_LINE 1024
#define MAX_WORDS 64
#define MAX_COMMANDS 16

// In the Linux kernel (v7.3):
//   kernel/fork.c:2862    fork(): one child per command.
//   fs/pipe.c:1142        pipe(): one pipe between two commands.
//   fs/file.c:1462        dup2(): puts a pipe end or a file in slot 0
//                         or 1 of the child (see ../../05_Universal_File_IO/
//                         10_dup2).
//   fs/exec.c:2032        execve(): the command's program.
//   kernel/signal.c:531   SIGINT stays ignored across execve() if it was
//                         ignored, so the child sets it back to SIG_DFL
//                         first (see 14_execkeeps).
//   kernel/exit.c:1916    wait4(): the shell waits for the commands of
//                         the line, or later, without blocking, for those
//                         that run in the background.

// One command of a pipeline: its words, and its redirections.
struct command {
    char *argv[MAX_WORDS + 1];  // ends with NULL
    char *in;                   // file after "<", or NULL
    char *out;                  // file after ">" or ">>", or NULL
    bool append;                // ">>" rather than ">"
};

static int lastStatus = 0;      // for $? and the end of the shell
static char statusText[16];

//----------------------------------------------------------------------

// Split line into commands separated by "|", each one made of words
// separated by spaces. "<", ">", ">>", "|" and a last "&" must stand
// apart, with spaces around them, and there are no quotes. A word "$?"
// becomes the status of the last command. Return the number of
// commands, 0 for an empty line, or -1 after printing an error.
static int parse(char *line, struct command cmds[], bool *background) {
    int n = 0, words = 0;
    *background = false;
    memset(&cmds[0], 0, sizeof cmds[0]);
    for (char *w = strtok(line, " \t\n"); w; w = strtok(NULL, " \t\n")) {
        if (*background) {
            fprintf(stderr, "shell: \"&\" must come last\n");
            return -1;
        }
        if (strcmp(w, "|") == 0) {
            if (words == 0 || n + 1 == MAX_COMMANDS) goto error;
            n++;
            words = 0;
            memset(&cmds[n], 0, sizeof cmds[n]);
        } else if (strcmp(w, "<") == 0 || strcmp(w, ">") == 0 ||
                   strcmp(w, ">>") == 0) {
            char *file = strtok(NULL, " \t\n");
            if (file == NULL) goto error;
            if (w[0] == '<') {
                cmds[n].in = file;
            } else {
                cmds[n].out = file;
                cmds[n].append = (w[1] == '>');
            }
        } else if (strcmp(w, "&") == 0) {
            *background = true;
        } else {
            if (words == MAX_WORDS) goto error;
            if (strcmp(w, "$?") == 0) {
                snprintf(statusText, sizeof statusText, "%d", lastStatus);
                w = statusText;
            }
            cmds[n].argv[words++] = w;
        }
    }
    if (words == 0) {
        if (n == 0 && !*background) return 0;
        goto error;
    }
    return n + 1;
error:
    fprintf(stderr, "shell: syntax error\n");
    return -1;
}

//----------------------------------------------------------------------

// In the child: open file and put it in slot fd, or exit.
static void redirect(const char *file, int flags, int fd) {
    int f = open(file, flags, 0644);
    if (f < 0) {
        perror(file);
        _exit(1);
    }
    dup2(f, fd);
    close(f);
}

//----------------------------------------------------------------------

// Run the n commands of a pipeline, each in a child process, with a
// pipe from each command's standard output to the next one's standard
// input. Wait for all of them, unless background.
static void run(struct command cmds[], int n, bool background) {
    pid_t pids[MAX_COMMANDS];
    int in = -1;  // read end of the pipe from the previous command
    int started = 0;
    fflush(stdout);
    for (int i = 0; i < n; i++) {
        int fds[2] = { -1, -1 };
        if (i < n - 1 && pipe(fds) < 0) {
            perror("pipe");
            break;
        }
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            break;
        }
        if (pid == 0) {
            signal(SIGINT, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            if (in >= 0) {
                dup2(in, STDIN_FILENO);
                close(in);
            } else if (background && cmds[i].in == NULL) {
                // Do not let a background command read the terminal.
                redirect("/dev/null", O_RDONLY, STDIN_FILENO);
            }
            if (fds[1] >= 0) {
                dup2(fds[1], STDOUT_FILENO);
                close(fds[0]);
                close(fds[1]);
            }
            if (cmds[i].in) redirect(cmds[i].in, O_RDONLY, STDIN_FILENO);
            if (cmds[i].out) {
                int mode = cmds[i].append ? O_APPEND : O_TRUNC;
                redirect(cmds[i].out, O_WRONLY | O_CREAT | mode,
                         STDOUT_FILENO);
            }
            execvp(cmds[i].argv[0], cmds[i].argv);
            fprintf(stderr, "%s: %s\n", cmds[i].argv[0], strerror(errno));
            _exit(errno == ENOENT ? 127 : 126);
        }
        // The shell closes its copies, or the next command never gets
        // end of file.
        pids[started++] = pid;
        if (in >= 0) close(in);
        if (fds[1] >= 0) close(fds[1]);
        in = fds[0];
    }
    if (in >= 0) close(in);

    if (background) {
        printf("[%d]\n", (int) pids[started - 1]);
        return;
    }
    for (int i = 0; i < started; i++) {
        int status;
        if (waitpid(pids[i], &status, 0) < 0) continue;
        if (i < started - 1) continue;  // the last command's status counts
        if (WIFEXITED(status)) {
            lastStatus = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            lastStatus = 128 + WTERMSIG(status);
            printf("%s\n", strsignal(WTERMSIG(status)));
        }
    }
}

//----------------------------------------------------------------------

// Wait, without blocking, for background commands that have ended.
static void reapBackground(void) {
    pid_t pid;
    int status;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        char msg[32];
        snprintf(msg, sizeof msg, "[%d] done", (int) pid);
        printStatus(msg, status);
    }
}

//----------------------------------------------------------------------

// Main function: A small shell. It reads a line, splits it into
// commands, and runs each command as its own process with fork(),
// dup2() and execvp(), then waits for it. It has pipes, the
// redirections <, > and >>, & for a command that runs in the
// background, and $? for the last status. cd and exit are built in:
// they must change the shell process itself, not a child. The shell
// ignores Ctrl-C, which ends only the command that is running. With
// input that is not a terminal, it prints each line after the prompt.
int main(void) {
    bool interactive = isatty(STDIN_FILENO);
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);

    char line[MAX_LINE];
    struct command cmds[MAX_COMMANDS];
    for (;;) {
        reapBackground();
        printf("$ ");
        fflush(stdout);
        if (fgets(line, sizeof line, stdin) == NULL) break;  // Ctrl-D
        if (!interactive) {
            printf("%s", line);
            fflush(stdout);
        }

        bool background;
        int n = parse(line, cmds, &background);
        if (n <= 0) {
            if (n < 0) lastStatus = 2;
            continue;
        }

        char **argv = cmds[0].argv;
        if (strcmp(argv[0], "exit") == 0) {
            return argv[1] ? atoi(argv[1]) : lastStatus;
        }
        if (strcmp(argv[0], "cd") == 0) {
            const char *dir = argv[1] ? argv[1] : getenv("HOME");
            lastStatus = 0;
            if (dir == NULL || chdir(dir) < 0) {
                perror("cd");
                lastStatus = 1;
            }
            continue;
        }
        run(cmds, n, background);
    }
    printf("\n");
    return lastStatus;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 18_shell 18_shell.c ../lib/proc.c -I../lib
// ./18_shell
// $ echo hello from a child process
// hello from a child process
// $ ls / | sort -r | head -3
// var
// usr
// tmp
// $ echo one > out.txt
// $ echo two >> out.txt
// $ wc -l < out.txt
//        2
// $ cat no-such-file
// cat: no-such-file: No such file or directory
// $ echo $?
// 1
// $ no-such-command
// no-such-command: No such file or directory
// $ echo $?
// 127
// $ yes | head -2
// y
// y
// $ sleep 1 &
// [27004]
// $ cd /tmp
// $ pwd
// /private/tmp
// $ sleep 2
// [27004] done: status 0x0000, exited with status 0
// $ sleep 7
// ^CInterrupt: 2
// $ echo $?
// 130
// $ echo | | x
// shell: syntax error
// $ exit 3
// echo $?
// 3
//
// yes ends with SIGPIPE when head exits. The shell reports background
// commands that ended before it prints the next prompt. Ctrl-C sends
// SIGINT to the shell and to the command; only the command dies, with
// status 128 + 2. The shell also reads commands from a file:
// ./18_shell < commands.txt
