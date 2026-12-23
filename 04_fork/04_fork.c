//----------------------------------------------------------------------
// 04_fork.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

// In the Linux kernel (v7.3):
//   kernel/fork.c:2862    SYSCALL_DEFINE0(fork) calls kernel_clone()
//   kernel/fork.c:2727    with no flags, so the child shares nothing:
//   kernel/fork.c:2021    copy_process() makes the child.
//   kernel/fork.c:2142    dup_task_struct(): a copy of the parent's
//                         struct task_struct.
//   kernel/fork.c:2307    copy_files(): a copy of the descriptor table
//                         (see 05_forkfiles).
//   kernel/fork.c:2321    copy_mm() -> dup_mm() (line 1527) ->
//   mm/mmap.c:1708        dup_mmap(): a copy of the memory map. The pages
//                         themselves are shared until one process writes
//                         to them (see 06_cow).
//   kernel/fork.c:2337    alloc_pid(): the child's new process ID.
//   kernel/fork.c:2480    p->real_parent = current: the caller is the
//                         parent.
//   kernel/fork.c:2812    wake_up_new_task(): the child can now run.
//   arch/x86/kernel/process.c:244   copy_thread(): the child's copy of
//   arch/arm64/kernel/process.c:436 the registers gets 0 as the return
//                         value. The parent's fork() returns the child's
//                         process ID.

int global = 1;

//----------------------------------------------------------------------

// Main function: Call fork() once and see it return twice, once in the
// parent and once in the new child process. Both go on from the same
// point in the same program, with the same variables at the same
// addresses, but in two copies of the memory: a change in one process
// is not seen in the other. Last, show that a stdio buffer is part of
// that memory too, so text not yet written out is copied as well.
int main(void) {
    int local = 10;
    printf("before fork(): process %d\n", (int) getpid());
    fflush(stdout);  // empty the buffer, or both processes print it

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        // Only the child gets here: fork() returned 0.
        global = 2;
        local = 20;
        printf("child:  fork() returned %d; I am %d, my parent is %d\n",
               (int) pid, (int) getpid(), (int) getppid());
        printf("child:  global = %d at %p, local = %d at %p\n",
               global, (void *) &global, local, (void *) &local);
        exit(EXIT_SUCCESS);
    }

    // Only the parent gets here: fork() returned the child's ID. Which
    // of the two prints first is up to the scheduler, so wait.
    waitpid(pid, NULL, 0);
    printf("parent: fork() returned %d; I am %d\n",
           (int) pid, (int) getpid());
    printf("parent: global = %d at %p, local = %d at %p\n",
           global, (void *) &global, local, (void *) &local);
    fflush(stdout);

    // This text stays in the stdout buffer: there is no newline, and
    // nothing calls fflush(). fork() copies the buffer, so the text
    // comes out twice, once from each process when it exits. When
    // standard output is a file or a pipe, stdio keeps whole lines in
    // the buffer too, until it is full (see ../../05_Universal_File_IO/
    // 03_buffering): without the fflush() calls above, ./04_fork | cat
    // prints the parent's lines twice.
    printf("[text in the buffer at fork() time] ");
    pid = fork();
    if (pid < 0) die("fork");
    printf("%s\n", pid == 0 ? "child" : "parent");
    if (pid > 0) waitpid(pid, NULL, 0);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 04_fork 04_fork.c ../lib/proc.c -I../lib
// ./04_fork
// before fork(): process 25635
// child:  fork() returned 0; I am 25636, my parent is 25635
// child:  global = 2 at 0x1007dc000, local = 20 at 0x16f62a4c8
// parent: fork() returned 25636; I am 25635
// parent: global = 1 at 0x1007dc000, local = 10 at 0x16f62a4c8
// [text in the buffer at fork() time] parent
// [text in the buffer at fork() time] child
//
// The last two lines can come in either order.
