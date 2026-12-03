#ifndef UTILS
#define UTILS

#include <jni.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <cstdlib>
#include <fcntl.h>
#include "Logger.h"
#include "../syscall.h"

typedef unsigned long DWORD;
static uintptr_t libBase;

bool libLoaded = false;

DWORD findLibrary(const char *library) {
    char buffer[1024] = {0};
    DWORD address = 0;

    int fp = sc_open(OBFUSCATE("/proc/self/maps"), O_RDONLY);
    if (fp < 0) return 0;

    while (sc_readline(fp, buffer, sizeof(buffer))) {
        if (__builtin_strstr(buffer, library)) {
            address = (DWORD) strtoul(buffer, NULL, 16);
            break;
        }
    }

    sc_close(fp);
    return address;
}

DWORD getAbsoluteAddress(const char *libraryName, DWORD relativeAddr) {
    libBase = findLibrary(libraryName);
    if (libBase == 0)
        return 0;
    return (reinterpret_cast<DWORD>(libBase + relativeAddr));
}


jboolean isGameLibLoaded(JNIEnv *env, jobject thiz) {
    return libLoaded;
}

bool isLibraryLoaded(const char *libraryName) {
    char line[512] = {0};
    int fp = sc_open(OBFUSCATE("/proc/self/maps"), O_RDONLY);
    if (fp >= 0) {
        while (sc_readline(fp, line, sizeof(line))) {
            if (__builtin_strstr(line, libraryName)) {
                sc_close(fp);
                libLoaded = true;
                return true;
            }
        }
        sc_close(fp);
    }
    return false;
}

uintptr_t string2Offset(const char *c) {
    int base = 16;
    (void)base;
    return (uintptr_t)strtoul(c, nullptr, 16);
}

#endif
