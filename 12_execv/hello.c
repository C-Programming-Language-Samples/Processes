//----------------------------------------------------------------------
// hello.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <unistd.h>

//----------------------------------------------------------------------

// Main function: Print the process ID, the parent's process ID and the
// arguments. 12_execv runs this program with execv(), in its own
// process, so the IDs are those that 12_execv printed.
int main(int argc, char *argv[]) {
    printf("hello:    PID %d, parent %d\n", (int) getpid(), (int) getppid());
    for (int i = 0; i < argc; i++) {
        printf("hello:    argv[%d] = \"%s\"\n", i, argv[i]);
    }
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o hello hello.c
// ./hello a b
// hello:    PID 26742, parent 26739
// hello:    argv[0] = "./hello"
// hello:    argv[1] = "a"
// hello:    argv[2] = "b"
//
// Run on its own, it gets a new process ID from the shell, and argv[0]
// is the name typed in the shell. See ./12_execv.
