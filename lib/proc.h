//----------------------------------------------------------------------
// proc.h
//----------------------------------------------------------------------

#ifndef PROC_H
#define PROC_H

#include <sys/types.h>

// Helpers for programs that make and watch processes.

// Print msg and the error in errno to standard error, then exit.
void die(const char *msg);

// Print the status that wait() or waitpid() returned, first as a
// number and then in words, for example
//   child 1: status 0x2a00, exited with status 42
//   child 2: status 0x0009, killed by signal 9 (Killed)
// The kernel packs the status in 16 bits: the exit status in bits 8 to
// 15, or the number of the signal that killed the process in bits 0 to
// 6, with bit 7 set if it left a core dump. The W... macros in
// <sys/wait.h> take these bits apart.
void printStatus(const char *msg, int status);

// Print one line about process pid as the ps command sees it: process
// ID, parent ID, process group, state and name. Print "(no process)"
// if there is no process pid. ps runs as a child process, made with
// fork() and execlp() (see 04_fork and 12_execv).
void showProcess(pid_t pid);

#endif
