#pragma once
// ─── Memory & Process Security Monitor ───────────────────────────────────────
// Features:
//  1. Anti-memory-dump   — madvise MADV_DONTDUMP on own .so pages
//  2. Self-integrity CRC32 — verify own .text section hasn't been patched
//  3. Code watermark       — hidden signature verified each cycle
//  4. Stack canary         — known-value buffer monitored for corruption
//  5. Heap spray detector  — scan /proc/self/maps for suspicious large anon maps
//  6. Read-only flag mirror — mprotect'd page mirrors critical toggles
//  8. FD count monitor     — /proc/self/fd leak detector (debuggers open extra fds)

#include <atomic>
#include <mutex>
#include <deque>
#include <string>
#include <thread>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <dirent.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <android/log.h>
#include <fcntl.h>
#include "syscall.h"

// ─── Global Realtime State (read by SHIELD tab UI) ────────────────────────────

// Feature 1: Anti-dump
static std::atomic<uint32_t> g_sec_dump_pages{0};          // pages protected

// Feature 2: CRC32 integrity
static std::atomic<uint64_t> g_sec_crc_checks{0};
static std::atomic<uint32_t> g_sec_crc_alerts{0};
static std::atomic<bool>     g_sec_crc_ok{true};
static std::atomic<uint32_t> g_sec_crc_value{0};           // last computed CRC

// Feature 3: Watermark
static std::atomic<uint64_t> g_sec_wm_checks{0};
static std::atomic<uint32_t> g_sec_wm_alerts{0};
static std::atomic<bool>     g_sec_wm_ok{true};

// Feature 4: Stack canary
static std::atomic<uint64_t> g_sec_canary_checks{0};
static std::atomic<uint32_t> g_sec_canary_alerts{0};
static std::atomic<bool>     g_sec_canary_ok{true};

// Feature 5: Heap spray
static std::atomic<uint32_t> g_sec_heap_suspicious{0};     // current suspicious map count
static std::atomic<uint32_t> g_sec_heap_alerts{0};
static std::atomic<bool>     g_sec_heap_ok{true};

// Feature 6: Flag mirror
static std::atomic<uint32_t> g_sec_mirror_alerts{0};
static std::atomic<bool>     g_sec_mirror_ok{true};

// Feature 8: FD monitor
static std::atomic<int>      g_sec_fd_baseline{-1};
static std::atomic<int>      g_sec_fd_current{0};
static std::atomic<uint32_t> g_sec_fd_alerts{0};
static std::atomic<bool>     g_sec_fd_ok{true};

// Total alert counter
static std::atomic<uint32_t> g_sec_total_alerts{0};

// Monitor running flag
static std::atomic<bool>     g_sec_monitor_running{false};

// ─── Event log (realtime scrolling list for UI) ────────────────────────────────
static std::deque<std::string> g_sec_events;
static std::mutex              g_sec_events_mx;
static constexpr size_t        SEC_LOG_MAX = 200;

// Sparkline: security events per second (60s window)
static int  g_sec_sparkline[60]{};
static int  g_sec_sparkline_idx = 0;
static std::atomic<int> g_sec_sparkline_pending{0};

static void sec_push_event(const char* msg) {
    std::lock_guard<std::mutex> lk(g_sec_events_mx);
    g_sec_events.push_back(std::string(msg));
    if (g_sec_events.size() > SEC_LOG_MAX)
        g_sec_events.pop_front();
    g_sec_sparkline_pending.fetch_add(1, std::memory_order_relaxed);
    g_sec_total_alerts.fetch_add(1, std::memory_order_relaxed);
}

static void sec_sparkline_tick() {
    g_sec_sparkline_idx = (g_sec_sparkline_idx + 1) % 60;
    g_sec_sparkline[g_sec_sparkline_idx] = g_sec_sparkline_pending.exchange(0);
}

static std::vector<std::string> sec_get_events_snapshot() {
    std::lock_guard<std::mutex> lk(g_sec_events_mx);
    return std::vector<std::string>(g_sec_events.begin(), g_sec_events.end());
}

// ─── CRC32 helper ─────────────────────────────────────────────────────────────
static uint32_t rbs_crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1u));
    }
    return ~crc;
}

// ─── Feature 3: Watermark ─────────────────────────────────────────────────────
static volatile uint8_t __attribute__((used)) rbs_watermark[16] = {
    0xDE,0xAD,0xBE,0xEF, 0xCA,0xFE,0xBA,0xBE,
    0xFE,0xED,0xFA,0xCE, 0xC0,0xDE,0xD0,0x0D
};
static const uint8_t rbs_watermark_expected[16] = {
    0xDE,0xAD,0xBE,0xEF, 0xCA,0xFE,0xBA,0xBE,
    0xFE,0xED,0xFA,0xCE, 0xC0,0xDE,0xD0,0x0D
};

// ─── Feature 4: Stack canary buffer ───────────────────────────────────────────
static volatile uint64_t rbs_canary_buf[8] = {
    0xDEADC0DEDEADC0DEull, 0xBAADF00DBAADF00Dull,
    0xFEEDFACEFEEDFACEull, 0xCAFEBABECAFEBABEull,
    0xDEADC0DEDEADC0DEull, 0xBAADF00DBAADF00Dull,
    0xFEEDFACEFEEDFACEull, 0xCAFEBABECAFEBABEull
};
static const uint64_t rbs_canary_expected[8] = {
    0xDEADC0DEDEADC0DEull, 0xBAADF00DBAADF00Dull,
    0xFEEDFACEFEEDFACEull, 0xCAFEBABECAFEBABEull,
    0xDEADC0DEDEADC0DEull, 0xBAADF00DBAADF00Dull,
    0xFEEDFACEFEEDFACEull, 0xCAFEBABECAFEBABEull
};

// ─── Feature 6: Read-only flag mirror page ────────────────────────────────────
static void*    g_sec_mirror_page  = MAP_FAILED;
static uint32_t g_sec_mirror_seed  = 0;
static const size_t SEC_MIRROR_ITEMS = 8;

static void sec_mirror_init() {
    g_sec_mirror_page = sc_mmap(nullptr, 4096, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (g_sec_mirror_page == MAP_FAILED) return;
    g_sec_mirror_seed = (uint32_t)(uintptr_t)g_sec_mirror_page ^ 0xDEAD1337u;
    __builtin_memset(g_sec_mirror_page, 0, 4096);
    sc_mprotect(g_sec_mirror_page, 4096, PROT_READ);
}

static void sec_mirror_write(int slot, bool val) {
    if (g_sec_mirror_page == MAP_FAILED || slot >= (int)SEC_MIRROR_ITEMS) return;
    sc_mprotect(g_sec_mirror_page, 4096, PROT_READ | PROT_WRITE);
    uint32_t encoded = ((uint32_t)val ^ (g_sec_mirror_seed + slot));
    static_cast<uint32_t*>(g_sec_mirror_page)[slot] = encoded;
    sc_mprotect(g_sec_mirror_page, 4096, PROT_READ);
}

static bool sec_mirror_read(int slot) {
    if (g_sec_mirror_page == MAP_FAILED || slot >= (int)SEC_MIRROR_ITEMS) return false;
    uint32_t encoded = static_cast<uint32_t*>(g_sec_mirror_page)[slot];
    return (bool)(encoded ^ (g_sec_mirror_seed + slot));
}

// ─── Own .so base address via dladdr ──────────────────────────────────────────
static uintptr_t g_sec_own_base    = 0;
static size_t    g_sec_own_size    = 0;
static char      g_sec_own_path[256] = {};

static void sec_find_own_lib() {
    Dl_info info;
    if (!dladdr((void*)&rbs_crc32, &info) || !info.dli_fname) return;
    __builtin_strncpy(g_sec_own_path, info.dli_fname, sizeof(g_sec_own_path) - 1);

    int f = sc_open("/proc/self/maps", O_RDONLY);
    if (f < 0) return;
    char line[512];
    uintptr_t lo_min = ULONG_MAX, hi_max = 0;
    while (sc_readline(f, line, sizeof(line))) {
        if (!__builtin_strstr(line, g_sec_own_path)) continue;
        uintptr_t lo, hi;
        if (sscanf(line, "%lx-%lx", &lo, &hi) == 2) {
            if (lo < lo_min) lo_min = lo;
            if (hi > hi_max) hi_max = hi;
        }
    }
    sc_close(f);
    if (lo_min < hi_max) {
        g_sec_own_base = lo_min;
        g_sec_own_size = hi_max - lo_min;
    }
}

// ─── Feature 1: Anti-memory-dump ─────────────────────────────────────────────
static void sec_apply_dontdump() {
    if (!g_sec_own_path[0]) sec_find_own_lib();
    if (!g_sec_own_base)    return;

    int f = sc_open("/proc/self/maps", O_RDONLY);
    if (f < 0) return;
    char line[512];
    uint32_t pages = 0;
    while (sc_readline(f, line, sizeof(line))) {
        if (!__builtin_strstr(line, g_sec_own_path)) continue;
        uintptr_t lo, hi;
        if (sscanf(line, "%lx-%lx", &lo, &hi) != 2) continue;
        sc_madvise((void*)lo, hi - lo, MADV_DONTDUMP);
        pages += (uint32_t)((hi - lo) / 4096);
    }
    sc_close(f);
    g_sec_dump_pages.store(pages, std::memory_order_relaxed);
}

// ─── Feature 2: Self-integrity CRC32 ─────────────────────────────────────────
static uint32_t g_sec_crc_baseline = 0;
static bool     g_sec_crc_baselined = false;
static constexpr size_t SEC_CRC_SIZE = 4096 * 16;

static void sec_check_crc() {
    if (!g_sec_own_base) return;
    size_t scan = (g_sec_own_size < SEC_CRC_SIZE) ? g_sec_own_size : SEC_CRC_SIZE;
    uint32_t crc = rbs_crc32((const uint8_t*)g_sec_own_base, scan);
    g_sec_crc_value.store(crc, std::memory_order_relaxed);
    g_sec_crc_checks.fetch_add(1, std::memory_order_relaxed);

    if (!g_sec_crc_baselined) {
        g_sec_crc_baseline  = crc;
        g_sec_crc_baselined = true;
        sec_push_event("[CRC32] Baseline established.");
        return;
    }
    if (crc != g_sec_crc_baseline) {
        g_sec_crc_ok.store(false, std::memory_order_relaxed);
        g_sec_crc_alerts.fetch_add(1, std::memory_order_relaxed);
        sec_push_event("[CRC32] ALERT: Code section tampered!");
    } else {
        g_sec_crc_ok.store(true, std::memory_order_relaxed);
    }
}

// ─── Feature 3: Watermark check ───────────────────────────────────────────────
static void sec_check_watermark() {
    g_sec_wm_checks.fetch_add(1, std::memory_order_relaxed);
    bool ok = (__builtin_memcmp((const void*)rbs_watermark, rbs_watermark_expected, 16) == 0);
    g_sec_wm_ok.store(ok, std::memory_order_relaxed);
    if (!ok) {
        g_sec_wm_alerts.fetch_add(1, std::memory_order_relaxed);
        sec_push_event("[WATERMARK] ALERT: Code watermark corrupted!");
    }
}

// ─── Feature 4: Stack canary ─────────────────────────────────────────────────
static void sec_check_canary() {
    g_sec_canary_checks.fetch_add(1, std::memory_order_relaxed);
    bool ok = (__builtin_memcmp((const void*)rbs_canary_buf, rbs_canary_expected,
                       sizeof(rbs_canary_expected)) == 0);
    g_sec_canary_ok.store(ok, std::memory_order_relaxed);
    if (!ok) {
        g_sec_canary_alerts.fetch_add(1, std::memory_order_relaxed);
        sec_push_event("[CANARY] ALERT: Stack canary corrupted!");
    }
}

// ─── Feature 5: Heap spray detector ──────────────────────────────────────────
static constexpr size_t SEC_HEAP_THRESHOLD = 32UL * 1024 * 1024;
static uint32_t g_sec_heap_baseline = 0;
static bool     g_sec_heap_baselined = false;

static void sec_check_heap() {
    int f = sc_open("/proc/self/maps", O_RDONLY);
    if (f < 0) return;
    char line[512];
    uint32_t suspicious = 0;
    while (sc_readline(f, line, sizeof(line))) {
        uintptr_t lo, hi;
        char perms[8];
        char dev[16]; uint32_t inode;
        char rest[256] = {};
        if (sscanf(line, "%lx-%lx %7s %*x %15s %u %255[^\n]",
                   &lo, &hi, perms, dev, &inode, rest) < 5) continue;
        bool is_anon = (inode == 0 && __builtin_strstr(rest, "/") == nullptr &&
                        __builtin_strstr(rest, "[stack") == nullptr &&
                        __builtin_strstr(rest, "[heap") == nullptr);
        bool is_rw   = (perms[0] == 'r' && perms[1] == 'w' && perms[2] == '-');
        bool is_big  = ((hi - lo) > SEC_HEAP_THRESHOLD);
        if (is_anon && is_rw && is_big) suspicious++;
    }
    sc_close(f);

    g_sec_heap_suspicious.store(suspicious, std::memory_order_relaxed);

    if (!g_sec_heap_baselined) {
        g_sec_heap_baseline   = suspicious;
        g_sec_heap_baselined  = true;
        return;
    }
    bool alert = (suspicious > g_sec_heap_baseline + 2);
    g_sec_heap_ok.store(!alert, std::memory_order_relaxed);
    if (alert) {
        g_sec_heap_alerts.fetch_add(1, std::memory_order_relaxed);
        char buf[128];
        snprintf(buf, sizeof(buf), "[HEAP] ALERT: %u suspicious large anon mappings!", suspicious);
        sec_push_event(buf);
    }
}

// ─── Feature 6: Read-only flag mirror check ───────────────────────────────────
static void sec_check_mirror() {
    if (g_sec_mirror_page == MAP_FAILED) return;
    bool page_ok = true;
    for (int i = 0; i < (int)SEC_MIRROR_ITEMS; i++) {
        uint32_t raw    = static_cast<uint32_t*>(g_sec_mirror_page)[i];
        uint32_t decoded = raw ^ (g_sec_mirror_seed + i);
        if (decoded > 1) { page_ok = false; break; }
    }
    g_sec_mirror_ok.store(page_ok, std::memory_order_relaxed);
    if (!page_ok) {
        g_sec_mirror_alerts.fetch_add(1, std::memory_order_relaxed);
        sec_push_event("[MIRROR] ALERT: Read-only flag page corrupted!");
    }
}

// ─── Feature 8: FD count monitor ─────────────────────────────────────────────
static constexpr int SEC_FD_ALERT_DELTA = 20;

static int sec_count_fds() {
    int fd = sc_open("/proc/self/fd", O_RDONLY | O_DIRECTORY);
    if (fd < 0) return -1;
    char buf[4096];
    int count = 0;
    long n;
    while ((n = sc_getdents64(fd, buf, sizeof(buf))) > 0) {
        long off = 0;
        while (off < n) {
            struct sc_dirent64* d = (struct sc_dirent64*)(buf + off);
            if (d->d_name[0] != '.') count++;
            off += d->d_reclen;
        }
    }
    sc_close(fd);
    return count;
}

static void sec_check_fds() {
    int cur = sec_count_fds();
    if (cur < 0) return;
    g_sec_fd_current.store(cur, std::memory_order_relaxed);
    if (g_sec_fd_baseline.load() < 0) {
        g_sec_fd_baseline.store(cur, std::memory_order_relaxed);
        char buf[80];
        snprintf(buf, sizeof(buf), "[FD] Baseline: %d file descriptors.", cur);
        sec_push_event(buf);
        return;
    }
    int baseline = g_sec_fd_baseline.load();
    bool alert   = (cur > baseline + SEC_FD_ALERT_DELTA);
    g_sec_fd_ok.store(!alert, std::memory_order_relaxed);
    if (alert) {
        g_sec_fd_alerts.fetch_add(1, std::memory_order_relaxed);
        char buf[128];
        snprintf(buf, sizeof(buf), "[FD] ALERT: FD count spike %d -> %d (debugger?)", baseline, cur);
        sec_push_event(buf);
    }
}

// ─── Background monitor thread ────────────────────────────────────────────────
static void rbs_security_monitor_thread() {
    sec_find_own_lib();
    sec_apply_dontdump();
    sec_mirror_init();

    {
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "[SEC] Monitor started. .so @ 0x%lx (%zu KB) | %u pages protected",
                 (unsigned long)g_sec_own_base,
                 g_sec_own_size / 1024,
                 g_sec_dump_pages.load());
        sec_push_event(buf);
    }

    sec_check_fds();

    int cycle = 0;
    while (g_sec_monitor_running.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        if (!g_sec_monitor_running.load()) break;

        sec_check_crc();
        sec_check_watermark();
        sec_check_canary();

        if (cycle % 2 == 0) {
            sec_check_heap();
            sec_check_mirror();
            sec_check_fds();
        }

        if (cycle % 10 == 0)
            sec_apply_dontdump();

        cycle++;
    }
}

static void rbs_start_security_monitor() {
    if (g_sec_monitor_running.exchange(true)) return;
    std::thread(rbs_security_monitor_thread).detach();
}
