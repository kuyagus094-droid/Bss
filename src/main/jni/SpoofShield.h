#pragma once
// ── SpoofShield — HWID Spoof · Signature Bypass · Integrity Neutralizer ───────
// Included by FireWall.h before its extern "C" block.
//
// Feature A: HWID Spoof
//   Intercepts __system_property_get for serial / boot-id / IMEI properties and
//   returns a stable randomised fake value so hardware-based bans cannot stick.
//
// Feature B: Signature Verifier Bypass
//   The existing hooked_memcmp in FireWall.h already returns 0 for every
//   hash-sized comparison called from within libGame.so (covers SHA1/MD5/SHA256
//   cert comparisons).  We add a counter here so the Shield UI can report how
//   many signature checks have been intercepted.
//
// Feature C: Integrity API Neutralizer
//   Two-layer approach:
//     1. DNS redirect — hookedGetAddrInfo / hookedGetHostByName now also redirect
//        Play Integrity API hostnames to 127.0.0.1 via sp_is_integrity_domain().
//     2. SSL_read intercept — if the game makes a direct HTTPS call to the
//        integrity endpoint, we overwrite the response buffer with a fake
//        "MEETS_DEVICE_INTEGRITY" JSON payload.

#include <atomic>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <unistd.h>
#include <dlfcn.h>
#include "Dobby/include/dobby.h"

// ─── Realtime counters (read by Shield > Spoof tab every frame) ───────────────
static std::atomic<int> g_sp_hwid_spoofs{0};       // A: prop reads spoofed
static std::atomic<int> g_sp_sig_intercepts{0};    // B: hash-cmp overrides
static std::atomic<int> g_sp_integrity_blocks{0};  // C: DNS + SSL blocks

// Per-feature enable toggles
static bool g_sp_hwid_en  = true;
static bool g_sp_sig_en   = true;
static bool g_sp_integ_en = true;

// ─── Feature A: stable fake hardware ID generation ───────────────────────────
// Generated once at first call and reused for the entire session.

static std::string g_sp_fake_serial;
static std::string g_sp_fake_android_id;
static std::string g_sp_fake_mac;
static bool        g_sp_ids_inited = false;
static constexpr int PROP_VAL_MAX = 92;          // Android PROP_VALUE_MAX

static void sp_ensure_fake_ids() {
    if (g_sp_ids_inited) return;
    g_sp_ids_inited = true;
    struct timespec ts{};
    sc_clock_gettime(CLOCK_REALTIME, &ts);
    unsigned int s = (unsigned int)((ts.tv_sec ^ ts.tv_nsec) * 0x9e3779b9u);
    char buf[64];
    // Serial: "RXBS" + 12 upper-hex chars — looks like a real Qualcomm serial
    snprintf(buf, sizeof(buf), "RXBS%04X%04X%04X",
             (s ^ 0xDEAD) & 0xFFFF, (s ^ 0xBEEF) & 0xFFFF, (s ^ 0xCAFE) & 0xFFFF);
    g_sp_fake_serial = buf;
    // Android ID: 16 lower-hex chars
    snprintf(buf, sizeof(buf), "%08x%08x", s ^ 0xABCD1234u, s ^ 0x56789EF0u);
    g_sp_fake_android_id = buf;
    // MAC: locally-administered unicast (02:xx:xx:xx:xx:xx)
    snprintf(buf, sizeof(buf), "02:%02X:%02X:%02X:%02X:%02X",
             (s >> 8) & 0xFF, (s >> 16) & 0xFF, (s >> 24) & 0xFF,
             (s ^ 0x55u) & 0xFF, (s ^ 0xAAu) & 0xFF);
    g_sp_fake_mac = buf;
}

// Called from hooked_system_property_get in FireWall.h.
// Returns true when we wrote a spoofed value — caller should return immediately.
static bool sp_spoof_property(const char* name, char* value) {
    if (!g_sp_hwid_en || !name || !value) return false;
    sp_ensure_fake_ids();
    const char* fake = nullptr;
    if (strcmp(name, "ro.serialno")          == 0 ||
        strcmp(name, "ro.boot.serialno")     == 0 ||
        strcmp(name, "ro.build.fingerprint") == 0 ||
        strcmp(name, "ro.product.serialno")  == 0)
        fake = g_sp_fake_serial.c_str();
    else if (strcmp(name, "persist.sys.device_uuid") == 0 ||
             strcmp(name, "ro.ril.imei")              == 0 ||
             strcmp(name, "gsm.sim.imei")             == 0 ||
             strcmp(name, "android_id")               == 0)
        fake = g_sp_fake_android_id.c_str();
    if (!fake) return false;
    strncpy(value, fake, PROP_VAL_MAX - 1);
    value[PROP_VAL_MAX - 1] = '\0';
    g_sp_hwid_spoofs.fetch_add(1, std::memory_order_relaxed);
    return true;
}

// Called from hooked_memcmp in FireWall.h whenever it returns a forced 0.
static inline void sp_record_sig_intercept() {
    if (g_sp_sig_en)
        g_sp_sig_intercepts.fetch_add(1, std::memory_order_relaxed);
}

// ─── Feature C: Play Integrity endpoint detection ────────────────────────────
// Returns true for hostnames that belong to the Play Integrity API.
static bool sp_is_integrity_domain(const char* domain) {
    if (!domain || !g_sp_integ_en) return false;
    return strstr(domain, "play-integrity-pa.googleapis.com")  != nullptr ||
           strstr(domain, "playintegrity.googleapis.com")       != nullptr ||
           strstr(domain, "integritycheck.googleapis.com")      != nullptr;
}

static inline void sp_record_integrity_block() {
    g_sp_integrity_blocks.fetch_add(1, std::memory_order_relaxed);
}

// ─── Feature C: SSL_read intercept ───────────────────────────────────────────
// If the game's SSL stack delivers a Play Integrity API response directly
// (some games bypass Play Store IPC and call the endpoint themselves), we
// overwrite the buffer with a minimal fake "MEETS_DEVICE_INTEGRITY" payload.

typedef int (*ssl_read_fn)(void* ssl, void* buf, int num);
static ssl_read_fn original_ssl_read = nullptr;

// Minimal fake gRPC/HTTP response — enough to make local "verdict present" checks pass.
static const char SP_FAKE_INTEGRITY[] =
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: application/json\r\n"
    "Content-Length: 164\r\n\r\n"
    "{\"tokenPayloadExternal\":{"
    "\"deviceIntegrity\":{\"deviceRecognitionVerdict\":[\"MEETS_DEVICE_INTEGRITY\",\"MEETS_BASIC_INTEGRITY\"]},"
    "\"appIntegrity\":{\"appRecognitionVerdict\":\"PLAY_RECOGNIZED\"},"
    "\"accountDetails\":{\"appLicensingVerdict\":\"LICENSED\"}}}";

static int hooked_ssl_read(void* ssl, void* buf, int num) {
    int r = original_ssl_read(ssl, buf, num);
    if (r > 0 && buf && g_sp_integ_en) {
        const char* d = (const char*)buf;
        if (strstr(d, "play-integrity-pa") ||
            strstr(d, "generateIntegrityToken") ||
            strstr(d, "VERDICT_NOT_REQUESTED") ||
            strstr(d, "deviceRecognitionVerdict")) {
            sp_record_integrity_block();
            int flen = (int)(sizeof(SP_FAKE_INTEGRITY) - 1);
            if (flen <= num) {
                memcpy(buf, SP_FAKE_INTEGRITY, flen);
                return flen;
            }
        }
    }
    return r;
}

// ─── install_spoof_shield() ───────────────────────────────────────────────────
static void install_spoof_shield() {
    sp_ensure_fake_ids();

    // Hook SSL_read — try loaded libssl first, fall back to RTLD_DEFAULT (bundled BoringSSL)
    void* ssl_lib = nullptr;
    const char* ssl_names[] = { "libssl.so", "libssl.so.3", "libssl.so.1.1", nullptr };
    for (int i = 0; ssl_names[i] && !ssl_lib; i++)
        ssl_lib = dlopen(ssl_names[i], RTLD_LAZY | RTLD_NOLOAD);
    if (!ssl_lib && dlsym(RTLD_DEFAULT, "SSL_read"))
        ssl_lib = RTLD_DEFAULT;
    if (ssl_lib) {
        original_ssl_read = (ssl_read_fn)dlsym(ssl_lib, "SSL_read");
        if (original_ssl_read)
            DobbyHook((void*)original_ssl_read,
                      (void*)hooked_ssl_read,
                      (void**)&original_ssl_read);
        if (ssl_lib != RTLD_DEFAULT) dlclose(ssl_lib);
    }
}

// ─── UI helpers (read by Shield > Spoof sub-tab) ─────────────────────────────
static const char* sp_fake_serial_cstr() {
    sp_ensure_fake_ids();
    return g_sp_fake_serial.c_str();
}
static const char* sp_fake_android_id_cstr() {
    sp_ensure_fake_ids();
    return g_sp_fake_android_id.c_str();
}
static const char* sp_fake_mac_cstr() {
    sp_ensure_fake_ids();
    return g_sp_fake_mac.c_str();
}
