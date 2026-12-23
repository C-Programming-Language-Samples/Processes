//----------------------------------------------------------------------
// 06_cow.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include "proc.h"

#define SIZE (256L * 1024 * 1024)

// In the Linux kernel (v7.3):
//   mm/mmap.c:1708        dup_mmap(): fork() copies the list of memory
//   mm/mmap.c:1819        regions and, with copy_page_range(), the page
//   mm/memory.c:1589      tables, but not the pages.
//   mm/memory.c:1190      For a private writable region, it marks each
//                         page read-only in both processes.
//   mm/memory.c:6514      handle_pte_fault(): the first write to such a
//   mm/memory.c:4380      page is a page fault, and do_wp_page() calls
//   mm/memory.c:3985      wp_page_copy(): it copies the page and makes the
//                         copy writable for the process that wrote.
//   mm/memory.c:4458      A page that only one process still uses is
//                         made writable again with no copy.
//   kernel/sys.c:1846     getrusage(): ru_minflt counts the page faults
//                         that did not have to read from disk.

//----------------------------------------------------------------------

// Return the number of page faults of this process so far.
static long faults(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) < 0) die("getrusage");
    return ru.ru_minflt;
}

// Return the time in milliseconds from a fixed point.
static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

//----------------------------------------------------------------------

// Main function: Show copy-on-write. Fill 256 MiB of memory, then
// fork(). fork() is much faster than copying the memory, because it
// does not copy it: parent and child share every page. The child then
// reads one byte of every page and writes one byte to every page. Each
// first write is a page fault that makes the child's own copy of one
// page. On Linux the reads cost almost nothing, because fork() copied
// the page tables and the shared pages are already mapped. macOS maps
// them only on first use, so there the reads are page faults too, but
// faster ones, because they copy nothing.
int main(void) {
    long pageSize = sysconf(_SC_PAGESIZE);
    long pages = SIZE / pageSize;
    char *mem = malloc(SIZE);
    char *copy = malloc(SIZE);
    if (mem == NULL || copy == NULL) die("malloc");
    memset(mem, 1, SIZE);   // every page is now in memory
    memset(copy, 0, SIZE);

    double t = now();
    memcpy(copy, mem, SIZE);
    t = now() - t;
    printf("memcpy() of %ld MiB:  %7.2f ms (copy[0] = %d)\n",
           SIZE >> 20, t, copy[0]);
    free(copy);
    fflush(stdout);

    t = now();
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        long f = faults();
        double t0 = now();
        long sum = 0;
        for (long i = 0; i < SIZE; i += pageSize) sum += mem[i];
        long readFaults = faults() - f;
        double readTime = now() - t0;

        f = faults();
        t0 = now();
        for (long i = 0; i < SIZE; i += pageSize) mem[i] = 2;
        long writeFaults = faults() - f;
        double writeTime = now() - t0;

        printf("child: read 1 byte of %ld pages: %6ld page faults, "
               "%7.2f ms (sum %ld)\n", pages, readFaults, readTime, sum);
        printf("child: write 1 byte to %ld pages: %6ld page faults, "
               "%7.2f ms\n", pages, writeFaults, writeTime);
        exit(EXIT_SUCCESS);
    }
    double forkTime = now() - t;
    waitpid(pid, NULL, 0);
    printf("fork() with %ld MiB:  %7.2f ms\n", SIZE >> 20, forkTime);
    printf("parent: mem[0] = %d, the child wrote 2 into its own copy\n",
           mem[0]);
    free(mem);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -O2 -o 06_cow 06_cow.c ../lib/proc.c -I../lib
// ./06_cow
// memcpy() of 256 MiB:    22.96 ms (copy[0] = 1)
// child: read 1 byte of 16384 pages:  16384 page faults,   12.98 ms (sum 16384)
// child: write 1 byte to 16384 pages:  16384 page faults,   49.53 ms
// fork() with 256 MiB:     0.60 ms
// parent: mem[0] = 1, the child wrote 2 into its own copy
//
// This is on macOS, with 16 KiB pages. On Linux, with 4 KiB pages:
// memcpy() of 256 MiB:   168.97 ms (copy[0] = 1)
// child: read 1 byte of 65536 pages:    641 page faults,    1.08 ms (sum 65536)
// child: write 1 byte to 65536 pages:  65536 page faults,  121.72 ms
// fork() with 256 MiB:     1.03 ms
// parent: mem[0] = 1, the child wrote 2 into its own copy
//
// The times change from run to run.
