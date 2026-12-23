//----------------------------------------------------------------------
// 12_execv.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// In the Linux kernel (v7.3):
//   fs/exec.c:2032        SYSCALL_DEFINE3(execve): execv() in the C
//                         library calls it with the current environment.
//   fs/exec.c:1897        do_execveat_common(): opens the program file
//   fs/exec.c:1945        and copies the argument strings (and the
//   fs/exec.c:1941        environment) out of the old program's memory.
//   fs/exec.c:1843        bprm_execve() -> exec_binprm() ->
//   fs/exec.c:1760        search_binary_handler(): asks each known format
//   fs/exec.c:1779        to load the file: ELF programs
//   fs/binfmt_elf.c:829   (load_elf_binary()), scripts that start with #!
//                         (see 15_shebang), and others.
//   fs/exec.c:1136        begin_new_exec(): the point of no return.
//   fs/exec.c:1221        exec_mmap() drops all the old memory: code,
//                         data, heap and stack. The struct task_struct
//                         stays, and with it the process ID.
//   fs/binfmt_elf.c:1376  START_THREAD(): the process goes on at the
//                         entry point of the new program.

//----------------------------------------------------------------------

// Main function: Replace the program that this process runs with the
// program ./hello, and pass it three arguments. execv() does not make
// a new process: the process ID stays the same, but the code, the
// variables and the stack of 12_execv are gone. So execv() returns only
// if it fails, and only then does the last printf() run. The first
// argument names another program to run instead of ./hello.
int main(int argc, char *argv[]) {
    const char *path = argc > 1 ? argv[1] : "./hello";
    printf("12_execv: PID %d, parent %d\n", (int) getpid(), (int) getppid());

    // The stdio buffer is in the memory that execv() throws away. When
    // standard output is a file or a pipe, the line above is still in
    // it: write it out now, or it is lost.
    fflush(stdout);

    // By custom argv[0] is the program's name, but it can be any string.
    // The list ends with NULL.
    char *args[] = { "hello", "Hello", "exec", "world", NULL };
    execv(path, args);

    perror("execv");
    printf("back in 12_execv: execv() failed\n");
    return EXIT_FAILURE;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o hello hello.c
// gcc -o 12_execv 12_execv.c
// ./12_execv
// 12_execv: PID 26740, parent 26739
// hello:    PID 26740, parent 26739
// hello:    argv[0] = "hello"
// hello:    argv[1] = "Hello"
// hello:    argv[2] = "exec"
// hello:    argv[3] = "world"
// ./12_execv ./nothere
// 12_execv: PID 26741, parent 26739
// execv: No such file or directory
// back in 12_execv: execv() failed
//
// Without the fflush() call, ./12_execv | cat loses the first line.
