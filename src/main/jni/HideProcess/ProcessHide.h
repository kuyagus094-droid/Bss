#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cerrno>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>
#include "../syscall.h"

bool ANTIHOOK(const std::string& targetName) {
    int fd = sc_open("/proc/self/maps", O_RDONLY);
    if (fd < 0)
        return false;

    char line[512];
    size_t successCount = 0;

    while (sc_readline(fd, line, sizeof(line))) {
        if (!__builtin_strstr(line, targetName.c_str()))
            continue;

        uintptr_t start = 0, end = 0, offset = 0;
        char perms[5] = {0};
        char dev[32] = {0};
        unsigned long inode = 0;
        char path[256] = {0};

        int parsed = sscanf(
            line,
            "%lx-%lx %4s %lx %31s %lu %255s",
            &start, &end, perms, &offset, dev, &inode, path
        );

        if (parsed < 6 || start == 0 || end <= start)
            continue;

        size_t size = end - start;
        void* address = reinterpret_cast<void*>(start);

        int prot = 0;
        if (__builtin_strchr(perms, 'r')) prot |= PROT_READ;
        if (__builtin_strchr(perms, 'w')) prot |= PROT_WRITE;
        if (__builtin_strchr(perms, 'x')) prot |= PROT_EXEC;

        void* temp = sc_mmap(
            nullptr,
            size,
            PROT_WRITE,
            MAP_PRIVATE | MAP_ANONYMOUS,
            -1,
            0
        );

        if (temp == MAP_FAILED)
            continue;

        if (!(prot & PROT_READ)) {
            if (sc_mprotect(address, size, prot | PROT_READ) != 0) {
                sc_munmap(temp, size);
                continue;
            }
        }

        __builtin_memcpy(temp, address, size);

        void* remapped = sc_mremap(
            temp,
            size,
            size,
            MREMAP_MAYMOVE | MREMAP_FIXED,
            address
        );

        if (remapped == MAP_FAILED) {
            sc_munmap(temp, size);
            continue;
        }

        sc_mprotect(address, size, prot);
        successCount++;
    }

    sc_close(fd);
    return successCount > 0;
}
