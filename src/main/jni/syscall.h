#pragma once
// ─── Direct Linux Syscall Layer ───────────────────────────────────────────────
// Replaces libc wrappers (fopen, read, mprotect, mmap, kill, …) with raw
// SVC/SWINT kernel invocations so anti-cheat hooks on libc are bypassed.
//
// Supported ABIs: arm64-v8a (primary), armeabi-v7a (fallback)
// ─────────────────────────────────────────────────────────────────────────────

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <time.h>

// ─── Syscall numbers ──────────────────────────────────────────────────────────
#if defined(__aarch64__)
  #define __SC_read           63
  #define __SC_write          64
  #define __SC_openat         56
  #define __SC_close          57
  #define __SC_lseek          62
  #define __SC_mmap          222
  #define __SC_mprotect      226
  #define __SC_munmap        215
  #define __SC_mremap        216
  #define __SC_madvise       233
  #define __SC_kill          129
  #define __SC_getpid        172
  #define __SC_getdents64     61
  #define __SC_ptrace        117
  // ── new additions ──
  #define __SC_mknodat        33   // mkfifo via mknodat(AT_FDCWD,path,S_IFIFO|mode,0)
  #define __SC_mkdirat        34
  #define __SC_unlinkat       35
  #define __SC_renameat       38
  #define __SC_pipe2          59 
  #define __SC_fstat          80
  #define __SC_shutdown       48
  #define __SC_gettid        178
  #define __SC_clock_gettime 113
  #define __SC_nanosleep     101

// ─── ARM64 raw syscall (up to 6 args) ────────────────────────────────────────
static __always_inline long __sc(long nr,
                                  long a1=0, long a2=0, long a3=0,
                                  long a4=0, long a5=0, long a6=0) {
    register long _nr  __asm__("x8") = nr;
    register long _a1  __asm__("x0") = a1;
    register long _a2  __asm__("x1") = a2;
    register long _a3  __asm__("x2") = a3;
    register long _a4  __asm__("x3") = a4;
    register long _a5  __asm__("x4") = a5;
    register long _a6  __asm__("x5") = a6;
    __asm__ __volatile__ (
        "svc #0"
        : "+r"(_a1)
        : "r"(_nr), "r"(_a2), "r"(_a3), "r"(_a4), "r"(_a5), "r"(_a6)
        : "memory", "cc"
    );
    return _a1;
}

#elif defined(__arm__)
  #define __SC_read           3
  #define __SC_write          4
  #define __SC_openat       322
  #define __SC_close          6
  #define __SC_lseek         19
  #define __SC_mmap2        192
  #define __SC_mprotect     125
  #define __SC_munmap        91
  #define __SC_mremap       163
  #define __SC_madvise      220
  #define __SC_kill          37
  #define __SC_getpid        20
  #define __SC_getdents64   217
  #define __SC_ptrace        26
  // ── new additions ──
  #define __SC_mknodat      324
  #define __SC_mkdirat      323
  #define __SC_unlinkat     328
  #define __SC_renameat     329
  #define __SC_pipe2        359
  #define __SC_fstat64      197
  #define __SC_shutdown     293
  #define __SC_gettid       224
  #define __SC_clock_gettime 263
  #define __SC_nanosleep     162

static __always_inline long __sc(long nr,
                                  long a1=0, long a2=0, long a3=0,
                                  long a4=0, long a5=0, long a6=0) {
    register long _nr  __asm__("r7") = nr;
    register long _a1  __asm__("r0") = a1;
    register long _a2  __asm__("r1") = a2;
    register long _a3  __asm__("r2") = a3;
    register long _a4  __asm__("r3") = a4;
    register long _a5  __asm__("r4") = a5;
    register long _a6  __asm__("r5") = a6;
    __asm__ __volatile__ (
        "swi #0"
        : "+r"(_a1)
        : "r"(_nr), "r"(_a2), "r"(_a3), "r"(_a4), "r"(_a5), "r"(_a6)
        : "memory", "cc"
    );
    return _a1;
}
#else
  #error "syscall.h: unsupported ABI"
#endif

// ─── errno helper ─────────────────────────────────────────────────────────────
static inline bool __sc_err(long r) { return (unsigned long)r > (unsigned long)-4096UL; }

// ─── File I/O ─────────────────────────────────────────────────────────────────
static inline int sc_open(const char* path, int flags, int mode = 0) {
#if defined(__aarch64__)
    return (int)__sc(__SC_openat, AT_FDCWD, (long)path, flags, mode);
#else
    return (int)__sc(__SC_openat, AT_FDCWD, (long)path, flags, mode);
#endif
}

static inline ssize_t sc_read(int fd, void* buf, size_t count) {
    return (ssize_t)__sc(__SC_read, fd, (long)buf, (long)count);
}

static inline ssize_t sc_write(int fd, const void* buf, size_t count) {
    return (ssize_t)__sc(__SC_write, fd, (long)buf, (long)count);
}

static inline int sc_close(int fd) {
    return (int)__sc(__SC_close, fd);
}

static inline off_t sc_lseek(int fd, off_t offset, int whence) {
    return (off_t)__sc(__SC_lseek, fd, (long)offset, whence);
}

// ─── Memory ───────────────────────────────────────────────────────────────────
static inline void* sc_mmap(void* addr, size_t len, int prot, int flags, int fd, off_t off) {
#if defined(__aarch64__)
    return (void*)__sc(__SC_mmap, (long)addr, (long)len, prot, flags, fd, (long)off);
#else
    return (void*)__sc(__SC_mmap2, (long)addr, (long)len, prot, flags, fd, (long)(off >> 12));
#endif
}

static inline int sc_mprotect(void* addr, size_t len, int prot) {
    return (int)__sc(__SC_mprotect, (long)addr, (long)len, prot);
}

static inline int sc_munmap(void* addr, size_t len) {
    return (int)__sc(__SC_munmap, (long)addr, (long)len);
}

static inline void* sc_mremap(void* old_addr, size_t old_size, size_t new_size,
                               int flags, void* new_addr = nullptr) {
    return (void*)__sc(__SC_mremap, (long)old_addr, (long)old_size,
                       (long)new_size, flags, (long)new_addr);
}

static inline int sc_madvise(void* addr, size_t len, int advice) {
    return (int)__sc(__SC_madvise, (long)addr, (long)len, advice);
}

// ─── Process ──────────────────────────────────────────────────────────────────
static inline pid_t sc_getpid() { 
    return (pid_t)__sc(__SC_getpid);
}

static inline int sc_kill(pid_t pid, int sig) {
    return (int)__sc(__SC_kill, (long)pid, sig);
}

static inline pid_t sc_gettid() {
    return (pid_t)__sc(__SC_gettid);
}

// ─── Directory (getdents64) ───────────────────────────────────────────────────
struct sc_dirent64 {
    uint64_t d_ino;
    int64_t  d_off;
    uint16_t d_reclen;
    uint8_t  d_type;
    char     d_name[256];
};

static inline long sc_getdents64(int fd, void* buf, size_t count) {
    return __sc(__SC_getdents64, fd, (long)buf, (long)count);
}

// ─── Filesystem helpers ───────────────────────────────────────────────────────

// mkdir: arm64 uses mkdirat(AT_FDCWD, path, mode)
static inline int sc_mkdir(const char* path, mode_t mode) {
#if defined(__aarch64__)
    return (int)__sc(__SC_mkdirat, AT_FDCWD, (long)path, (long)mode);
#else
    return (int)__sc(__SC_mkdirat, AT_FDCWD, (long)path, (long)mode);
#endif
}

// mkfifo: uses mknodat(AT_FDCWD, path, S_IFIFO|mode, 0)
static inline int sc_mkfifo(const char* path, mode_t mode) {
    return (int)__sc(__SC_mknodat, AT_FDCWD, (long)path,
                     (long)(S_IFIFO | mode), 0L);
}

// unlink: arm64 uses unlinkat(AT_FDCWD, path, 0)
static inline int sc_unlink(const char* path) {
    return (int)__sc(__SC_unlinkat, AT_FDCWD, (long)path, 0L);
}

// fstat: fills a struct stat from an open fd
//   arm64: fstat syscall 80 — struct stat matches bionic's stat on arm64
//   arm32: fstat64 syscall 197 — bionic maps fstat to fstat64 on arm32
static inline int sc_fstat(int fd, struct stat* st) {
#if defined(__aarch64__)
    return (int)__sc(__SC_fstat, fd, (long)st);
#else
    return (int)__sc(__SC_fstat64, fd, (long)st);
#endif
}

// pipe2: create a pipe pair with flags (e.g. O_CLOEXEC, O_NONBLOCK, or 0)
static inline int sc_pipe2(int pfd[2], int flags) {
    return (int)__sc(__SC_pipe2, (long)pfd, flags);
}

// ─── Time ─────────────────────────────────────────────────────────────────────
static inline int sc_clock_gettime(clockid_t clk_id, struct timespec* tp) {
    return (int)__sc(__SC_clock_gettime, (long)clk_id, (long)tp);
}

// sc_nanosleep: direct nanosleep syscall — bypasses libc sleep()/usleep() hooks.
// sec: whole seconds, nsec: additional nanoseconds [0, 999999999].
static inline int sc_nanosleep(time_t sec, long nsec) {
    struct timespec ts = { sec, nsec };
    return (int)__sc(__SC_nanosleep, (long)&ts, 0L);
}

// ─── Socket ───────────────────────────────────────────────────────────────────
static inline int sc_shutdown(int sockfd, int how) {
    return (int)__sc(__SC_shutdown, sockfd, how);
}

// ─── Page-aligned mprotect helper (drop-in for KittyMemory) ──────────────────
static inline long _SC_PAGE_SIZE_() {
    // sysconf(_SC_PAGE_SIZE) without libc
    return 4096L; // ARM page size is always 4 KB
}

static inline bool sc_ProtectAddr(void* addr, size_t length, int protection) {
    const long ps = _SC_PAGE_SIZE_();
    uintptr_t page_start = (uintptr_t)addr & ~(uintptr_t)(ps - 1);
    uintptr_t page_end   = (((uintptr_t)addr + length - 1) & ~(uintptr_t)(ps - 1)) + ps;
    return sc_mprotect((void*)page_start, page_end - page_start, protection) == 0;
}

// ─── Line reader (replaces fopen/fgets on procfs files) ──────────────────────
// sc_readline: read one '\n'-terminated line from fd into buf[size].
// Returns buf on success, nullptr on EOF/error.
static inline char* sc_readline(int fd, char* buf, int size) {
    if (fd < 0 || !buf || size < 2) return nullptr;
    int i = 0;
    char c;
    while (i < size - 1) {
        ssize_t n = sc_read(fd, &c, 1);
        if (n <= 0) {
            if (i == 0) return nullptr;
            break;
        }
        buf[i++] = c;
        if (c == '\n') break;
    }
    buf[i] = '\0';
    return (i > 0) ? buf : nullptr;
}

// sc_foreach_line: open file, read all lines calling cb(line, userdata).
// cb returns false to stop early.  Returns number of lines read.
typedef bool (*sc_line_cb)(const char* line, void* userdata);
static inline int sc_foreach_line(const char* path, sc_line_cb cb, void* userdata) {
    int fd = sc_open(path, O_RDONLY);
    if (fd < 0) return 0;
    char buf[512];
    int count = 0;
    while (sc_readline(fd, buf, sizeof(buf))) {
        count++;
        if (!cb(buf, userdata)) break;
    }
    sc_close(fd);
    return count;
}

// ─── Formatted write (replaces fprintf — uses compiler snprintf, immune to hooks) ──
// sc_writef: format into a stack buffer then sc_write to fd.
// Uses vsnprintf which is a compiler builtin / libgcc function, not a libc hook target.
static inline void sc_writef(int fd, const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0 && n < (int)sizeof(buf))
        sc_write(fd, buf, (size_t)n);
}

// sc_writef_large: same but for lines that may exceed 512 bytes (e.g. config values)
static inline void sc_writef_large(int fd, const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0 && n < (int)sizeof(buf))
        sc_write(fd, buf, (size_t)n);
}

// ─── Simple sc_snprintf (internal, no libc) ──────────────────────────────────
// We still use the compiler-provided snprintf/memcpy since those are
// implemented in the compiler's libgcc/libstdc++ builtins, not as libc hooks.
// Anti-cheats hook dlopen'd libc symbols; __builtin_* are inline and immune.

// ─── Drop-in page-protection macros matching KittyMemory convention ───────────
#define SC_PROT_RWX (PROT_READ | PROT_WRITE | PROT_EXEC)
#define SC_PROT_RX  (PROT_READ | PROT_EXEC)
