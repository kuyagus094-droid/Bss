#pragma once
// ── Advanced Shield — Premium Features 3, 4, 6, 8, 16, 17, 19, 20 ─────────────
// Included by FireWall.h before its extern "C" block.
// Feature  3: Report packet drop      — drop outgoing ban-report payloads
// Feature  4: Cheat scan evasion      — /proc/self/maps filter (stats only here)
// Feature  6: Plugin whitelist spoof  — hide mod from dl_iterate_phdr
// Feature  8: JNI / dlopen hiding     — block game from dlopen-ing our lib
// Feature 16: Packet payload inspector— hex log of every dropped packet
// Feature 17: DNS cache poison stats  — count domain redirects
// Feature 19: TLS fingerprint random  — shuffle cipher list per SSL context
// Feature 20: Disconnect on detection — shutdown socket on ban-report detect

#include <atomic>
#include <mutex>
#include <deque>
#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cerrno>
#include <unistd.h>
#include <sys/socket.h>
#include <link.h>
#include <dlfcn.h>
#include <time.h>
#include "Dobby/include/dobby.h"

// ─── Realtime counters (read by Shield tab UI every frame) ────────────────────

static std::atomic<int> g_sa_reports_dropped{0};    // F3
static std::atomic<int> g_sa_scans_evaded{0};        // F4
static std::atomic<int> g_sa_plugins_hidden{0};      // F6
static std::atomic<int> g_sa_jni_hidden{0};          // F8
static std::atomic<int> g_sa_dns_poison_count{0};    // F17
static std::atomic<int> g_sa_tls_randomized{0};      // F19
static std::atomic<int> g_sa_disconnects{0};         // F20

// Per-feature on/off toggles (controlled by user in Shield tab UI)
static bool g_sa_report_drop_en      = true;
static bool g_sa_auto_disconnect_en  = true;

// ─── Feature 16: Payload inspector ring buffer ───────────────────────────────
static std::deque<std::string> g_sa_payload_log;
static std::mutex              g_sa_payload_log_mtx;
static constexpr int           SA_PAYLOAD_LOG_MAX = 60;

static std::vector<std::string> sa_get_payload_snapshot() {
    std::lock_guard<std::mutex> lk(g_sa_payload_log_mtx);
    return std::vector<std::string>(g_sa_payload_log.begin(), g_sa_payload_log.end());
}

static void sa_log_payload(const void* buf, size_t len, const char* label) {
    if (!buf || len == 0) return;
    const uint8_t* b = (const uint8_t*)buf;
    char hex[80];
    int n = (int)(len < 20 ? len : 20);
    int pos = 0;
    for (int i = 0; i < n && pos < (int)sizeof(hex) - 4; i++) {
        snprintf(hex + pos, 4, "%02X ", b[i]);
        pos += 3;
    }
    if (pos > 0 && hex[pos - 1] == ' ') hex[pos - 1] = 0;
    std::string entry = std::string(label) + " [" + std::to_string((int)len) + "B] " + hex;
    std::lock_guard<std::mutex> lk(g_sa_payload_log_mtx);
    g_sa_payload_log.push_front(entry);
    if ((int)g_sa_payload_log.size() > SA_PAYLOAD_LOG_MAX)
        g_sa_payload_log.pop_back();
}

// ─── Feature 3: Ban-report payload detection ──────────────────────────────────
static const char* SA_REPORT_KW[] = {
    "report", "ban", "cheat", "hack", "detect", "violation",
    "exploit", "anticheat", "modif", "inject", nullptr
};

static bool sa_is_ban_report(const void* buf, size_t len) {
    if (!buf || len < 4) return false;
    const char* data = (const char*)buf;
    size_t scan = len < 2048 ? len : 2048;
    for (int i = 0; SA_REPORT_KW[i]; i++) {
        const char* kw = SA_REPORT_KW[i];
        size_t klen = strlen(kw);
        for (size_t j = 0; j + klen <= scan; j++) {
            bool ok = true;
            for (size_t k = 0; k < klen && ok; k++)
                ok = (tolower((unsigned char)data[j + k]) == (unsigned char)kw[k]);
            if (ok) return true;
        }
    }
    // 0xAC magic header — common AC dump prefix
    const unsigned char* b2 = (const unsigned char*)buf;
    if (b2[0] == 0xAC && b2[1] == 0x00) return true;
    // Extra-large payload heuristic (>16 KB — likely a memory dump report)
    if (len > 16384) return true;
    return false;
}

// Call from hooked_send / hooked_sendto. Returns true if packet was DROPPED.
static bool sa_filter_outgoing(int sockfd, const void* buf, size_t len) {
    if (!g_sa_report_drop_en) return false;
    if (!sa_is_ban_report(buf, len)) return false;
    sa_log_payload(buf, len, "DROP");          // F16
    g_sa_reports_dropped.fetch_add(1, std::memory_order_relaxed);
    if (g_sa_auto_disconnect_en) {             // F20
        sc_shutdown(sockfd, SHUT_RDWR);
        sc_close(sockfd);
        g_sa_disconnects.fetch_add(1, std::memory_order_relaxed);
    }
    return true;
}

// ─── Feature 6: dl_iterate_phdr spoof ────────────────────────────────────────
typedef int (*dl_iterate_phdr_fn)(int (*)(struct dl_phdr_info*, size_t, void*), void*);
static dl_iterate_phdr_fn original_dl_iterate_phdr = nullptr;

struct SaPhdrCtx {
    int  (*user_cb)(struct dl_phdr_info*, size_t, void*);
    void* user_data;
};

static const char* SA_HIDE_LIBS[] = {
    "ryuko", "RyukoBS", "libgame_hook", "libhook", "dobby", nullptr
};

static bool sa_should_hide_lib(const char* name) {
    if (!name || name[0] == 0) return false;
    for (int i = 0; SA_HIDE_LIBS[i]; i++)
        if (strstr(name, SA_HIDE_LIBS[i])) return true;
    return false;
}

static int sa_phdr_cb(struct dl_phdr_info* info, size_t size, void* data) {
    auto* ctx = (SaPhdrCtx*)data;
    if (info && sa_should_hide_lib(info->dlpi_name)) {
        g_sa_plugins_hidden.fetch_add(1, std::memory_order_relaxed);
        return 0;
    }
    return ctx->user_cb(info, size, ctx->user_data);
}

static int hooked_dl_iterate_phdr(int (*cb)(struct dl_phdr_info*, size_t, void*), void* data) {
    SaPhdrCtx ctx = {cb, data};
    return original_dl_iterate_phdr(sa_phdr_cb, &ctx);
}

// ─── Feature 8: dlopen hiding ────────────────────────────────────────────────
// When the game's AC calls dlopen() on our library by path, we return null.
typedef void* (*dlopen_fn)(const char*, int);
static dlopen_fn original_dlopen_sa = nullptr;

static void* hooked_dlopen_sa(const char* filename, int flags) {
    if (filename && sa_should_hide_lib(filename)) {
        g_sa_jni_hidden.fetch_add(1, std::memory_order_relaxed);
        errno = ENOENT;
        return nullptr;
    }
    return original_dlopen_sa(filename, flags);
}

// ─── Feature 19: TLS fingerprint randomizer ───────────────────────────────────
typedef void* (*ssl_ctx_new_fn)(void*);
typedef int   (*ssl_ctx_set_cipher_fn)(void*, const char*);

static ssl_ctx_new_fn       original_ssl_ctx_new      = nullptr;
static ssl_ctx_set_cipher_fn g_ssl_set_cipher         = nullptr;

static const char* SA_CIPHER_LISTS[] = {
    "TLS_AES_128_GCM_SHA256:TLS_AES_256_GCM_SHA384:ECDHE-RSA-AES128-GCM-SHA256:ECDHE-RSA-AES256-GCM-SHA384",
    "TLS_AES_256_GCM_SHA384:ECDHE-RSA-AES256-GCM-SHA384:TLS_AES_128_GCM_SHA256:ECDHE-RSA-AES128-GCM-SHA256",
    "ECDHE-RSA-AES256-GCM-SHA384:TLS_AES_256_GCM_SHA384:ECDHE-RSA-AES256-SHA384:TLS_AES_128_GCM_SHA256",
    "ECDHE-RSA-AES128-GCM-SHA256:TLS_AES_128_GCM_SHA256:ECDHE-RSA-AES256-SHA384:TLS_AES_256_GCM_SHA384",
};

static void* hooked_ssl_ctx_new(void* method) {
    void* ctx = original_ssl_ctx_new(method);
    if (ctx && g_ssl_set_cipher) {
        struct timespec ts{}; sc_clock_gettime(CLOCK_MONOTONIC, &ts);
        int idx = (int)((ts.tv_nsec / 1000000LL) % 4);
        g_ssl_set_cipher(ctx, SA_CIPHER_LISTS[idx]);
        g_sa_tls_randomized.fetch_add(1, std::memory_order_relaxed);
    }
    return ctx;
}

// ─── install_shield_advanced() ────────────────────────────────────────────────
static void install_shield_advanced() {
    // Feature 6: dl_iterate_phdr spoof
    original_dl_iterate_phdr = (dl_iterate_phdr_fn)dlsym(RTLD_DEFAULT, "dl_iterate_phdr");
    if (original_dl_iterate_phdr)
        DobbyHook((void*)original_dl_iterate_phdr,
                  (void*)hooked_dl_iterate_phdr,
                  (void**)&original_dl_iterate_phdr);

    // Feature 8: dlopen hide (look in libdl.so to avoid hooking the wrong one)
    void* libdl = dlopen("libdl.so", RTLD_LAZY | RTLD_NOLOAD);
    if (!libdl) libdl = RTLD_DEFAULT;
    original_dlopen_sa = (dlopen_fn)dlsym(libdl, "dlopen");
    if (original_dlopen_sa)
        DobbyHook((void*)original_dlopen_sa,
                  (void*)hooked_dlopen_sa,
                  (void**)&original_dlopen_sa);

    // Feature 19: TLS cipher randomizer
    // Try bundled libssl first (RTLD_NOLOAD = only if already loaded by the game)
    const char* ssl_names[] = { "libssl.so", "libssl.so.3", "libssl.so.1.1", nullptr };
    void* ssl_lib = nullptr;
    for (int i = 0; ssl_names[i] && !ssl_lib; i++)
        ssl_lib = dlopen(ssl_names[i], RTLD_LAZY | RTLD_NOLOAD);
    if (!ssl_lib) {
        // Check if it's baked into RTLD_DEFAULT (common in games that bundle BoringSSL)
        if (dlsym(RTLD_DEFAULT, "SSL_CTX_new")) ssl_lib = RTLD_DEFAULT;
    }
    if (ssl_lib) {
        original_ssl_ctx_new = (ssl_ctx_new_fn)dlsym(ssl_lib, "SSL_CTX_new");
        g_ssl_set_cipher      = (ssl_ctx_set_cipher_fn)dlsym(ssl_lib, "SSL_CTX_set_cipher_list");
        if (original_ssl_ctx_new)
            DobbyHook((void*)original_ssl_ctx_new,
                      (void*)hooked_ssl_ctx_new,
                      (void**)&original_ssl_ctx_new);
        if (ssl_lib != RTLD_DEFAULT) dlclose(ssl_lib);
    }
}
