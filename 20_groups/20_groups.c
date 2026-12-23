//----------------------------------------------------------------------
// 20_groups.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

#define CHILDREN 3

// In the Linux kernel (v7.3):
//   kernel/sys.c:1114     SYSCALL_DEFINE2(setpgid): moves a process to
//                         another process group of the same session.
//   kernel/signal.c:1615  kill_something_info(): kill() with a negative
//   kernel/signal.c:1629  process ID sends the signal to every process of
//   kernel/signal.c:1472  the group -pid, in __kill_pgrp_info().
//   kernel/sys.c:1268     ksys_setsid(): a new session, with the caller
//   kernel/sys.c:1284     as its leader. It fails with EPERM if a process
//                         group with the caller's ID exists, which is
//                         the case if the caller leads one.
//   kernel/sys.c:1290     proc_clear_tty(): the new session has no
//                         controlling terminal.
//   drivers/tty/tty_jobctrl.c:33  __tty_check_change(): a process that
//                         is not in the terminal's foreground group gets
//                         SIGTTIN when it reads from the terminal.

//----------------------------------------------------------------------

// Print who, and whether this process can open its controlling
// terminal, /dev/tty.
static void showTerminal(const char *who) {
    int fd = open("/dev/tty", O_RDWR);
    printf("%s: open(\"/dev/tty\"): %s\n", who,
           fd >= 0 ? "a terminal" : strerror(errno));
    if (fd >= 0) close(fd);
}

//----------------------------------------------------------------------

// Main function: Show process groups and sessions. A shell puts the
// processes of one command line in a process group, so that it can
// stop or kill them together and give them the terminal together.
// Start three children in a new group led by the first one, then kill
// all three with one kill(). Then show that only a process that does
// not lead a group can start a new session with setsid(), and that the
// new session has no terminal.
int main(void) {
    printf("columns: PID, parent, group, state, name\n");
    printf("parent: PID %d, group %d, session %d\n", (int) getpid(),
           (int) getpgrp(), (int) getsid(0));
    fflush(stdout);

    pid_t pids[CHILDREN];
    for (int i = 0; i < CHILDREN; i++) {
        pids[i] = fork();
        if (pids[i] < 0) die("fork");
        if (pids[i] == 0) {
            setpgid(0, i == 0 ? 0 : pids[0]);
            for (;;) pause();
        }
        // The parent calls setpgid() too, so that the group is set
        // whichever of the two runs first.
        setpgid(pids[i], pids[0]);
    }
    for (int i = 0; i < CHILDREN; i++) showProcess(pids[i]);

    printf("kill(-%d, SIGTERM):\n", (int) pids[0]);
    if (kill(-pids[0], SIGTERM) < 0) die("kill");
    for (int i = 0; i < CHILDREN; i++) {
        int status;
        pid_t pid = wait(&status);
        char name[32];
        snprintf(name, sizeof name, "  child %d", (int) pid);
        printStatus(name, status);
    }

    showTerminal("parent");
    if (setsid() < 0) printf("parent: setsid(): %s\n", strerror(errno));
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        if (setsid() < 0) die("setsid");
        printf("child: setsid(): PID %d, group %d, session %d\n",
               (int) getpid(), (int) getpgrp(), (int) getsid(0));
        showTerminal("child");
        exit(EXIT_SUCCESS);
    }
    waitpid(pid, NULL, 0);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 20_groups 20_groups.c ../lib/proc.c -I../lib
// ./20_groups
// columns: PID, parent, group, state, name
// parent: PID 28737, group 28737, session 28736
// 28738 28737 28738 S    ./20_groups
// 28739 28737 28738 S    ./20_groups
// 28740 28737 28738 S    ./20_groups
// kill(-28738, SIGTERM):
//   child 28740: status 0x000f, killed by signal 15 (Terminated: 15)
//   child 28739: status 0x000f, killed by signal 15 (Terminated: 15)
//   child 28738: status 0x000f, killed by signal 15 (Terminated: 15)
// parent: open("/dev/tty"): a terminal
// parent: setsid(): Operation not permitted
// child: setsid(): PID 28744, group 28744, session 28744
// child: open("/dev/tty"): Device not configured
//
// The shell made the parent the leader of a group, so setsid() fails
// in the parent. The session 28736 is the shell's. On Linux, the
// error for /dev/tty is "No such device or address" (ENXIO).
