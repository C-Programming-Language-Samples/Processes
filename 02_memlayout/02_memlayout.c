//----------------------------------------------------------------------
// 02_memlayout.c
//----------------------------------------------------------------------

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_REGIONS 16

// In the Linux kernel (v7.3):
//   include/linux/mm_types.h:1175  struct mm_struct: the memory of one
//                         process. Lines 1304 to 1306 hold where its parts
//                         start and end: start_code, end_code,
//                         start_data, end_data, start_brk, brk,
//                         start_stack, arg_start, env_start.
//   fs/binfmt_elf.c:829   load_elf_binary(): maps the program file into
//   fs/binfmt_elf.c:1302  memory and sets start_code to start_stack, then
//   fs/binfmt_elf.c:1340  puts the heap (start_brk) at a random distance
//                         after the data.
//   fs/binfmt_elf.c:165   create_elf_tables(): copies the argument and
//   fs/binfmt_elf.c:328   environment strings to the top of the stack and
//   fs/binfmt_elf.c:343   sets arg_start and env_start.
//   fs/binfmt_elf.c:1021  Each run gets new random addresses, unless
//                         /proc/sys/kernel/randomize_va_space is 0.
//   fs/proc/base.c:3310   /proc/PID/maps lists the regions of a process.

extern char **environ;

int initialized = 42;               // data: has a value in the program file
int uninitialized;                  // bss: set to 0 when the program starts
const char readOnly[] = "constant"; // read-only data, next to the code

struct region {
    const void *address;
    const char *name;
};

static struct region regions[MAX_REGIONS];
static int count = 0;

//----------------------------------------------------------------------

// Remember that name is at address.
static void add(const void *address, const char *name) {
    regions[count].address = address;
    regions[count].name = name;
    count++;
}

// Compare two regions by address, for qsort().
static int byAddress(const void *a, const void *b) {
    uintptr_t x = (uintptr_t) ((const struct region *) a)->address;
    uintptr_t y = (uintptr_t) ((const struct region *) b)->address;
    return (x > y) - (x < y);
}

//----------------------------------------------------------------------

// Main function: Print where the parts of a running program are in its
// memory, from the lowest address to the highest: the code and the
// constants, the global variables, the heap that malloc() uses, the
// mappings for large blocks and shared libraries, the stack with the
// local variables, and at the top the argument and environment
// strings. Each process has memory of its own: the same address in two
// processes holds two different values (see 04_fork).
int main(int argc, char *argv[]) {
    int local = 7;
    char *small = malloc(64);
    char *large = malloc(16 * 1024 * 1024);
    if (small == NULL || large == NULL) {
        perror("malloc");
        return EXIT_FAILURE;
    }

    add((const void *) main, "code: main()");
    add(readOnly, "read-only data: readOnly[]");
    add(&initialized, "data: initialized");
    add(&uninitialized, "bss: uninitialized");
    add(small, "heap: malloc(64)");
    add(large, "malloc(16 MiB): a mapping of its own");
    add(&local, "stack: local");
    add(argv[0], "argument string: argv[0]");
    if (environ[0] != NULL) {
        add(environ[0], "environment string: environ[0]");
    }
    qsort(regions, (size_t) count, sizeof regions[0], byAddress);

    printf("%d arguments, process memory from low to high:\n", argc);
    for (int i = 0; i < count; i++) {
        printf("  %#14lx  %s\n",
               (unsigned long) (uintptr_t) regions[i].address,
               regions[i].name);
    }
    free(large);
    free(small);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 02_memlayout 02_memlayout.c
// ./02_memlayout
// 1 arguments, process memory from low to high:
//      0x1043885e8  code: main()
//      0x1043888c0  read-only data: readOnly[]
//      0x104390000  data: initialized
//      0x10439010c  bss: uninitialized
//      0x13be05d80  heap: malloc(64)
//      0x13c800000  malloc(16 MiB): a mapping of its own
//      0x16ba7645c  stack: local
//      0x16ba76d70  argument string: argv[0]
//      0x16ba76d7f  environment string: environ[0]
//
// The same program on Linux, run twice:
// 1 arguments, process memory from low to high:
//         0x4008a4  code: main()
//         0x400ac0  read-only data: readOnly[]
//         0x420050  data: initialized
//         0x420068  bss: uninitialized
//        0x21412a0  heap: malloc(64)
//   0xffff81acf010  malloc(16 MiB): a mapping of its own
//   0xffffcb23e894  stack: local
//   0xffffcb23ed28  argument string: argv[0]
//   0xffffcb23ed2d  environment string: environ[0]
// 1 arguments, process memory from low to high:
//         0x4008a4  code: main()
//         0x400ac0  read-only data: readOnly[]
//         0x420050  data: initialized
//         0x420068  bss: uninitialized
//       0x1f0762a0  heap: malloc(64)
//   0xffff9c65f010  malloc(16 MiB): a mapping of its own
//   0xffffe3342974  stack: local
//   0xffffe3342d28  argument string: argv[0]
//   0xffffe3342d2d  environment string: environ[0]
//
// The order is the same on both systems. The heap, the mappings and
// the stack move from run to run. On macOS the code moves too; on
// Linux it moves only if gcc makes a position-independent program
// (gcc -fPIE -pie), which many Linux systems do by default. The memory
// map of a running process on Linux lists the same regions, with the
// shared libraries among the mappings:
// cat /proc/self/maps
