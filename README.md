A process is a running program: its memory, its open files, its IDs and its place in a tree of parents and children, all kept by the kernel in one `struct task_struct`. Four system calls make and end processes. `fork()` copies the calling process, `execve()` replaces the program a process runs, `exit()` ends a process, and `wait()` lets the parent learn how a child ended. The shell starts every command with these four. `lib` holds `die()`, `printStatus()`, which decodes the status that `wait()` returns, and `showProcess()`, which prints what `ps` says about a process. 12 has a second program, `hello.c`, which `12_execv` runs.

01 to 23 run on macOS and Linux. 24 to 27 need Linux; on macOS they compile, print a message and exit (see [Linux in Docker](#linux-in-docker)). 18 runs until `exit` or Ctrl-D. 21 leaves a daemon running for 5 seconds. 09, 10, 11 and 20 run `ps`.

## How the four calls reach the kernel

```
fork()
└── SYSCALL_DEFINE0(fork)            kernel/fork.c:2862
    └── kernel_clone()               kernel/fork.c:2727
        ├── copy_process()           kernel/fork.c:2021
        │   ├── dup_task_struct()    kernel/fork.c:2142    a new struct task_struct
        │   ├── copy_files()         kernel/fork.c:2307    a copy of the descriptor table
        │   ├── copy_mm()            kernel/fork.c:2321    a copy of the memory map
        │   │   └── dup_mmap()       mm/mmap.c:1708        pages shared, copy-on-write
        │   ├── copy_thread()        arch/x86/kernel/process.c:244   the child's fork() returns 0
        │   └── alloc_pid()          kernel/fork.c:2337    a new process ID
        └── wake_up_new_task()       kernel/fork.c:2812

execve(path, argv, envp)
└── SYSCALL_DEFINE3(execve)          fs/exec.c:2032
    └── do_execveat_common()         fs/exec.c:1897        copy argv and envp
        └── bprm_execve()            fs/exec.c:1843
            └── search_binary_handler()   fs/exec.c:1760
                ├── load_elf_binary()     fs/binfmt_elf.c:829    a compiled program
                │   └── begin_new_exec()  fs/exec.c:1136    new memory, FD_CLOEXEC closed,
                │                                           handlers back to SIG_DFL
                └── load_script()         fs/binfmt_script.c:34  "#!": run the interpreter

exit(status)                         atexit() handlers and stdio flush first, in the C library
└── SYSCALL_DEFINE1(exit_group)      kernel/exit.c:1138    keeps status & 0xff
    └── do_group_exit()              kernel/exit.c:1104
        └── do_exit()                kernel/exit.c:906
            ├── exit_mm()            kernel/exit.c:974     memory freed
            ├── exit_files()         kernel/exit.c:981     descriptors closed
            └── exit_notify()        kernel/exit.c:748     zombie, SIGCHLD to the parent,
                                                           children to a new parent

waitpid(pid, &status, 0)
└── SYSCALL_DEFINE4(wait4)           kernel/exit.c:1916
    └── kernel_wait4()               kernel/exit.c:1857
        └── do_wait()                kernel/exit.c:1721    sleep until a child has news
            └── wait_task_zombie()   kernel/exit.c:1184    read the status,
                └── release_task()   kernel/exit.c:248     free the rest
```

`fork()` is `clone()` with no flags. `pthread_create()` is `clone()` with flags that share the memory, the files and the signal handlers (see 25). `system()`, `popen()` and `posix_spawn()` are made from the same calls in the C library. The states a process goes through, as `ps` and `/proc/PID/status` show them ([fs/proc/array.c:127](https://github.com/torvalds/linux/blob/v7.3/fs/proc/array.c#L127)):

```
fork() ──> R running <──────> S sleeping
            │      ^
    SIGSTOP │      │ SIGCONT
            v      │
           T stopped

any state ── exit() or a fatal signal ──> Z zombie ── parent's wait() ──> gone
```

All line numbers are for the Linux v7.3 release, [github.com/torvalds/linux/tree/v7.3](https://github.com/torvalds/linux/tree/v7.3), as in [05_Universal_File_IO](../05_Universal_File_IO). Each `.c` file lists the kernel code behind it at the top.

## The examples

| Example | What it shows | Where in the kernel |
| --- | --- | --- |
| [01_pid](01_pid) | Process ID, parent, process group, session | [kernel/sys.c:999](https://github.com/torvalds/linux/blob/v7.3/kernel/sys.c#L999), [kernel/pid.c:159](https://github.com/torvalds/linux/blob/v7.3/kernel/pid.c#L159) |
| [02_memlayout](02_memlayout) | Where the code, the data, the heap, the mappings and the stack are | [include/linux/mm_types.h:1304](https://github.com/torvalds/linux/blob/v7.3/include/linux/mm_types.h#L1304), [fs/binfmt_elf.c:1302](https://github.com/torvalds/linux/blob/v7.3/fs/binfmt_elf.c#L1302) |
| [03_environ](03_environ) | The environment: copied by `fork()`, never sent back to the parent | [fs/exec.c:1941](https://github.com/torvalds/linux/blob/v7.3/fs/exec.c#L1941), [fs/proc/base.c:987](https://github.com/torvalds/linux/blob/v7.3/fs/proc/base.c#L987) |
| [04_fork](04_fork) | `fork()` returns twice; two copies of the memory and of the stdio buffer | [kernel/fork.c:2021](https://github.com/torvalds/linux/blob/v7.3/kernel/fork.c#L2021), [arch/x86/kernel/process.c:244](https://github.com/torvalds/linux/blob/v7.3/arch/x86/kernel/process.c#L244) |
| [05_forkfiles](05_forkfiles) | A child shares the parent's open files and their offsets | [kernel/fork.c:1669](https://github.com/torvalds/linux/blob/v7.3/kernel/fork.c#L1669), [fs/file.c:383](https://github.com/torvalds/linux/blob/v7.3/fs/file.c#L383) |
| [06_cow](06_cow) | Copy-on-write: page faults copy the pages that the child writes | [mm/memory.c:1190](https://github.com/torvalds/linux/blob/v7.3/mm/memory.c#L1190), [mm/memory.c:3985](https://github.com/torvalds/linux/blob/v7.3/mm/memory.c#L3985) |
| [07_exit](07_exit) | `exit()`, `_exit()`, `atexit()`, and the 8-bit exit status | [kernel/exit.c:1138](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L1138), [kernel/exit.c:906](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L906) |
| [08_wait](08_wait) | `wait()`, `waitpid()` and the status: exited, killed, stopped, continued | [kernel/exit.c:1184](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L1184), [kernel/exit.c:1340](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L1340) |
| [09_zombie](09_zombie) | A child that has ended and that no one has waited for | [kernel/exit.c:760](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L760), [kernel/exit.c:248](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L248) |
| [10_orphan](10_orphan) | A child whose parent has ended gets process 1 as its parent | [kernel/exit.c:709](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L709), [kernel/exit.c:647](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L647) |
| [11_sigchld](11_sigchld) | `SIGCHLD`, `waitpid(WNOHANG)` in a handler, `SIG_IGN` | [kernel/signal.c:2241](https://github.com/torvalds/linux/blob/v7.3/kernel/signal.c#L2241), [kernel/signal.c:2306](https://github.com/torvalds/linux/blob/v7.3/kernel/signal.c#L2306) |
| [12_execv](12_execv) | `execv()` runs another program in the same process | [fs/exec.c:2032](https://github.com/torvalds/linux/blob/v7.3/fs/exec.c#L2032), [fs/exec.c:1136](https://github.com/torvalds/linux/blob/v7.3/fs/exec.c#L1136) |
| [13_execvariants](13_execvariants) | `execl()`, `execlp()`, `execle()`, `execv()`, `execvp()`, `execve()` | [fs/exec.c:2032](https://github.com/torvalds/linux/blob/v7.3/fs/exec.c#L2032) |
| [14_execkeeps](14_execkeeps) | What a process keeps across exec, and what it loses | [fs/exec.c:1201](https://github.com/torvalds/linux/blob/v7.3/fs/exec.c#L1201), [kernel/signal.c:526](https://github.com/torvalds/linux/blob/v7.3/kernel/signal.c#L526) |
| [15_shebang](15_shebang) | Scripts: the kernel reads the `#!` line | [fs/binfmt_script.c:34](https://github.com/torvalds/linux/blob/v7.3/fs/binfmt_script.c#L34) |
| [16_system](16_system) | `system()` made from `fork()`, `execl()` and `waitpid()` | [kernel/exit.c:1916](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L1916) |
| [17_popen](17_popen) | `popen()` made from `pipe()`, `fork()`, `dup2()` and `execl()` | [fs/pipe.c:1142](https://github.com/torvalds/linux/blob/v7.3/fs/pipe.c#L1142), [fs/file.c:1462](https://github.com/torvalds/linux/blob/v7.3/fs/file.c#L1462) |
| [18_shell](18_shell) | A small shell: pipes, `<`, `>`, `>>`, `&`, `cd`, `exit`, `$?` | [kernel/fork.c:2862](https://github.com/torvalds/linux/blob/v7.3/kernel/fork.c#L2862), [fs/exec.c:2032](https://github.com/torvalds/linux/blob/v7.3/fs/exec.c#L2032) |
| [19_spawn](19_spawn) | `posix_spawn()`: file actions, and no page tables to copy | [kernel/fork.c:1591](https://github.com/torvalds/linux/blob/v7.3/kernel/fork.c#L1591), [kernel/fork.c:1445](https://github.com/torvalds/linux/blob/v7.3/kernel/fork.c#L1445) |
| [20_groups](20_groups) | Process groups, `kill()` of a group, `setsid()` and the terminal | [kernel/sys.c:1114](https://github.com/torvalds/linux/blob/v7.3/kernel/sys.c#L1114), [kernel/sys.c:1268](https://github.com/torvalds/linux/blob/v7.3/kernel/sys.c#L1268) |
| [21_daemon](21_daemon) | A daemon: two forks, `setsid()`, no terminal | [kernel/sys.c:1268](https://github.com/torvalds/linux/blob/v7.3/kernel/sys.c#L1268), [drivers/tty/tty_jobctrl.c:132](https://github.com/torvalds/linux/blob/v7.3/drivers/tty/tty_jobctrl.c#L132) |
| [22_rlimit](22_rlimit) | Limits on CPU time, open files and file size; kept across exec | [kernel/sys.c:1794](https://github.com/torvalds/linux/blob/v7.3/kernel/sys.c#L1794), [kernel/time/posix-cpu-timers.c:1049](https://github.com/torvalds/linux/blob/v7.3/kernel/time/posix-cpu-timers.c#L1049) |
| [23_time](23_time) | A `time` command: `wait4()` and `struct rusage` | [kernel/exit.c:1273](https://github.com/torvalds/linux/blob/v7.3/kernel/exit.c#L1273), [kernel/sys.c:1846](https://github.com/torvalds/linux/blob/v7.3/kernel/sys.c#L1846) |
| [24_procstates](24_procstates) (Linux) | R, S, T and Z in `/proc/PID/status` | [fs/proc/array.c:127](https://github.com/torvalds/linux/blob/v7.3/fs/proc/array.c#L127), [include/linux/sched.h:107](https://github.com/torvalds/linux/blob/v7.3/include/linux/sched.h#L107) |
| [25_clone](25_clone) (Linux) | `clone()`: from a copy like `fork()` to a thread, flag by flag | [kernel/fork.c:2907](https://github.com/torvalds/linux/blob/v7.3/kernel/fork.c#L2907), [kernel/fork.c:2397](https://github.com/torvalds/linux/blob/v7.3/kernel/fork.c#L2397) |
| [26_pidfd](26_pidfd) (Linux) | A process as a file descriptor: `poll()`, signal and wait through it | [kernel/pid.c:697](https://github.com/torvalds/linux/blob/v7.3/kernel/pid.c#L697), [fs/pidfs.c:306](https://github.com/torvalds/linux/blob/v7.3/fs/pidfs.c#L306) |
| [27_fexecve](27_fexecve) (Linux) | Run a program from a file in memory with `fexecve()` | [fs/exec.c:2042](https://github.com/torvalds/linux/blob/v7.3/fs/exec.c#L2042), [mm/memfd.c:503](https://github.com/torvalds/linux/blob/v7.3/mm/memfd.c#L503) |

Each example compiles with the command at the end of its `.c` file, for example:

```
cd 04_fork
gcc -o 04_fork 04_fork.c ../lib/proc.c -I../lib
./04_fork
```

12 needs two programs:

```
cd 12_execv
gcc -o hello hello.c
gcc -o 12_execv 12_execv.c
./12_execv
```

## Linux in Docker

Docker Desktop on a Mac runs a real Linux kernel, so 24 to 27 work in a container. From this folder:

```
docker run --rm -it -v "$PWD":/src -w /src gcc:14 bash
cd 25_clone
gcc -o 25_clone 25_clone.c ../lib/proc.c -I../lib
./25_clone
```

The folder is shared with the container, so a program compiled there is a Linux program that replaces the macOS one of the same name; compile it again on the Mac to run it there. `-it` gives the container a terminal, which 18 and 20 use. In the container, process 1 is that `bash`, so in 10 the orphan's new parent is `bash`. The `gcc:14` image has `ps`.

```
.
├── 01_pid
│   └── 01_pid.c
├── 02_memlayout
│   └── 02_memlayout.c
├── 03_environ
│   └── 03_environ.c
├── 04_fork
│   └── 04_fork.c
├── 05_forkfiles
│   └── 05_forkfiles.c
├── 06_cow
│   └── 06_cow.c
├── 07_exit
│   └── 07_exit.c
├── 08_wait
│   └── 08_wait.c
├── 09_zombie
│   └── 09_zombie.c
├── 10_orphan
│   └── 10_orphan.c
├── 11_sigchld
│   └── 11_sigchld.c
├── 12_execv
│   ├── 12_execv.c
│   └── hello.c
├── 13_execvariants
│   └── 13_execvariants.c
├── 14_execkeeps
│   └── 14_execkeeps.c
├── 15_shebang
│   └── 15_shebang.c
├── 16_system
│   └── 16_system.c
├── 17_popen
│   └── 17_popen.c
├── 18_shell
│   └── 18_shell.c
├── 19_spawn
│   └── 19_spawn.c
├── 20_groups
│   └── 20_groups.c
├── 21_daemon
│   └── 21_daemon.c
├── 22_rlimit
│   └── 22_rlimit.c
├── 23_time
│   └── 23_time.c
├── 24_procstates
│   └── 24_procstates.c
├── 25_clone
│   └── 25_clone.c
├── 26_pidfd
│   └── 26_pidfd.c
├── 27_fexecve
│   └── 27_fexecve.c
└── lib
    ├── proc.c
    └── proc.h
```
