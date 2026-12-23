//----------------------------------------------------------------------
// 05_forkfiles.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "proc.h"

#define LINES 3

// In the Linux kernel (v7.3):
//   kernel/fork.c:1669    copy_files(): unless CLONE_FILES is given (see
//                         25_clone), the child gets a table of its own:
//   fs/file.c:383         dup_fd() copies the parent's table of
//   fs/file.c:458         struct file pointers, and get_file() counts
//                         one more user of each struct file. Both tables
//                         now point at the same open files.
//   include/linux/fs.h:1255  struct file: one open file, with its offset
//                         f_pos (line 1277). Two processes that share it
//                         share the offset.

//----------------------------------------------------------------------

// Print the contents of the file path.
static void showFile(const char *path) {
    FILE *f = fopen(path, "r");
    if (f == NULL) die(path);
    char line[128];
    while (fgets(line, sizeof line, f) != NULL) printf("  | %s", line);
    fclose(f);
}

//----------------------------------------------------------------------

// Write LINES lines that start with who to fd, one at a time, with a
// short pause after each, so that two processes take turns.
static void writeLines(int fd, const char *who) {
    char line[64];
    for (int i = 1; i <= LINES; i++) {
        int n = snprintf(line, sizeof line, "%s line %d\n", who, i);
        if (write(fd, line, (size_t) n) != n) die("write");
        usleep(10000);
    }
}

//----------------------------------------------------------------------

// Let a parent and a child write lines to the file path at the same
// time. With shared, the parent opens the file before fork() and the
// child uses the descriptor it inherits; otherwise each process opens
// the file after fork().
static void run(const char *path, bool shared) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die(path);
    if (!shared) close(fd);

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (!shared) {
        fd = open(path, O_WRONLY);  // in both processes: two offsets
        if (fd < 0) die(path);
    }
    writeLines(fd, pid == 0 ? "child " : "parent");
    if (pid == 0) exit(EXIT_SUCCESS);
    waitpid(pid, NULL, 0);
    printf("offset in the parent after both wrote: %lld\n",
           (long long) lseek(fd, 0, SEEK_CUR));
    close(fd);
    showFile(path);
}

//----------------------------------------------------------------------

// Main function: Show that fork() copies the table of file descriptors
// but not the open files that they point to. A descriptor that the
// child inherits points at the same open file, with the same offset,
// so lines written by parent and child follow one another. Files
// opened after fork() have an offset each, and the two processes write
// over each other's lines.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }
    printf("opened before fork(), one offset:\n");
    fflush(stdout);
    run(argv[1], true);
    printf("opened after fork(), two offsets:\n");
    fflush(stdout);
    run(argv[1], false);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 05_forkfiles 05_forkfiles.c ../lib/proc.c -I../lib
// ./05_forkfiles out.txt
// opened before fork(), one offset:
// offset in the parent after both wrote: 84
//   | parent line 1
//   | child  line 1
//   | child  line 2
//   | parent line 2
//   | child  line 3
//   | parent line 3
// opened after fork(), two offsets:
// offset in the parent after both wrote: 42
//   | child  line 1
//   | parent line 2
//   | parent line 3
//
// With one offset, all 6 lines of 14 bytes are in the file: each
// write() goes after the last one, whoever made it. With two offsets,
// both processes write lines 1, 2 and 3 at bytes 0, 14 and 28, so each
// line is there only once, from whichever process wrote it last. The
// order of the lines changes from run to run.
