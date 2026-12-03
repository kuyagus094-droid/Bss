#include <android/log.h>
#include <libgen.h>
#include <fcntl.h>
#include <inttypes.h>
#include <jni.h>
#include <unistd.h>
#include <sys/mman.h>
#include <string>

#include "Tools.h"
#include "../syscall.h"

#if defined(__arm__)
#define process_vm_readv_syscall 376
#define process_vm_writev_syscall 377
#elif defined(__aarch64__)
#define process_vm_readv_syscall 270
#define process_vm_writev_syscall 271
#elif defined(__i386__)
#define process_vm_readv_syscall 347
#define process_vm_writev_syscall 348
#else
#define process_vm_readv_syscall 310
#define process_vm_writev_syscall 311
#endif

pid_t target_pid = -1;
#define INRANGE(x, a, b)        (x >= a && x <= b)
#define getBits(x)              (INRANGE(x,'0','9') ? (x - '0') : ((x&(~0x20)) - 'A' + 0xa))
#define getByte(x)              (getBits(x[0]) << 4 | getBits(x[1]))

ssize_t process_v(pid_t __pid, const struct iovec *__local_iov, unsigned long __local_iov_count, const struct iovec *__remote_iov, unsigned long __remote_iov_count, unsigned long __flags, bool iswrite) {
    return syscall((iswrite ? process_vm_writev_syscall : process_vm_readv_syscall), __pid, __local_iov, __local_iov_count, __remote_iov, __remote_iov_count, __flags);
}

bool pvm(void *address, void *buffer, size_t size, bool write = false) {
    struct iovec local[1];
    struct iovec remote[1];

    local[0].iov_base = buffer;
    local[0].iov_len = size;
    remote[0].iov_base = address;
    remote[0].iov_len = size;

    if (target_pid == -1) {
        target_pid = (pid_t)sc_getpid();
    }

    ssize_t bytes = process_v(target_pid, local, 1, remote, 1, 0, write);
    return bytes == (ssize_t)size;
}

void Tools::Hook(void *target, void *replace, void **backup) {
    static const size_t page_size = 4096;
    void *p = (void *) ((uintptr_t) target - ((uintptr_t) target % page_size) - page_size);
    if (sc_mprotect(p, page_size * sizeof(uintptr_t), PROT_EXEC | PROT_READ | PROT_WRITE) == 0) {
        DobbyHook(target, replace, backup);
    }
}

bool Tools::Read(void *addr, void *buffer, size_t length) {
    return __builtin_memcpy(buffer, addr, length) != 0;
}

bool Tools::Write(void *addr, void *buffer, size_t length) {
    return __builtin_memcpy(addr, buffer, length) != 0;
}

bool Tools::ReadAddr(void *addr, void *buffer, size_t length) {
    static const size_t page_size = 4096;
    size_t size = page_size * sizeof(uintptr_t);
    return sc_mprotect((void *) ((uintptr_t) addr - ((uintptr_t) addr % page_size) - page_size),
                       size, PROT_EXEC | PROT_READ | PROT_WRITE) == 0
           && __builtin_memcpy(buffer, addr, length) != 0;
}

bool Tools::WriteAddr(void *addr, void *buffer, size_t length) {
    static const size_t page_size = 4096;
    size_t size = page_size * sizeof(uintptr_t);
    return sc_mprotect((void *) ((uintptr_t) addr - ((uintptr_t) addr % page_size) - page_size),
                       size, PROT_EXEC | PROT_READ | PROT_WRITE) == 0
           && __builtin_memcpy(addr, buffer, length) != 0;
}

bool Tools::PVM_ReadAddr(void *addr, void *buffer, size_t length) {
    return pvm(addr, buffer, length, false);
}

bool Tools::PVM_WriteAddr(void *addr, void *buffer, size_t length) {
    return pvm(addr, buffer, length, true);
}

bool Tools::IsPtrValid(void *addr) {
    static int fd = -1;
    if (fd == -1) {
        fd = sc_open("/dev/random", O_WRONLY);
    }
    return sc_write(fd, addr, 4) >= 0;
}

uintptr_t Tools::GetBaseAddress(const char *name) {
    uintptr_t base = 0;
    char line[512];

    int f = sc_open("/proc/self/maps", O_RDONLY);
    if (f < 0) return 0;

    while (sc_readline(f, line, sizeof(line))) {
        uintptr_t tmpBase;
        char tmpName[256];
        if (sscanf(line, "%" PRIXPTR "-%*" PRIXPTR "%*s %*s %*s %*s %s", &tmpBase, tmpName) > 0) {
            if (!__builtin_strcmp(basename(tmpName), name)) {
                base = tmpBase;
                break;
            }
        }
    }

    sc_close(f);
    return base;
}

uintptr_t Tools::GetRealOffsets(const char *libraryName, uintptr_t relativeAddr) {
    uintptr_t libBase = Tools::GetBaseAddress(libraryName);
    if (libBase == 0)
        return 0;
    return (reinterpret_cast<uintptr_t>(libBase + relativeAddr));
}


uintptr_t Tools::GetEndAddress(const char *name) {
    uintptr_t end = 0;
    char line[512];

    int f = sc_open("/proc/self/maps", O_RDONLY);
    if (f < 0) return 0;

    bool found = false;
    while (sc_readline(f, line, sizeof(line))) {
        uintptr_t tmpEnd;
        char tmpName[256];
        if (sscanf(line, "%*" PRIXPTR "-%" PRIXPTR "%*s %*s %*s %*s %s", &tmpEnd, tmpName) > 0) {
            if (!__builtin_strcmp(basename(tmpName), name)) {
                if (!found) found = true;
            } else {
                if (found) { end = tmpEnd; break; }
            }
        }
    }

    sc_close(f);
    return end;
}
