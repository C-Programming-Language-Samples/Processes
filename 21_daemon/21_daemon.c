//----------------------------------------------------------------------
// 21_daemon.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include "proc.h"

#define TICKS 5

// In the Linux kernel (v7.3):
//   kernel/sys.c:1268     ksys_setsid(): a new session with no
//   kernel/sys.c:1290     controlling terminal.
//   drivers/tty/tty_jobctrl.c:132  tty_open_proc_set_tty(): when a
//   drivers/tty/tty_jobctrl.c:136  session leader with no terminal opens
//                         one, it becomes the session's controlling
//                         terminal. A process that does not lead its
//                         session never gets one this way.
//   kernel/exit.c:709     forget_original_parent(): when the first
//                         child exits, the daemon gets process 1 as its
//                         parent (see 10_orphan).

//----------------------------------------------------------------------

// Main function: Turn this program into a daemon, a process that runs
// on its own, apart from the terminal and the shell that started it,
// and write a line to a log file each second for 5 seconds. The steps:
// fork() and let the parent exit, so the shell gets its prompt back
// and the child does not lead a process group; setsid() for a session
// with no terminal; fork() again so that the daemon does not lead the
// session and cannot get a terminal; chdir("/") so that it keeps no
// directory in use; and point descriptors 0, 1 and 2 at /dev/null.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s logfile\n", argv[0]);
        return EXIT_FAILURE;
    }
    // Open the log now, while a relative name still works.
    int log = open(argv[1], O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (log < 0) die(argv[1]);

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid > 0) exit(EXIT_SUCCESS);  // the shell's child ends here

    if (setsid() < 0) die("setsid");

    pid = fork();
    if (pid < 0) die("fork");
    if (pid > 0) {
        printf("21_daemon: the daemon is process %d\n", (int) pid);
        exit(EXIT_SUCCESS);
    }

    if (chdir("/") < 0) die("chdir");
    umask(0);  // file permissions as given to open(), nothing taken off
    int null = open("/dev/null", O_RDWR);
    if (null < 0) die("/dev/null");
    dup2(null, STDIN_FILENO);
    dup2(null, STDOUT_FILENO);
    dup2(null, STDERR_FILENO);
    if (null > STDERR_FILENO) close(null);

    for (int i = 1; i <= TICKS; i++) {
        dprintf(log, "daemon %d: parent %d, group %d, session %d, "
                "tick %d\n", (int) getpid(), (int) getppid(),
                (int) getpgrp(), (int) getsid(0), i);
        sleep(1);
    }
    dprintf(log, "daemon %d: done\n", (int) getpid());
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 21_daemon 21_daemon.c ../lib/proc.c -I../lib
// ./21_daemon daemon.log
// 21_daemon: the daemon is process 28769
// ps -o pid,ppid,pgid,tty,stat,comm -p 28769
//   PID  PPID  PGID TTY      STAT COMM
// 28769     1 28768 ??       S    ./21_daemon
// sleep 6; cat daemon.log
// daemon 28769: parent 1, group 28768, session 28768, tick 1
// daemon 28769: parent 1, group 28768, session 28768, tick 2
// daemon 28769: parent 1, group 28768, session 28768, tick 3
// daemon 28769: parent 1, group 28768, session 28768, tick 4
// daemon 28769: parent 1, group 28768, session 28768, tick 5
// daemon 28769: done
//
// TTY "??" means no controlling terminal ("?" on Linux). The session
// and the group are those that the first child, 28768, made with
// setsid(); the daemon is in them but leads neither. It runs on after
// the terminal window is closed.
