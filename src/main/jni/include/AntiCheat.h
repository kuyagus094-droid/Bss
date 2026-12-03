#pragma once
// Feature 45 — Anti-debug hardener
// Periodically scans for attached debuggers and frida/gdb processes and
// kills them. Also exposes a status flag for display in the Settings tab.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <csignal>
#include <unistd.h>
#include <dirent.h>
#include <sys/ptrace.h>
#include <fcntl.h>
#include <atomic>
#include <thread>
#include <chrono>
#include "../syscall.h"

static std::atomic<bool> g_antidebug_running{false};
static std::atomic<int>  g_antidebug_kills{0};
static std::atomic<bool> g_antidebug_tracer{false};

// ── Custom inline helpers to replace missing builtins ─────────────────────────
static inline bool custom_isdigit(unsigned char c) {
    return (c >= '0' && c <= '9');
}

static inline int custom_atoi(const char* str) {
    if (!str) return 0;
    int res = 0;
    int sign = 1;
    
    // Skip whitespace characters
    while (*str == ' ' || (*str >= 9 && *str <= 13)) {
        str++;
    }
    
    // Check sign
    if (*str == '-') {
        sign = -1;
        str++;
    } else if (*str == '+') {
        str++;
    }
    
    // Parse digits
    while (*str >= '0' && *str <= '9') {
        res = res * 10 + (*str - '0');
        str++;
    }
    return res * sign;
}

// ── Scan /proc/self/status for TracerPid ─────────────────────────────────────
static void rbs_ad_check_tracer() {
    int fd = sc_open("/proc/self/status", O_RDONLY);
    if (fd < 0) return;
    char line[128];
    while (sc_readline(fd, line, sizeof(line))) {
        if (__builtin_strncmp(line, "TracerPid:", 10) == 0) {
            int pid = 0;
            sscanf(line + 10, " %d", &pid);
            g_antidebug_tracer.store(pid != 0, std::memory_order_relaxed);
            if (pid > 1) {
                sc_kill((pid_t)pid, SIGKILL);
                g_antidebug_kills.fetch_add(1, std::memory_order_relaxed);
            }
            break;
        }
    }
    sc_close(fd);
}

// ── Scan /proc/*/cmdline for known debugger/instrumentation tool names ────────
static const char* AD_HOSTILE[] = {
    "frida-server", "frida-gadget", "frida-agent",
    "gdbserver", "gdb", "lldb-server", "jdwp",
    "android_server", "android_server64",
    "ida", "idat", "ida64", nullptr
};

static void rbs_ad_scan_processes() {
    int proc_fd = sc_open("/proc", O_RDONLY | O_DIRECTORY);
    if (proc_fd < 0) return;

    char dents_buf[4096];
    long n;
    while ((n = sc_getdents64(proc_fd, dents_buf, sizeof(dents_buf))) > 0) {
        long off = 0;
        while (off < n) {
            struct sc_dirent64* ent = (struct sc_dirent64*)(dents_buf + off);
            off += ent->d_reclen;

            const char* nm = ent->d_name;
            bool all_digit = (*nm != '\0');
            for (const char* p = nm; *p && all_digit; p++)
                all_digit = custom_isdigit((unsigned char)*p);
            if (!all_digit) continue;

            char path[64];
            __builtin_snprintf(path, sizeof(path), "/proc/%s/cmdline", nm);
            int cf = sc_open(path, O_RDONLY);
            if (cf < 0) continue;
            char cmd[256] = {};
            sc_read(cf, cmd, sizeof(cmd) - 1);
            sc_close(cf);

            bool hostile = false;
            for (int i = 0; AD_HOSTILE[i] && !hostile; i++)
                if (__builtin_strstr(cmd, AD_HOSTILE[i])) hostile = true;

            if (hostile) {
                int pid = custom_atoi(nm);
                if (pid > 1) {
                    sc_kill((pid_t)pid, SIGKILL);
                    g_antidebug_kills.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
    }
    sc_close(proc_fd);
}

// ── Check for frida port (27042) listener ─────────────────────────────────────
static void rbs_ad_check_frida_port() {
    int fd = sc_open("/proc/net/tcp6", O_RDONLY);
    if (fd < 0) fd = sc_open("/proc/net/tcp", O_RDONLY);
    if (fd < 0) return;
    char line[256];
    sc_readline(fd, line, sizeof(line)); // skip header
    while (sc_readline(fd, line, sizeof(line))) {
        unsigned port = 0;
        char la[64] = {};
        if (sscanf(line, " %*d: %63s", la) == 1) {
            char* colon = __builtin_strrchr(la, ':');
            if (colon) { sscanf(colon + 1, "%x", &port); }
        }
        if (port == 0x699A || port == 0x69CA ||
            port == 0x6992 || port == 0x69B2 ||
            port == 0x698A || port == 27042) {
            g_antidebug_tracer.store(true, std::memory_order_relaxed);
        }
    }
    sc_close(fd);
}

static void rbs_antidebug_check() {
    rbs_ad_check_tracer();
    rbs_ad_scan_processes();
    rbs_ad_check_frida_port();
}

static void rbs_start_antidebug() {
    if (g_antidebug_running.exchange(true)) return;
    std::thread([]() {
        while (g_antidebug_running.load(std::memory_order_relaxed)) {
            rbs_antidebug_check();
            std::this_thread::sleep_for(std::chrono::seconds(5));
        }
    }).detach();
}

