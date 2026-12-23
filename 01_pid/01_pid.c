//----------------------------------------------------------------------
// 01_pid.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <unistd.h>

// In the Linux kernel (v7.3):
//   include/linux/sched.h:835   struct task_struct: the kernel's record
//                         of one thread of a running program. It holds
//                         the IDs pid and tgid (line 1080), the parent
//                         real_parent (line 1094), the memory mm (line
//                         980), the open files (line 1207) and the signal
//                         handlers (line 1219).
//   kernel/sys.c:999      SYSCALL_DEFINE0(getpid) returns the tgid, the
//                         ID of the thread group. User space calls this
//                         the process ID.
//   kernel/sys.c:1016     SYSCALL_DEFINE0(getppid) returns the tgid of
//                         current->real_parent.
//   kernel/sys.c:1222     getpgrp(): the process group, and
//   kernel/sys.c:1229     getsid(): the session (see 20_groups).
//   kernel/pid.c:159      alloc_pid(): gives a new process the next free
//   kernel/pid.c:262      number, counting up and starting again at 300
//                         after pid_max.

//----------------------------------------------------------------------

// Main function: Print the IDs the kernel keeps for this process. The
// process ID is new each time the program runs. The parent is the
// process that started it, here the shell, so the parent ID stays the
// same from run to run.
int main(void) {
    printf("process ID        getpid():  %d\n", (int) getpid());
    printf("parent process ID getppid(): %d\n", (int) getppid());
    printf("process group ID  getpgrp(): %d\n", (int) getpgrp());
    printf("session ID        getsid(0): %d\n", (int) getsid(0));
    printf("user ID           getuid():  %d\n", (int) getuid());
    printf("group ID          getgid():  %d\n", (int) getgid());
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 01_pid 01_pid.c
// ./01_pid
// process ID        getpid():  26659
// parent process ID getppid(): 26658
// process group ID  getpgrp(): 26659
// session ID        getsid(0): 26658
// user ID           getuid():  501
// group ID          getgid():  20
// ./01_pid
// process ID        getpid():  26660
// parent process ID getppid(): 26658
// process group ID  getpgrp(): 26660
// session ID        getsid(0): 26658
// user ID           getuid():  501
// group ID          getgid():  20
// echo $$
// 26658
//
// $$ is the shell's own process ID: the shell is the parent. The shell
// puts each command in a process group of its own, with the command's
// process ID as the group ID. The session is the one that the shell
// leads in this terminal window (see 20_groups).
