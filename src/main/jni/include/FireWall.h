//pritam
#pragma once
#include <arpa/inet.h>
#include <dlfcn.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h> 
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <unistd.h>
#include <dlfcn.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <map>
#include <vector> 
#include <mutex>
#include <atomic>
#include <algorithm>
#include <thread>
#include <fcntl.h>
#include <time.h>
#include "../Dobby/include/dobby.h"
#include "../syscall.h"
#include "../HideProcess/ProcessHide.h"

// ── Shield tab: realtime block stats (C++ — lives outside extern "C") ────────
struct FwDisplayEntry { std::string name; int attempts; int blocked; };

static std::map<std::string, std::pair<int,int>> g_fw_domain_stats;
static std::map<std::string, std::pair<int,int>> g_fw_ip_stats;
static std::mutex g_fw_stats_mtx;

// Total blocked count + per-second sparkline ring buffer (60 s)
static std::atomic<int>  g_fw_blocked_total{0};
static int               g_fw_sparkline[60] = {};
static int               g_fw_sparkline_idx = 0;

// Packet inspection counters (Feature 1)
static std::atomic<long long> g_fw_send_count{0};
static std::atomic<long long> g_fw_recv_count{0};
static std::atomic<long long> g_fw_bytes_sent{0};
static std::atomic<long long> g_fw_bytes_recv{0};
static std::atomic<int>       g_fw_suspicious_count{0};

static void fw_record_domain(const char* domain, bool was_blocked) {
    if (!domain) return;
    std::lock_guard<std::mutex> lk(g_fw_stats_mtx);
    auto& e = g_fw_domain_stats[domain];
    e.first++;
    if (was_blocked) { e.second++; g_fw_blocked_total.fetch_add(1, std::memory_order_relaxed); }
}

static void fw_record_ip(const char* ip, bool was_blocked) {
    if (!ip) return;
    std::lock_guard<std::mutex> lk(g_fw_stats_mtx);
    auto& e = g_fw_ip_stats[ip];
    e.first++;
    if (was_blocked) { e.second++; g_fw_blocked_total.fetch_add(1, std::memory_order_relaxed); }
}

// Call once per second from the Shield tab renderer to advance the sparkline
static void fw_sparkline_tick() {
    static int s_last_total = 0;
    int cur   = g_fw_blocked_total.load(std::memory_order_relaxed);
    int delta = cur - s_last_total;
    if (delta < 0) delta = 0;
    s_last_total = cur;
    g_fw_sparkline[g_fw_sparkline_idx] = delta;
    g_fw_sparkline_idx = (g_fw_sparkline_idx + 1) % 60;
}

static std::vector<FwDisplayEntry> get_fw_domain_snapshot() {
    std::lock_guard<std::mutex> lk(g_fw_stats_mtx);
    std::vector<FwDisplayEntry> v;
    for (auto& kv : g_fw_domain_stats)
        v.push_back({kv.first, kv.second.first, kv.second.second});
    std::sort(v.begin(), v.end(), [](const FwDisplayEntry& a, const FwDisplayEntry& b){
        return a.blocked > b.blocked;
    });
    return v;
}

static std::vector<FwDisplayEntry> get_fw_ip_snapshot() {
    std::lock_guard<std::mutex> lk(g_fw_stats_mtx);
    std::vector<FwDisplayEntry> v;
    for (auto& kv : g_fw_ip_stats)
        v.push_back({kv.first, kv.second.first, kv.second.second});
    std::sort(v.begin(), v.end(), [](const FwDisplayEntry& a, const FwDisplayEntry& b){
        return a.blocked > b.blocked;
    });
    return v;
}
// ─────────────────────────────────────────────────────────────────────────────

// ── Feature 47: Packet replay ring ───────────────────────────────────────────
static const int FW_REPLAY_RING = 64;
struct FwReplayEntry { uint64_t hash; int64_t ts_ms; };
static FwReplayEntry    g_fw_replay_ring[FW_REPLAY_RING] = {};
static std::atomic<int> g_fw_replay_head{0};
static std::atomic<int> g_fw_replay_drops{0};

static uint64_t fw_packet_hash(const void* buf, size_t len) {
    const uint8_t* b = (const uint8_t*)buf;
    uint64_t h = (uint64_t)len * 0x9e3779b97f4a7c15ULL;
    size_t n = len < 16 ? len : 16;
    for (size_t i = 0; i < n; i++) h ^= (uint64_t)b[i] << ((i & 7) * 8);
    if (len > 16) for (size_t i = len - 8; i < len; i++) h ^= (uint64_t)b[i] * 0x517cc1b727220a95ULL;
    return h ? h : 1ULL;
}

static int64_t fw_now_ms() {
    struct timespec ts; sc_clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

// Returns true if packet is a duplicate seen within the last 500 ms.
// Also inserts the packet into the ring when not a duplicate.
static bool fw_replay_is_dup(const void* buf, size_t len) {
    if (!buf || len < 4) return false;
    uint64_t h   = fw_packet_hash(buf, len);
    int64_t  now = fw_now_ms();
    for (int i = 0; i < FW_REPLAY_RING; i++)
        if (g_fw_replay_ring[i].hash == h && (now - g_fw_replay_ring[i].ts_ms) < 500LL)
            { g_fw_replay_drops.fetch_add(1, std::memory_order_relaxed); return true; }
    int idx = g_fw_replay_head.fetch_add(1, std::memory_order_relaxed) % FW_REPLAY_RING;
    g_fw_replay_ring[idx] = {h, now};
    return false;
}

// ── Feature 41: Integrity spoofer — game range cache ─────────────────────────
static uintptr_t g_fw_game_base = 0;
static uintptr_t g_fw_game_end  = 0;

static void fw_cache_game_range() {
    int f = sc_open("/proc/self/maps", O_RDONLY);
    if (f < 0) return;
    char line[512];
    while (sc_readline(f, line, sizeof(line))) {
        if (__builtin_strstr(line, "libGame.so")) {
            uintptr_t s = 0, e = 0;
            if (sscanf(line, "%lx-%lx", &s, &e) == 2) {
                if (g_fw_game_base == 0 || s < g_fw_game_base) g_fw_game_base = s;
                if (e > g_fw_game_end) g_fw_game_end = e;
            }
        }
    }
    sc_close(f);
}

static bool fw_is_hash_size(size_t n) {
    return n==16||n==20||n==28||n==32||n==48||n==64;
}

// ═══════════════════════════════════════════════════════════════════════════
// ── STEALTH BYPASS MODULE — root / anti-debug / emulator / integrity / ban ──
// ═══════════════════════════════════════════════════════════════════════════

// ── Realtime counters (read by Shield › Bypass tab every frame) ──────────────
static std::atomic<int> g_bp_root_blocked{0};        // root detection intercepts
static std::atomic<int> g_bp_debug_blocked{0};       // anti-debug intercepts
static std::atomic<int> g_bp_emu_blocked{0};         // emulator detection intercepts
static std::atomic<int> g_bp_integrity_bypassed{0};  // integrity check bypasses
static std::atomic<int> g_bp_svc_patched{0};         // SVC instructions nop'd
static std::atomic<int> g_bp_ban_blocked{0};         // ban-logic intercepts
static std::atomic<int> g_bp_reports_blocked{0};     // JNI / C++ report blocks
static std::atomic<int> g_bp_maps_hidden{0};         // /proc/self/maps intercepts

// ==================== ROOT DETECTION BYPASS ====================
static void* (*orig_GetRootDir)() = nullptr;
static void* (*orig_SetRootDir)(const char*) = nullptr;

void* hooked_GetRootDir() {
    g_bp_root_blocked.fetch_add(1, std::memory_order_relaxed);
    return (void*)xorstr_("/data/data/com.netease.newspike/files");
}

void* hooked_SetRootDir(const char* path) {
    g_bp_root_blocked.fetch_add(1, std::memory_order_relaxed);
    LOGI(xorstr_("SetRootDir blocked: %s"), path);
    return nullptr;
}

// ==================== ANTI-DEBUG BYPASS ====================
static long (*orig_ptrace)(int request, pid_t pid, void* addr, void* data) = nullptr;
static int (*orig_fork)() = nullptr;

long hooked_ptrace(int request, pid_t pid, void* addr, void* data) {
    if (request == PTRACE_TRACEME) {
        g_bp_debug_blocked.fetch_add(1, std::memory_order_relaxed);
        LOGE(xorstr_("PTRACE_TRACEME blocked"));
        return -1;
    }
    return orig_ptrace(request, pid, addr, data);
}

int hooked_fork() {
    g_bp_debug_blocked.fetch_add(1, std::memory_order_relaxed);
    LOGE(xorstr_("fork blocked"));
    return -1;
}

typedef void (*BreakpadFunc)(void*);
static BreakpadFunc orig_Suspend = nullptr;
static BreakpadFunc orig_Resume = nullptr;

void hooked_Suspend(void* thiz) { g_bp_debug_blocked.fetch_add(1, std::memory_order_relaxed); return; }
void hooked_Resume(void* thiz)  { g_bp_debug_blocked.fetch_add(1, std::memory_order_relaxed); return; }

// ==================== EMULATOR DETECTION BYPASS ====================
static jboolean (*orig_checkBlueStacks)(JNIEnv*, jobject) = nullptr;
jboolean hooked_checkBlueStacks(JNIEnv* env, jobject thiz) {
    g_bp_emu_blocked.fetch_add(1, std::memory_order_relaxed);
    return JNI_FALSE;
}

// ==================== INTEGRITY CHECK BYPASS ====================
static int (*orig_EVP_DigestVerifyFinal)(void* ctx, const unsigned char* sig, size_t siglen) = nullptr;
int hooked_EVP_DigestVerifyFinal(void* ctx, const unsigned char* sig, size_t siglen) {
    g_bp_integrity_bypassed.fetch_add(1, std::memory_order_relaxed);
    
    return 1;
}

static int (*orig_X509_verify_cert)(void* x509_ctx) = nullptr;
int hooked_X509_verify_cert(void* x509_ctx) {
    g_bp_integrity_bypassed.fetch_add(1, std::memory_order_relaxed);
    
    return 1;
}

static unsigned int (*orig_crc32)(unsigned long crc, const unsigned char* buf, size_t len) = nullptr;
unsigned int hooked_crc32(unsigned long crc, const unsigned char* buf, size_t len) {
    return orig_crc32(crc, buf, len);
}

static unsigned int (*orig_leveldb_Hash)(const char* data, size_t n, unsigned int seed) = nullptr;
unsigned int hooked_leveldb_Hash(const char* data, size_t n, unsigned int seed) {
    return orig_leveldb_Hash(data, n, seed);
}

// ==================== PATCH SVC INSTRUCTIONS (anti-crashhandler) ====================
void patch_svc_instructions() {
    void* handle = dlopen(xorstr_("libAndroidCrashHandler.so"), RTLD_NOLOAD);
    if (!handle) handle = dlopen(xorstr_("libAndroidCrashHandler.so"), RTLD_LAZY);
    if (!handle) {
        
        return;
    }
    uintptr_t base = (uintptr_t)handle;
    static const uint32_t offsets[] = {
        0xadd70, 0xadde8, 0xae610, 0xae770, 0xae78c, 0xae81c, 0xae874, 0xae8cc, 0xae924, 0xae97c,
        0xae9d4, 0xaea2c, 0xaea84, 0xaeadc, 0xaed40, 0xaeeb8, 0xaefa0, 0xaf02c, 0xaf15c, 0xaf188,
        0xaf278, 0xaf488, 0xaf530, 0xaf548, 0xaf574, 0xaf594, 0xaf600, 0xaf638, 0xaf688, 0xaf6b8,
        0xaf724, 0xaf818, 0xaf97c, 0xafbec, 0xafc48, 0xafc70, 0xb00c0, 0xb013c, 0xb016c, 0xb01a0,
        0xb01cc, 0xb021c, 0xb23d4, 0xb2790, 0xb27bc, 0xb27ec, 0xb2820, 0xb28b8, 0xb28f0, 0xb2d28,
        0xb2e70, 0xb2fb0, 0xb3024, 0xb308c, 0xb4290, 0xb4474, 0xb45e0, 0xb4778, 0xb4c48, 0xb4cf8,
        0xb4d28, 0xb4e04, 0xb4e78, 0xb4ed4, 0xb4f04, 0xb4fc8, 0xb5160, 0xb51ac, 0xb51dc, 0xb52c0,
        0xb537c, 0xb53e8, 0xb5620, 0xb5cc0, 0xb5cf4, 0xb5d18, 0xb5d94, 0xb637c, 0xb6628, 0xb66c4,
        0xb6b44, 0xb6c34, 0xb7070, 0xb8078, 0xb8108, 0xb8164, 0xb81d8, 0xb82c4, 0xb82e8, 0xb8400,
        0xb8424, 0xb8634, 0xb8658, 0xb86b0, 0xb86f8, 0xb8758, 0xb8790, 0xb897c, 0xb89a0, 0xb89f8,
        0xb8a40, 0xb8aa0, 0xb8ad8, 0xb8c20, 0xb8c6c, 0xb8e94, 0xb8ec8, 0xb8f4c, 0xb8f80, 0xb9008,
        0xb9054, 0xbaf38, 0xbaf68, 0xbafc8, 0xbafe8, 0xbb040, 0xbb068, 0xbb088, 0xbb0dc, 0xbb140,
        0xbb194, 0xbb1dc, 0xbc990
    };
    static const size_t page_size = 4096;
    for (uint32_t offset : offsets) {
        uintptr_t addr = base + offset;
        uintptr_t page_start = addr & ~(page_size - 1);
        if (sc_mprotect((void*)page_start, page_size, PROT_READ | PROT_WRITE | PROT_EXEC) == 0) {
            uint32_t* instr = (uint32_t*)addr;
            if (*instr == 0xD4000001) {
                *instr = 0xD503201F; // nop
                g_bp_svc_patched.fetch_add(1, std::memory_order_relaxed);
            }
            sc_mprotect((void*)page_start, page_size, PROT_READ | PROT_EXEC);
        }
    }
    dlclose(handle);
}

// ==================== BAN LOGIC BYPASS ====================
static void (*orig_OnBanVoiceChange)(void* thiz, int arg1, bool arg2) = nullptr;
void hooked_OnBanVoiceChange(void* thiz, int arg1, bool arg2) {
    g_bp_ban_blocked.fetch_add(1, std::memory_order_relaxed);
    
    return;
}

static int (*orig_ihttpsock_block_gets)(void* sock, char* buf, int len) = nullptr;
int hooked_ihttpsock_block_gets(void* sock, char* buf, int len) {
    g_bp_ban_blocked.fetch_add(1, std::memory_order_relaxed);
    return 0;
}

// ==================== ANTI-REPORT: NETWORK + FUNCTIONS ====================
static ssize_t (*orig_send)(int sockfd, const void *buf, size_t len, int flags) = nullptr;
static ssize_t (*orig_sendto)(int sockfd, const void *buf, size_t len, int flags,
                              const struct sockaddr *dest_addr, socklen_t addrlen) = nullptr;

bool is_report_packet(const void *buf, size_t len) {
    if (!buf || len == 0) return false;
    const char *data = (const char*)buf;
    if (strstr(data, xorstr_("report"))) return true;
    if (strstr(data, xorstr_("Report"))) return true;
    if (strstr(data, xorstr_("REPORT"))) return true;
    if (strstr(data, xorstr_("cheat")))  return true;
    if (strstr(data, xorstr_("Cheat")))  return true;
    if (strstr(data, xorstr_("spike")))  return true;
    if (strstr(data, xorstr_("Spike")))  return true;
    if (strstr(data, xorstr_("ban")))    return true;
    if (strstr(data, xorstr_("Ban")))    return true;
    return false;
}

ssize_t hooked_send_bypass(int sockfd, const void *buf, size_t len, int flags) {
    if (is_report_packet(buf, len)) {
        g_bp_reports_blocked.fetch_add(1, std::memory_order_relaxed);
        
        return len;
    }
    return orig_send(sockfd, buf, len, flags);
}

ssize_t hooked_sendto_bypass(int sockfd, const void *buf, size_t len, int flags,
                      const struct sockaddr *dest_addr, socklen_t addrlen) {
    if (is_report_packet(buf, len)) {
        g_bp_reports_blocked.fetch_add(1, std::memory_order_relaxed);
        
        return len;
    }
    return orig_sendto(sockfd, buf, len, flags, dest_addr, addrlen);
}

static void (*orig_JNI_report)(JNIEnv*, jobject, jstring) = nullptr;
void hooked_JNI_report(JNIEnv *env, jobject thiz, jstring playerId) {
    g_bp_reports_blocked.fetch_add(1, std::memory_order_relaxed);
    
    return;
}

static void (*orig_CPP_report)(const char* playerId, const char* reason) = nullptr;
void hooked_CPP_report(const char* playerId, const char* reason) {
    g_bp_reports_blocked.fetch_add(1, std::memory_order_relaxed);
    
    return;
}

// ==================== HIDE CHEAT LIBRARY FROM SCANS ====================
static FILE* (*orig_fopen)(const char*, const char*) = nullptr;
static char* (*orig_fgets)(char*, int, FILE*) = nullptr;
static ssize_t (*orig_read)(int, void*, size_t) = nullptr;

static const char* cheat_lib_name = nullptr;

void init_lib_name() {
    Dl_info info;
    if (dladdr((void*)init_lib_name, &info)) {
        cheat_lib_name = strrchr(info.dli_fname, '/');
        if (cheat_lib_name) cheat_lib_name++; else cheat_lib_name = info.dli_fname;
    } else {
        cheat_lib_name = xorstr_("libNetEaseCrashSight.so");
    }
}

bool is_scanning_self_maps(const char* path) {
    return path && strstr(path, xorstr_("/proc/self/maps")) != nullptr;
}

FILE* hooked_fopen(const char* path, const char* mode) {
    if (is_scanning_self_maps(path)) {
        g_bp_maps_hidden.fetch_add(1, std::memory_order_relaxed);
        LOGI(xorstr_("Intercepted fopen"));
        char temp_path[256];
        snprintf(temp_path, sizeof(temp_path), xorstr_("/data/local/tmp/.maps_%d"), sc_getpid());
        FILE* orig = orig_fopen(path, mode);
        if (!orig) return nullptr;
        int wfd = sc_open(temp_path, O_RDWR | O_CREAT | O_TRUNC, 0600);
        if (wfd >= 0) {
            char line[1024];
            while (fgets(line, sizeof(line), orig)) {
                if (!cheat_lib_name || !__builtin_strstr(line, cheat_lib_name)) {
                    sc_write(wfd, line, __builtin_strlen(line));
                }
            }
            fclose(orig);
            sc_lseek(wfd, 0, SEEK_SET);
            // Re-open as FILE* so callers can use standard FILE ops on the filtered fd
            FILE* filtered = fdopen(wfd, "r");
            if (filtered) return filtered;
            sc_close(wfd);
            return nullptr;
        }
        return orig;
    }
    return orig_fopen(path, mode);
}

char* hooked_fgets(char* s, int size, FILE* stream) {
    return orig_fgets(s, size, stream);
}

static int (*orig_open)(const char*, int, mode_t) = nullptr;

int hooked_open(const char* path, int flags, mode_t mode) {
    if (is_scanning_self_maps(path)) {
        g_bp_maps_hidden.fetch_add(1, std::memory_order_relaxed);
        LOGI(xorstr_("Intercepted open"));
        char temp_path[256];
        snprintf(temp_path, sizeof(temp_path), xorstr_("/data/local/tmp/.maps_%d"), sc_getpid());
        int fd = sc_open(temp_path, O_RDONLY, 0);
        if (fd >= 0) return fd;
        fd = sc_open(temp_path, O_RDWR | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) {
            int orig_fd = orig_open(path, flags, mode);
            if (orig_fd >= 0) {
                char line[1024];
                ssize_t n;
                sc_lseek(orig_fd, 0, SEEK_SET);
                while ((n = sc_read(orig_fd, line, sizeof(line))) > 0) {
                    if (!cheat_lib_name || !__builtin_strstr(line, cheat_lib_name))
                        sc_write(fd, line, (size_t)n);
                }
                sc_close(orig_fd);
                sc_lseek(fd, 0, SEEK_SET);
            }
            return fd;
        }
        return orig_open(path, flags, mode);
    }
    return orig_open(path, flags, mode);
}

// ==================== HIDE THREAD NAME ====================
void hide_thread_name() {
    pthread_t self = pthread_self();
    pthread_setname_np(self, xorstr_("surfaceflinger"));
}

// ==================== INSTALL ALL BYPASSES ====================
void install_all_bypasses() {
    init_lib_name();

    // Root detection
    void* sym = dlsym(RTLD_DEFAULT, xorstr_("_ZN2CC10GetRootDirEv"));
    if (sym) DobbyHook(sym, (void*)hooked_GetRootDir, (void**)&orig_GetRootDir);
    sym = dlsym(RTLD_DEFAULT, xorstr_("_ZN2CC10SetRootDirEPKc"));
    if (sym) DobbyHook(sym, (void*)hooked_SetRootDir, (void**)&orig_SetRootDir);

    // Anti-debug
    sym = dlsym(RTLD_DEFAULT, xorstr_("ptrace"));
    if (sym) DobbyHook(sym, (void*)hooked_ptrace, (void**)&orig_ptrace);
    sym = dlsym(RTLD_DEFAULT, xorstr_("fork"));
    if (sym) DobbyHook(sym, (void*)hooked_fork, (void**)&orig_fork);
    sym = dlsym(RTLD_DEFAULT, xorstr_("_ZN15google_breakpad17LinuxPtraceDumper13ThreadsSuspendEv"));
    if (sym) DobbyHook(sym, (void*)hooked_Suspend, (void**)&orig_Suspend);
    sym = dlsym(RTLD_DEFAULT, xorstr_("_ZN15google_breakpad17LinuxPtraceDumper12ThreadsResumeEv"));
    if (sym) DobbyHook(sym, (void*)hooked_Resume, (void**)&orig_Resume);

    // Emulator detection
    sym = dlsym(RTLD_DEFAULT, xorstr_("Java_com_netease_androidcrashhandler_AndroidCrashHandler_checkBlueStacks"));
    if (sym) DobbyHook(sym, (void*)hooked_checkBlueStacks, (void**)&orig_checkBlueStacks);

    // Integrity check
    sym = dlsym(RTLD_DEFAULT, xorstr_("EVP_DigestVerifyFinal"));
    if (sym) DobbyHook(sym, (void*)hooked_EVP_DigestVerifyFinal, (void**)&orig_EVP_DigestVerifyFinal);
    sym = dlsym(RTLD_DEFAULT, xorstr_("X509_verify_cert"));
    if (sym) DobbyHook(sym, (void*)hooked_X509_verify_cert, (void**)&orig_X509_verify_cert);
    sym = dlsym(RTLD_DEFAULT, xorstr_("crc32"));
    if (sym) DobbyHook(sym, (void*)hooked_crc32, (void**)&orig_crc32);
    sym = dlsym(RTLD_DEFAULT, xorstr_("_ZN7leveldb4HashEPKcmj"));
    if (sym) DobbyHook(sym, (void*)hooked_leveldb_Hash, (void**)&orig_leveldb_Hash);

    // Ban logic
    sym = dlsym(RTLD_DEFAULT, xorstr_("_ZN2CC17CAudioServiceImpl16OnBanVoiceChangeEib"));
    if (sym) DobbyHook(sym, (void*)hooked_OnBanVoiceChange, (void**)&orig_OnBanVoiceChange);
    sym = dlsym(RTLD_DEFAULT, xorstr_("ihttpsock_block_gets"));
    if (sym) DobbyHook(sym, (void*)hooked_ihttpsock_block_gets, (void**)&orig_ihttpsock_block_gets);

    patch_svc_instructions();

    // Anti-report network hooks:
    // NOTE: send/sendto are NOT hooked here — hookFunctions() already installs
    // hooked_send / hooked_sendto (with sa_filter_outgoing) before calling
    // install_all_bypasses(). Double-hooking the same symbol via Dobby causes
    // the trampoline chain to corrupt itself and crash.

    // JNI report hook
    sym = dlsym(RTLD_DEFAULT, xorstr_("Java_com_netease_newspike_ReportManager_reportPlayer"));
    if (sym) DobbyHook(sym, (void*)hooked_JNI_report, (void**)&orig_JNI_report);

    // C++ report hook
    sym = dlsym(RTLD_DEFAULT, xorstr_("_ZN2CC12ReportSystem10SendReportEPKcS0_"));
    if (sym) DobbyHook(sym, (void*)hooked_CPP_report, (void**)&orig_CPP_report);

    // Hide cheat library from file scans
    sym = dlsym(RTLD_DEFAULT, xorstr_("fopen"));
    if (sym) DobbyHook(sym, (void*)hooked_fopen, (void**)&orig_fopen);
    sym = dlsym(RTLD_DEFAULT, xorstr_("fgets"));
    if (sym) DobbyHook(sym, (void*)hooked_fgets, (void**)&orig_fgets);
    sym = dlsym(RTLD_DEFAULT, xorstr_("open"));
    if (sym) DobbyHook(sym, (void*)hooked_open, (void**)&orig_open);

    hide_thread_name();
    LOGI(xorstr_("Stealth hooks installed"));
}

#include "../ShieldAdvanced.h"
#include "../SpoofShield.h"

#ifdef __cplusplus
extern "C" {
#endif

// Simple OBFUSCATE macro
#define OBFUSCATE(str) str

/* === Server bypass helpers ===
   To enable bypass, define BYPASS_SERVER=1 at compile time or before including this file.
*/
#ifndef BYPASS_SERVER
  #define BYPASS_SERVER 0
#endif

#define IF_SERVER_BYPASS_RETURN(val) do { if (BYPASS_SERVER != 0) return (val); } while(0)
#define IF_SERVER_BYPASS_CONTINUE() do { if (BYPASS_SERVER != 0) return; } while(0)
#define IF_SERVER_BYPASS_BREAK() do { if (BYPASS_SERVER != 0) break; } while(0)

// Global variables
static int Firewall = 1;
static int XXX = 0;

// Function pointer typedefs
typedef int (*SocketFunc)(int domain, int type, int protocol);
typedef int (*ConnectFunc)(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
typedef int (*InetPtonFunc)(int af, const char *src, void *dst);
typedef int (*GetAddrInfoFunc)(const char *node, const char *service, const struct addrinfo *hints, struct addrinfo **res);
typedef struct hostent *(*GetHostByAddrFunc)(const void *addr, socklen_t len, int type);
typedef struct hostent *(*GetHostByNameFunc)(const char *name);

// Function pointers
static SocketFunc originalSocket = NULL;
static ConnectFunc originalConnect = NULL;
static InetPtonFunc originalInetPton = NULL;
static GetAddrInfoFunc originalGetAddrInfo = NULL;
static GetHostByAddrFunc originalGetHostByAddr = NULL;
static GetHostByNameFunc originalGetHostByName = NULL;

// Helper function to check blocked domains
static int isBlockedDomain(const char *domain) {
    if (!domain) return 0;

    if (strstr(domain, OBFUSCATE("firebaselogging.googleapis.com")) ||
        strstr(domain, OBFUSCATE("httpdns.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("g108na-14.gph.easebar.com")) ||
        strstr(domain, OBFUSCATE("g0-web.gsf.easebar.com")) ||
        strstr(domain, OBFUSCATE("filecatch.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("feedback-system-dev.webapp.easebar.com")) ||
        strstr(domain, OBFUSCATE("feedback-ovs.fp.ps.easebar.com")) ||
        strstr(domain, OBFUSCATE("fb.webapp.easebar.com")) ||
        strstr(domain, OBFUSCATE("event.shence.easebar.com")) ||
        strstr(domain, OBFUSCATE("fb-dev.webapp.easebar.com")) ||
        strstr(domain, OBFUSCATE("event.sc.easebar.com")) ||
        strstr(domain, OBFUSCATE("applog.unisdk.easebar.com")) ||
        strstr(domain, OBFUSCATE("api-office.db.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("api-data-klasifikasi.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("aliothjp-gcp.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("admin.fp.ps.easebar.com")) ||
        strstr(domain, OBFUSCATE("l33sg-gamerecord-sg.l33naobj.leihuo.easebar.com")) ||
        strstr(domain, OBFUSCATE("acsdk.gameyw.easebar.com")) ||
        strstr(domain, OBFUSCATE("app-measurement.com")) ||
        strstr(domain, OBFUSCATE("anticheatexpert.com")) ||
        strstr(domain, OBFUSCATE("gameguard.net")) ||
        strstr(domain, OBFUSCATE("bamreport.bloodstrike.netease.com")) ||
        strstr(domain, OBFUSCATE("analytics.bloodstrike.netease.com")) ||
        strstr(domain, OBFUSCATE("lamssettings-pa.googleapis.com")) ||
        strstr(domain, OBFUSCATE("graph.facebook.com")) ||
        strstr(domain, OBFUSCATE("appdump.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("whoami.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("firebaseremoteconfig.googleapis.com")) ||
        strstr(domain, OBFUSCATE("audiostatlog.cc.easebar.com")) ||
        strstr(domain, OBFUSCATE("audiouser.cc.easebar.com")) ||
        strstr(domain, OBFUSCATE("drpf-g83naxx1ena.proxima.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("newspike-avatar.fp.ps.easebar.com")) ||
        strstr(domain, OBFUSCATE("b.q.easebar.com")) ||
        strstr(domain, OBFUSCATE("c5ipmc-inapps.appsflyersdk.com")) ||
        strstr(domain, OBFUSCATE("cc.fp.ps.netease.com")) ||
        strstr(domain, OBFUSCATE("cdn-settings.appsflyersdk.com")) ||
        strstr(domain, OBFUSCATE("conversions.appsflyer.com")) ||
        strstr(domain, OBFUSCATE("data-detect.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("g0.gsf.easebar.com")) ||
        strstr(domain, OBFUSCATE("gcdsdk.appsflyer.com")) ||
        strstr(domain, OBFUSCATE("inapps.appsflyer.com")) ||
        strstr(domain, OBFUSCATE("in.appcenter.ms")) ||
        strstr(domain, OBFUSCATE("o33249.ingest.sentry.io")) ||
        strstr(domain, OBFUSCATE("launches.appsflyer.com")) ||
        strstr(domain, OBFUSCATE("mcount.easebar.com")) ||
        strstr(domain, OBFUSCATE("p16-sign-va.tiktokcdn.com")) ||
        strstr(domain, OBFUSCATE("explore.pharos.easebar.com")) ||
        strstr(domain, OBFUSCATE("beacons5.gvt5.com")) ||
        strstr(domain, OBFUSCATE("beacons5.gvt4.com")) ||
        strstr(domain, OBFUSCATE("beacons5.gvt3.com")) ||
        strstr(domain, OBFUSCATE("beacons5.gvt2.com")) ||
        strstr(domain, OBFUSCATE("beacons.gcp.gvt2.com")) ||
        strstr(domain, OBFUSCATE("ire-dsu.shalltry.com")) ||
        strstr(domain, OBFUSCATE("a.nel.cloudflare.com")) ||
        strstr(domain, OBFUSCATE("optimizationguide-pa.googleapis.com")) ||
        strstr(domain, OBFUSCATE("ire-oneid.shalltry.com")) ||
        strstr(domain, OBFUSCATE("protocol.unisdk.easebar.com")) ||
        strstr(domain, OBFUSCATE("s.q.easebar.com")) ||
        strstr(domain, OBFUSCATE("sdkgate.pushv3.easebar.com")) ||
        strstr(domain, OBFUSCATE("translate.mpsdk.easebar.com")) ||
        strstr(domain, OBFUSCATE("unisdk.proxima.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("who.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("who.easebar.com")) ||
        strstr(domain, OBFUSCATE("ulogs.umengcloud.com")) ||
        strstr(domain, OBFUSCATE("g83naxx1ena.appdump.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("p16-oec-va.ibyteimg.com")) ||
        strstr(domain, OBFUSCATE("reqhfg-cdn-settings.appsflyersdk.com")) ||
        strstr(domain, OBFUSCATE("impression.update.easebar.com")) ||
        strstr(domain, OBFUSCATE("logs.bloodstrike.com")) ||
        strstr(domain, OBFUSCATE("tracking.bloodstrike.com")) ||
        strstr(domain, OBFUSCATE("anti-cheat.bloodstrike.com")) ||
        strstr(domain, OBFUSCATE("h73na-14.gdl.easebar.com")) ||
        strstr(domain, OBFUSCATE("h65na-14.gph.easebar.com")) ||
        strstr(domain, OBFUSCATE("g83-microservice-testing.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("g29-114.gdl.easebar.com")) ||
        strstr(domain, OBFUSCATE("g138-14.gdl.easebar.com")) ||
        strstr(domain, OBFUSCATE("g112na-pre.gdl.easebar.com")) ||
        strstr(domain, OBFUSCATE("g108naxx2gb-14.update.easebar.com")) ||
        strstr(domain, OBFUSCATE("g108naxx2gb-14.gph.easebar.com")) ||
        strstr(domain, OBFUSCATE("g108naxx2gb-14.gsf.easebar.com")) ||
        strstr(domain, OBFUSCATE("accountsecurity.netease.com")) ||
        strstr(domain, OBFUSCATE("analytics.easebar.com")) ||
        strstr(domain, OBFUSCATE("android.googleapis.com")) ||
        strstr(domain, OBFUSCATE("anticheat-api.bloodstrike.com")) ||
        strstr(domain, OBFUSCATE("anticheat.bloodstrike.net")) ||
        strstr(domain, OBFUSCATE("api.access.umeng.com")) ||
        strstr(domain, OBFUSCATE("api.easebar.com")) ||
        strstr(domain, OBFUSCATE("api.facebook.com")) ||
        strstr(domain, OBFUSCATE("appeal-api.bloodstrike.io")) ||
        strstr(domain, OBFUSCATE("ban.netease.com")) ||
        strstr(domain, OBFUSCATE("bs.easebar.com")) ||
        strstr(domain, OBFUSCATE("c5ipmc-launches.appsflyersdk.com")) ||
        strstr(domain, OBFUSCATE("cdn.easebar.com")) ||
        strstr(domain, OBFUSCATE("cheatcheck.easebar.com")) ||
        strstr(domain, OBFUSCATE("config.bloodstrike.io")) ||
        strstr(domain, OBFUSCATE("connectivitycheck.gstatic.com")) ||
        strstr(domain, OBFUSCATE("crashlytics.com")) ||
        strstr(domain, OBFUSCATE("crashlyticsreports-pa.googleapis.com")) ||
        strstr(domain, OBFUSCATE("data.easebar.com")) ||
        strstr(domain, OBFUSCATE("e.axon.ai")) ||
        strstr(domain, OBFUSCATE("events.appsflyer.com")) ||
        strstr(domain, OBFUSCATE("firebaseinstallations.googleapis.com")) ||
        strstr(domain, OBFUSCATE("gameguardian.net")) ||
        strstr(domain, OBFUSCATE("litemsg.ekatox.com")) ||
        strstr(domain, OBFUSCATE("log-api.dragonflygames")) ||
        strstr(domain, OBFUSCATE("log-collector.bloodstrike.com")) ||
        strstr(domain, OBFUSCATE("log-tracker.dragonflygames.cn")) ||
        strstr(domain, OBFUSCATE("log.bloodstrike.net")) ||
        strstr(domain, OBFUSCATE("log.easebar.com")) ||
        strstr(domain, OBFUSCATE("log.qos.netease.com")) ||
        strstr(domain, OBFUSCATE("matchreport.bloodstrike.netease.com")) ||
        strstr(domain, OBFUSCATE("g83naxx1ena.update.easebar.com")) ||
        strstr(domain, OBFUSCATE("monitor.easebar.com")) ||
        strstr(domain, OBFUSCATE("nos.gameyw.easebar.com")) ||
        strstr(domain, OBFUSCATE("https://unisdk.proxima.nie.netease.com")) ||
        strstr(domain, OBFUSCATE("optsdk.gameyw.easebar.com")) ||
        strstr(domain, OBFUSCATE("prod-it-playstoregatewayadapter-pa.googleapis.com")) ||
        strstr(domain, OBFUSCATE("prod-lt-playstoregatewayadapter-pa.googleapis.com")) ||
        strstr(domain, OBFUSCATE("unisdk.proxima.nie.netease.com")) ||
        strstr(domain, OBFUSCATE("unisdk.proxima.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("unisdk.update.easebar.com")) ||
        strstr(domain, OBFUSCATE("unisdk.update.netease.com")) ||
        strstr(domain, OBFUSCATE("whoami-ipv4-bgp.nie.netease.com")) ||
        strstr(domain, OBFUSCATE("who.easebar.com")) ||
        strstr(domain, OBFUSCATE("who.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("whoami-ipv4.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("whoami-ipv4.nie.netease.com")) ||
        strstr(domain, OBFUSCATE("whoami.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("whoami.nie.netease.com")) ||
        strstr(domain, OBFUSCATE("udt-sigma.proxima.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("sigma-statistics-push.proxima.nie.netease.com")) ||
        strstr(domain, OBFUSCATE("sigma-statistics-push.proxima.nie.easebar.com")) ||
        strstr(domain, OBFUSCATE("appdump.nie.netease.com")) ||
        strstr(domain, OBFUSCATE("appdump.nie.easebar.com")) ||
        
        
        0) {
        return 1;
    }
    return 0;
}

// ══════════════════════════════════════════════════════════════════
// NetGuard DNS Bypass — injected directly from NetGuard XML rules
// block=0 entries → always ALLOW (never block these hosts)
// block=1 IPs     → blocked in hookedConnect by IP blacklist
// block=1 hosts   → blocked in isBlockedDomain / hookedGetAddrInfo
// ══════════════════════════════════════════════════════════════════

// Hosts that are explicitly ALLOWED (block=0 in NetGuard XML)
static const char* g_gameServerWhitelist[] = {
    "applog.matrix.easebar.com",
    "dns.update.easebar.com",
    "g83naxx1ena.gph.easebar.com",
 //   "g83naxx1ena.update.easebar.com",
    "mgbsdknaeast.matrix.easebar.com",
    "newspike-avatar.fp.ps.easebar.com",
    // Legacy googleusercontent game server proxies
    "34.199.35.bc.googleusercontent.com",
    "35.199.35.bc.googleusercontent.com",
    "198.114.199.35.bc.googleusercontent.com",
    "85.38.198.35.bc.googleusercontent.com",
    "193.65.199.35.bc.googleusercontent.com",
    nullptr
};

// IP blacklist — from NetGuard filter rules (block=1, raw IP addresses)
static const char* g_blockedIPs[] = {
    "13.248.222.62",
    "142.251.135.142",
    "18.161.49.121",
    "18.161.49.13",
    "185.199.110.153",
    "23.198.104.192",
    "23.210.96.164",
    "34.120.31.123",
    "34.124.164.139",
    "34.124.204.207",
    "34.126.73.6",
    "34.142.221.235",
    "34.142.239.151",
    "34.143.130.186",
    "34.143.137.33",
    "34.143.185.38",
    "34.143.187.29",
    "34.143.192.140",
    "34.143.221.203",
    "34.84.94.246",
    "34.87.159.190",
    "34.87.186.106",
    "35.198.219.207",
    "35.198.226.62",
    "35.199.90.239",
    "35.240.133.108",
    "35.240.152.172",
    "35.240.201.242",
    "35.240.238.247",
    "35.72.104.232",
    "47.242.206.246",
    "76.223.88.1",
    "8.218.96.148",
    nullptr
};

// Ports that belong to game servers
static const int g_gameServerPorts[] = { 21308, 25003, 25004, 9081, 9020, 9080, 9021, 51315, -1 };

static int isGameServerDomain(const char* domain) {
    if (!domain) return 0;
    for (int i = 0; g_gameServerWhitelist[i] != nullptr; i++) {
        if (strstr(domain, g_gameServerWhitelist[i])) return 1;
    }
    return 0;
}

static int isGameServerPort(int port) {
    for (int i = 0; g_gameServerPorts[i] != -1; i++) {
        if (g_gameServerPorts[i] == port) return 1;
    }
    return 0;
}

// Check if an IP address is in the NetGuard block=1 IP blacklist
static int isBlockedIP(const char* ip) {
    if (!ip) return 0;
    for (int i = 0; g_blockedIPs[i] != nullptr; i++) {
        if (strcmp(g_blockedIPs[i], ip) == 0) return 1;
    }
    return 0;
}

// Block all direct-IP (non-hostname) connections on game server ports.
static int isBlockedDirectIPOnGamePort(int port) {
    return isGameServerPort(port);
}


static int hookedInetPton(int af, const char *src, void *dst) {
    if (!Firewall || !src) {
        return originalInetPton(af, src, dst);
    }

    char ip[INET6_ADDRSTRLEN];

    if (isBlockedDomain(src)) {
        XXX = 0;
    } else {
        XXX = 1;
    }

    int result = originalInetPton(af, src, dst);

    if (result > 0) {
        if (af == AF_INET) {
            struct in_addr *ipv4 = (struct in_addr *)dst;
            inet_ntop(af, ipv4, ip, INET6_ADDRSTRLEN);
        } else if (af == AF_INET6) {
            struct in6_addr *ipv6 = (struct in6_addr *)dst;
            inet_ntop(af, ipv6, ip, INET6_ADDRSTRLEN);
        }
    }

    return result;
}

// Feature 4: redirect blocked domains to 127.0.0.1 (silent block — game sees
// a successful resolve but the connection goes nowhere instead of an error code
// which could trigger AC reporting logic).
static int hookedGetAddrInfo(const char *node, const char *service, const struct addrinfo *hints, struct addrinfo **res) {
    IF_SERVER_BYPASS_RETURN(originalGetAddrInfo(node, service, hints, res));

    if (!Firewall || !node) {
        return originalGetAddrInfo(node, service, hints, res);
    }

    // DNS bypass: game server hostnames are always allowed through (dns_bypass whitelist)
    if (isGameServerDomain(node)) {
        return originalGetAddrInfo(node, service, hints, res);
    }

    if (isBlockedDomain(node)) {
        XXX = 0;
        fw_record_domain(node, true);
        g_sa_dns_poison_count.fetch_add(1, std::memory_order_relaxed); // F17
        return originalGetAddrInfo("127.0.0.1", service, nullptr, res);
    }
    // Feature C — Integrity Neutralizer: block Play Integrity API endpoints
    if (sp_is_integrity_domain(node)) {
        fw_record_domain(node, true);
        sp_record_integrity_block();
        return originalGetAddrInfo("127.0.0.1", service, nullptr, res);
    }

    int result = originalGetAddrInfo(node, service, hints, res);

    if (result == 0 && *res != NULL) {
        char ip[INET6_ADDRSTRLEN];
        struct sockaddr *addr = (*res)->ai_addr;

        if (addr->sa_family == AF_INET) {
            struct sockaddr_in *ipv4 = (struct sockaddr_in *)addr;
            inet_ntop(AF_INET, &(ipv4->sin_addr), ip, INET6_ADDRSTRLEN);
        } else if (addr->sa_family == AF_INET6) {
            struct sockaddr_in6 *ipv6 = (struct sockaddr_in6 *)addr;
            inet_ntop(AF_INET6, &(ipv6->sin6_addr), ip, INET6_ADDRSTRLEN);
        } else {
            return -2;
        }

        XXX = 500;
    }

    return result;
}

struct hostent *hookedGetHostByAddr(const void *addr, socklen_t len, int type) {
    IF_SERVER_BYPASS_RETURN(originalGetHostByAddr(addr, len, type));

    struct hostent *result = originalGetHostByAddr(addr, len, type);
    if (result != NULL && result->h_addr_list[0] != NULL) {
        char ip[INET6_ADDRSTRLEN];
        inet_ntop(type, result->h_addr_list[0], ip, INET6_ADDRSTRLEN);
    }
    return result;
}

struct hostent *hookedGetHostByName(const char *name) {
    IF_SERVER_BYPASS_RETURN(originalGetHostByName(name));

    if (!name) {
        return originalGetHostByName(name);
    }

    // DNS bypass: game server hostnames always allowed (dns_bypass whitelist)
    if (isGameServerDomain(name)) {
        return originalGetHostByName(name);
    }

    if (isBlockedDomain(name)) {
        fw_record_domain(name, true);
        g_sa_dns_poison_count.fetch_add(1, std::memory_order_relaxed); // F17
        return NULL;
    }
    // Feature C — Integrity Neutralizer
    if (sp_is_integrity_domain(name)) {
        fw_record_domain(name, true);
        sp_record_integrity_block();
        return NULL;
    }

    struct hostent *result = originalGetHostByName(name);
    if (result != NULL && result->h_addr_list[0] != NULL) {
        char ip[INET6_ADDRSTRLEN];
        inet_ntop(result->h_addrtype, result->h_addr_list[0], ip, INET6_ADDRSTRLEN);
    }
    return result;
}

static int hookedSocket(int domain, int type, int protocol) {
    int sockfd = originalSocket(domain, type, protocol);
    if (XXX == 1000) {
        sc_close(sockfd);
        return -50000;
    }
    return sockfd;
}

static int hookedConnect(int sockfd, const struct sockaddr *addr, socklen_t addrlen) {
    if (XXX == -7000) {
        return 0;
    }
    // NetGuard IP blacklist — block connections to explicitly blocked IPs
    if (addr && addr->sa_family == AF_INET) {
        struct sockaddr_in *sin = (struct sockaddr_in *)addr;
        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(sin->sin_addr), ip_str, INET_ADDRSTRLEN);
        int port = (int)ntohs(sin->sin_port);

        if (isBlockedIP(ip_str)) {
            fw_record_ip(ip_str, true);
            return -1;
        }
        // Block raw-IP connections on AC-monitored ports (not from whitelisted DNS)
        if (isBlockedDirectIPOnGamePort(port) && XXX != 1) {
            fw_record_ip(ip_str, true);
            return -1;
        }
    }
    return originalConnect(sockfd, addr, addrlen);
}

// Additional hook functions
static void (*original_system_property_get)(const char *, char *) = NULL;

static void hooked_system_property_get(const char *name, char *value) {
    if (name && strcmp(name, "ro.hardware") == 0) {
        strcpy(value, "qualcom");
        return;
    }
    // Feature A — HWID Spoof: intercept serial / android_id / IMEI properties
    if (sp_spoof_property(name, value)) return;
    if (original_system_property_get) {
        original_system_property_get(name, value);
    }
}

static char *(*originalStrstr)(const char *haystack, const char *needle) = NULL;

char *hookedStrstr(const char *haystack, const char *needle) {
    if (haystack && strstr(haystack, "vphonegaga") != NULL) {
        char *modifiedHaystack = strdup(haystack);
        if (modifiedHaystack) {
            char *occurrence = strstr(modifiedHaystack, "crash6777777");
            if (occurrence != NULL) {
                strncpy(occurrence, "blocked", strlen("blocked"));
            }
            free(modifiedHaystack);
        }
    }
    return originalStrstr(haystack, needle);
}

// Feature 1: Network I/O hook functions with payload inspection
static ssize_t (*original_send)(int sockfd, const void *buf, size_t len, int flags) = NULL;
static ssize_t (*original_recv)(int sockfd, void *buf, size_t len, int flags) = NULL;
static ssize_t (*original_recvfrom)(int sockfd, void *buf, size_t len, int flags, struct sockaddr *src_addr, socklen_t *addrlen) = NULL;
static ssize_t (*original_sendto)(int sockfd, const void *buf, size_t len, int flags, const struct sockaddr *dest_addr, socklen_t addrlen) = NULL;

// Heuristic: large outgoing packets (>8 KB) on non-standard ports may be AC dumps
static int fw_payload_suspicious(const void* buf, size_t len) {
    if (!buf || len < 4) return 0;
    if (len > 8192) return 1;
    // Check first 4 bytes for known AC report magic (0xAC prefix pattern)
    const unsigned char* b = (const unsigned char*)buf;
    if (b[0] == 0xAC && b[1] == 0x00) return 1;
    return 0;
}

static ssize_t hooked_send(int sockfd, const void *buf, size_t len, int flags) {
    g_fw_send_count.fetch_add(1, std::memory_order_relaxed);
    g_fw_bytes_sent.fetch_add((long long)len, std::memory_order_relaxed);
    if (fw_payload_suspicious(buf, len))
        g_fw_suspicious_count.fetch_add(1, std::memory_order_relaxed);
    // F3 + F16 + F20: drop ban-report payloads, log them, disconnect socket
    if (sa_filter_outgoing(sockfd, buf, len)) { errno = EPERM; return -1; }
    return original_send(sockfd, buf, len, flags);
}

static ssize_t hooked_recv(int sockfd, void *buf, size_t len, int flags) {
    ssize_t r = original_recv(sockfd, buf, len, flags);
    if (r > 0) {
        g_fw_recv_count.fetch_add(1, std::memory_order_relaxed);
        g_fw_bytes_recv.fetch_add((long long)r, std::memory_order_relaxed);
        // Feature 47: drop duplicate (replayed) TCP packets
        if (fw_replay_is_dup(buf, (size_t)r)) return 0;
    }
    return r;
}

static ssize_t hooked_recvfrom(int sockfd, void *buf, size_t len, int flags, struct sockaddr *src_addr, socklen_t *addrlen) {
    ssize_t r = original_recvfrom(sockfd, buf, len, flags, src_addr, addrlen);
    // Feature 47: drop duplicate (replayed) UDP datagrams — return EAGAIN so game retries
    if (r > 0 && fw_replay_is_dup(buf, (size_t)r)) {
        errno = EAGAIN;
        return -1;
    }
    return r;
}

static ssize_t hooked_sendto(int sockfd, const void *buf, size_t len, int flags, const struct sockaddr *dest_addr, socklen_t addrlen) {
    // F3 + F16 + F20: drop ban-report payloads, log them, disconnect socket
    if (sa_filter_outgoing(sockfd, buf, len)) { errno = EPERM; return -1; }
    return original_sendto(sockfd, buf, len, flags, dest_addr, addrlen);
}

// ── Feature 41: Integrity spoofer — memcmp + openat hooks ────────────────────
static int   (*original_memcmp)(const void*, const void*, size_t) = nullptr;
static int   (*original_openat)(int, const char*, int, mode_t)    = nullptr;

static int hooked_memcmp(const void* a, const void* b, size_t n) {
    // Feature B — Signature Bypass: intercept hash-size comparisons from libGame.so
    if (fw_is_hash_size(n) && g_fw_game_base != 0) {
        uintptr_t caller = (uintptr_t)__builtin_return_address(0);
        if (caller >= g_fw_game_base && caller < g_fw_game_end) {
            sp_record_sig_intercept();  // increment sig-bypass counter
            return 0;
        }
    }
    return original_memcmp(a, b, n);
}

static int hooked_openat(int dirfd, const char* path, int flags, mode_t mode) {
    // F4: Serve a sanitized /proc/self/maps — hides dobby/mod/frida/xposed entries
    if (path && strcmp(path, "/proc/self/maps") == 0) {
        int pfd[2];

        if (sc_pipe2(pfd, 0) == 0) {
            std::thread([pfd]() {
                int real = sc_open("/proc/self/maps", O_RDONLY);
                if (real >= 0) {
                    char line[512];
                    bool evaded = false;
                    while (sc_readline(real, line, sizeof(line))) {
                        bool hide = __builtin_strstr(line,"dobby")     || __builtin_strstr(line,"ryuko")    ||
                                    __builtin_strstr(line,"frida")     || __builtin_strstr(line,"xposed")   ||
                                    __builtin_strstr(line,"substrate") || __builtin_strstr(line,"libhook")  ||
                                    __builtin_strstr(line,"libmod");
                        if (!hide) { sc_write(pfd[1], line, __builtin_strlen(line)); }
                        else       { evaded = true; }
                    }
                    sc_close(real);
                    if (evaded)
                        g_sa_scans_evaded.fetch_add(1, std::memory_order_relaxed); // F4
                }
                sc_close(pfd[1]);
            }).detach();
            return pfd[0];
        }
    }
    return original_openat(dirfd, path, flags, mode);
}

static bool isPatchedBypass = false;
static void apply_bypass() {
    if (isPatchedBypass) return;
    isPatchedBypass = true; 
    
    // libappdump_core.so bypass
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x36221C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); //  _Z28unisdk_dumper_signal_handleriP7siginfoPvRKNSt6__ndk112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEESA_
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x3636E0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _Z23xc_crash_signal_handleriP7siginfoPvRKNSt6__ndk112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEESA_
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x35F310,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN13AppdumpUnwind29get_thread_unwind_by_cfi_jsonEmm
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x35FB20,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN13AppdumpUnwind31get_thread_unwind_by_cfi_jsonV2Emm
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x364110,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // bytehook_init
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x3597B8,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _Z29is_blue_stacks_file_v1_existsPKc
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x359698,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _Z29is_blue_stacks_file_v2_existsv
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x358C3C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // unisdk_check_maps
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x358230,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // unisdk_util_record_logcat
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x358348,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // get_so_by_elf_path
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x358110,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // unisdk_libc_support_memset
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x358EA0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _Z9detectCpuPc
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x35D34C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN11Crashhunter9isSuspendEv
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x35C2D0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN11Crashhunter14startHeartBeatEv
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x36527C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // xdl_addr
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x36554C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // xunwind_cfi_log
    MemoryPatch::createWithHex(OBFUSCATE("libappdump_core.so"), 0x3655E0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // xunwind_cfi_get
     
    // libAndroidCrashHandler.so bypass 
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x95FAC,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_androidcrashhandler_AndroidCrashHandler_checkBlueStacks
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x9593C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_androidcrashhandler_AndroidCrashHandler_setPluginModifyEnable
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x9C844,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN22DmpModifyPluginManager10readyToSetEPKc
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x9B4CC,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN22DmpModifyPluginManager4initEv
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x9B51C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN22DmpModifyPluginManager14registerPluginEPFiPKcS1_EiS1_
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x9BD58,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN22DmpModifyPluginManager9runPluginEPKcS1_
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x9C6D4,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN22DmpModifyPluginManager8copyFileEPKcS1_
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x9CE7C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN22DmpModifyPluginManager15setConfigEnableEb
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x957F0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_androidcrashhandler_AndroidCrashHandler_detectSigaction
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x95738,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_androidcrashhandler_AndroidCrashHandler_initSoCheck
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x93AC4,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _Z12logcatToFilePcS_
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x93870,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _Z11checkMallocv
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0x93870,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_androidcrashhandler_AndroidCrashHandler_hookKillProcess
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0xAD938,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _Z17initMemoryMonitorP7_JavaVM
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0xAF320,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN15google_breakpad16ExceptionHandler6DoDumpEiPKvm
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0xB4CA4,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // _ZN15google_breakpad17LinuxPtraceDumper15ReadRegisterSetEPNS_10ThreadInfoEi
    MemoryPatch::createWithHex(OBFUSCATE("libAndroidCrashHandler.so"), 0xB6AD4,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify();  // _ZN15google_breakpad11LinuxDumper17EnumerateMappingsEv
    
    // libGame.so bypass
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x41E8150,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // OnMessiahEngineDump
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x41E7CC4,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_messiah_Dump_NativeGetScriptStack
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA81EC,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // OO00OOIN1
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA82C0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // OO00OOAI2
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA82E8,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // OO00OORI2
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA8310,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // OO00OOGE1
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA8328,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // OO00OOPF1
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA8368,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // OO00OOIO1
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA83B8,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // GetDataCount
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x2DA83E0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // GetDataContent
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x4FF0F58,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // VP8CheckSignature
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x31ED04C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // lzma_crc32
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x33AA8DC,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_game_MessiahNativeActivity_NativeOnWindowFocusChanged
    MemoryPatch::createWithHex(OBFUSCATE("libGame.so"), 0x3F93C7C,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify(); // Java_com_netease_messiah_Channel_NativeOnLogout
    
    ANTIHOOK(oxorany("libappdump_core.so"));
    ANTIHOOK(oxorany("libAndroidCrashHandler.so"));
    //ANTIHOOK(oxorany("libGame.so"));
    
} 
 
static void hookFunctions() {
    // Network / libc symbols must be resolved from RTLD_DEFAULT (libc), not from
    // libGame.so. libGame.so does not export socket/connect/send/etc., so
    // dlsym(gameHandle, "socket") always returns NULL and the hooks would never
    // be installed. We keep a separate handle for libGame.so only where needed
    // (e.g. pattern scanning), and look up all libc symbols via RTLD_DEFAULT.
    void *handle = dlopen("libGame.so", RTLD_LAZY | RTLD_NOLOAD);
	if (handle == NULL) {
		handle = dlopen("libc.so", RTLD_LAZY);
		if (handle == NULL) {
			return;
		}
	}
    // handle may be NULL — that is fine; we only use it for dlclose bookkeeping.

    // Get original function pointers — all from RTLD_DEFAULT (resolves to libc)
    originalSocket = (SocketFunc)dlsym(handle, "socket");
    originalConnect = (ConnectFunc)dlsym(handle, "connect");
    originalInetPton = (InetPtonFunc)dlsym(handle, "inet_pton");
    originalGetAddrInfo = (GetAddrInfoFunc)dlsym(handle, "getaddrinfo");
    originalGetHostByAddr = (GetHostByAddrFunc)dlsym(handle, "gethostbyaddr");
    originalGetHostByName = (GetHostByNameFunc)dlsym(handle, "gethostbyname");
    original_system_property_get = (void(*)(const char *, char *))dlsym(handle, "__system_property_get");
    originalStrstr = (char *(*)(const char *, const char *))dlsym(handle, "strstr");
    original_send = (ssize_t(*)(int, const void *, size_t, int))dlsym(handle, "send");
    original_recv = (ssize_t(*)(int, void *, size_t, int))dlsym(handle, "recv");
    original_recvfrom = (ssize_t(*)(int, void *, size_t, int, struct sockaddr *, socklen_t *))dlsym(handle, "recvfrom");
    original_sendto = (ssize_t(*)(int, const void *, size_t, int, const struct sockaddr *, socklen_t))dlsym(handle, "sendto");
 
    // Hook the functions using Dobby
    if (originalSocket != NULL) {
        DobbyHook((void *)originalSocket, (void *)hookedSocket, (void **)&originalSocket);
    }
    if (originalConnect != NULL) {
        DobbyHook((void *)originalConnect, (void *)hookedConnect, (void **)&originalConnect);
    }
    if (originalInetPton != NULL) {
        DobbyHook((void *)originalInetPton, (void *)hookedInetPton, (void **)&originalInetPton);
    }
    if (originalGetAddrInfo != NULL) {
        DobbyHook((void *)originalGetAddrInfo, (void *)hookedGetAddrInfo, (void **)&originalGetAddrInfo);
    }
    if (originalGetHostByAddr != NULL) {
        DobbyHook((void *)originalGetHostByAddr, (void *)hookedGetHostByAddr, (void **)&originalGetHostByAddr);
    }
    if (originalGetHostByName != NULL) {
        DobbyHook((void *)originalGetHostByName, (void *)hookedGetHostByName, (void **)&originalGetHostByName);
    }

    // Feature 41: memcmp + openat hooks (integrity spoofer)
    original_memcmp = (int(*)(const void*,const void*,size_t))dlsym(RTLD_DEFAULT, "memcmp");
    if (original_memcmp)
        DobbyHook((void*)original_memcmp, (void*)hooked_memcmp, (void**)&original_memcmp);

    original_openat = (int(*)(int,const char*,int,mode_t))dlsym(RTLD_DEFAULT, "openat");
    if (original_openat)
        DobbyHook((void*)original_openat, (void*)hooked_openat, (void**)&original_openat);

    // Cache libGame.so memory range for caller-based memcmp filtering
    fw_cache_game_range();

    if (handle) dlclose(handle);
    
    apply_bypass();
    // Install advanced shield features (F6, F8, F19)
    install_shield_advanced();
    // Install spoof shield (HWID, Sig, Integrity SSL)
    install_spoof_shield();
    // Install stealth bypass module (root / anti-debug / emulator / integrity / ban)
    install_all_bypasses();
}

// Alias so existing call-sites using install_firewall() still compile
static inline void install_firewall() { hookFunctions(); }

#ifdef __cplusplus
}
#endif
