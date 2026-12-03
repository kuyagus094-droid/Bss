#define PACKAGE_NAME "com.netease.newspike"
#define IMGUI_DEFINE_MATH_OPERATORS
#define STB_IMAGE_IMPLEMENTATION

#include "include/obfuscate.h" 
#include "obfuscate.h"
#include "include/includes.h"
#include "And64InlineHook/And64InlineHook.hpp"
#include "xhook/xhook.h"
#include "KittyMemory/MemoryPatch.h"
#include <thread>
#include "include/hpp/srcpy.h"
#include <pthread.h>
#include <jni.h> 
#include <dlfcn.h> 
#include <netdb.h>
#include <android/log.h>
#include <string.h>
#include <unistd.h>
#include <fstream>
#include <string>
#include <cstdio> 
#include <sys/ptrace.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <ctime>
#include <cstdlib>
#include <signal.h>
#include "include/AntiCheat.h"
#include "block.h"
#include <sys/socket.h>
#include <array>
#include "Zygisk/zygisk.h"
#include "Oxorany/oxorany.h"
#include "Dobby/include/dobby.h"
#include <android/native_window.h>
#include <cstdint>
#include <chrono>
#include <vector>
#include <mutex>
#include <atomic>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <poll.h>
#include <openssl/md5.h>
#include <openssl/hmac.h>
#include <curl/curl.h>
#include <sys/system_properties.h>
#include "Main/Header.hpp"
#include "Main/ANwCreator.hpp"
#include "AImGui/AImGui.hpp"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include "xorstr.hpp"
#include <android/native_activity.h>
#include <sys/stat.h>
#include <android/input.h>
#include <android/keycodes.h>
#include "curl/json.hpp"
#include "Jni_Stuff.h"
#include "roominfofont.h"
#include <iostream>
#include "imgui/DreiFont.h"
#include "include/hpp/dlfcn.hpp"
#include "include/sync_with_py.h"
#include "include/sync_entities.h"
#include "include/helpers.h"
#include "variables.h"
#include "RGB.h"
#include "Toggle.h"
#include "imgui/stb_image.h"
#include "include/FireWall.h"
#include "MemorySecurity.h"
#include "imgui/SabFont.h"
#include "Font/Custom.h"
#include "Font/flamee.h"
#include "Font/Japan.h"
#include "Font/lexend_bold.h"
#include "Font/Pubg_Font.h"
#include "Font/ubuntu_medium.h"
#include "imgui/font_awesome.h"
#include "IconsFontAwesome7.h"
#include "bg.h"
#include "rbs_icon.h" 


using namespace std;
using namespace ImGui;
using zygisk::Api;
using zygisk::AppSpecializeArgs;
using zygisk::ServerSpecializeArgs;

// ─── Clamp helper (ImClamp not available in this ImGui version) ──────────────
template<typename T>
inline T rbs_clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ─── Core Globals ─────────────────────────────────────────────────────────────
int  Width = 0, Height = 0;
bool Zaijan = true;

#define ARGB(a, r, g, b)             (r << 0 | g << 8 | b << 16 | a << 24)
#define ReadPointer(type, addr)      (*(type*)(addr))
#define GetFunction(type, addr, ...) ((type(*)(__VA_ARGS__))(addr))
#define CREATE_COLOR(r, g, b, a)     new float[4]{(float)r,(float)g,(float)b,(float)a}

static GLuint rbsLogoTexture  = 0;
static int    rbsLogoW        = 0, rbsLogoH = 0;
static GLuint bg_texture      = 0;
bool showMenu         = false;
bool showFloatingIcon = true;

// ─── Font handles ─────────────────────────────────────────────────────────────
ImFont* TitleFont = nullptr;
ImFont* flamee_f  = nullptr;
ImFont* Japan_f   = nullptr;

namespace font {
    inline ImFont* lexend_bold;
    inline ImFont* lexend_regular;
    inline ImFont* icomoon;
    inline ImFont* icomoon_widget;
    inline ImFont* icomoon_widget2;
    inline ImFont* lexend_general_bold;
    inline ImFont* icomoon_tabs;
}

// ─── Version / package ────────────────────────────────────────────────────────
#define targetPackageName OBFUSCATE("com.netease.newspike")
static std::string myLauncherVersion = xorstr_("3.1");

// ─── Paths ────────────────────────────────────────────────────────────────────
static const std::string KEY_SAVE_PATH    = std::string(xorstr_("/sdcard/RyukoBSMod/key/rbskey"));
static const std::string CONFIG_SAVE_PATH = std::string(xorstr_("/sdcard/RyukoBSMod/config/rbscfg"));
static const std::string UUID_SAVE_PATH   = std::string(xorstr_("/sdcard/RyukoBSMod/files/rbshwid"));

// ─── Auth State (matches draw.h exactly) ─────────────────────────────────────
static std::atomic<uint32_t> auth_state(0x8A8A8A8A);
const  uint32_t AUTH_SUCCESS = 0xC4A3F921;
static std::atomic<bool>     is_authenticating(false);
static char                  user_input_key[64]  = "";
static char                  auth_status[256]     = "Waiting for key..."; 
static std::string cached_uuid = "";

// ─── Key tier (set after successful auth, used to gate premium features) ──────
static std::string g_key_tier       = xorstr_("free"); // "free", "vip", "tester"
static bool        g_is_premium     = false;            // true when vip or tester
static bool        g_firewall_installed = false;        // deferred: only installed for premium

// ─── Config load flag (load once on first frame after auth success) ───────────
static bool   g_config_loaded   = false;
static bool   g_autologin_tried = false;

// ─── Save state ───────────────────────────────────────────────────────────────
enum SaveCfgState { SAVE_IDLE = 0, SAVE_INPROGRESS = 1, SAVE_DONE = 2 };
static std::atomic<int> g_save_cfg_state{SAVE_IDLE};
static double           g_save_cfg_state_time = 0.0;

// ─── Lock-on / Magic Bullet vars ─────────────────────────────────────────────
static bool  lockOnEnabled      = false;
static float lockSmoothness     = 10.0f;
static bool  lockPrediction     = false;
static float predictionStrength = 5.0f;
static float magicBulletRadius  = 100.0f;
static bool  magicBulletDrawFov = false;

// ─── Player/bot counter overlay ───────────────────────────────────────────────
static bool isPlayerBotEnabled = false;

// ─── Memory monitor (Feature 20) ─────────────────────────────────────────────
static std::atomic<long>  g_mem_rss_kb{0};
static std::atomic<bool>  g_mem_monitor_running{false};

// ─── Menu opacity (Feature 9) ────────────────────────────────────────────────
static float g_menu_opacity = 0.97f;

// ─── Stealth mode (hide overlay from screenshot/screen recorder) ──────────────
static bool  g_stealth_mode         = true;
static bool  g_stealth_mode_prev    = true;
static android::AImGui* g_imgui_ptr = nullptr;

// ─── Forward declarations (Features 19, 20) ───────────────────────────────────
static void rbs_start_crash_reporter();
static void rbs_start_mem_monitor();
// Feature 45 — rbs_start_antidebug() is defined in AntiCheat.h (already visible)
// Memory & process security monitor defined in MemorySecurity.h

// ─── Realtime log system (FIFO-based, matches draw.h) ─────────────────────────
static const std::string REALTIME_LOG_FIFO_PATH_STR = std::string(xorstr_("/data/user/0/com.ryukobs.app/cache/pylogs"));
static const char* REALTIME_LOG_FIFO_PATH = REALTIME_LOG_FIFO_PATH_STR.c_str();
static std::deque<std::string>  realtime_logs;
static std::mutex               realtime_logs_mutex;
static std::atomic<bool>        realtime_logs_thread_running{false};
static bool                     realtime_logs_autoscroll = true;

static void push_realtime_log_line(const std::string& line) {
    if (line.empty()) return;
    std::lock_guard<std::mutex> lk(realtime_logs_mutex);
    realtime_logs.push_back(line);
    while (realtime_logs.size() > 300) realtime_logs.pop_front();
}
static void clear_realtime_logs() {
    std::lock_guard<std::mutex> lk(realtime_logs_mutex);
    realtime_logs.clear();
}
static std::vector<std::string> get_realtime_logs_snapshot() {
    std::lock_guard<std::mutex> lk(realtime_logs_mutex);
    return std::vector<std::string>(realtime_logs.begin(), realtime_logs.end());
}

static bool ensure_realtime_log_fifo() {
    sc_mkdir(xorstr_("/data/user/0/com.ryukobs.app/cache"), 0777);
    // Open existing path (O_NONBLOCK so we don't block on a FIFO with no writer)
    int fd = sc_open(REALTIME_LOG_FIFO_PATH, O_RDONLY | O_NONBLOCK, 0);
    if (fd >= 0) {
        struct stat st;
        bool is_fifo = (sc_fstat(fd, &st) == 0 && S_ISFIFO(st.st_mode));
        sc_close(fd);
        if (is_fifo) return true;
        // Not a FIFO — remove and recreate
        sc_unlink(REALTIME_LOG_FIFO_PATH);
    }
    return (sc_mkfifo(REALTIME_LOG_FIFO_PATH, 0666) == 0 || errno == EEXIST);
}

static void realtime_log_reader_thread_fn() {
    if (!ensure_realtime_log_fifo()) return;
    int         fd = -1;
    std::string pending;
    char        buffer[4096];
    while (realtime_logs_thread_running.load()) {
        if (fd < 0) {
            fd = sc_open(REALTIME_LOG_FIFO_PATH, O_RDONLY | O_NONBLOCK, 0);
            if (fd < 0) { std::this_thread::sleep_for(std::chrono::milliseconds(250)); continue; }
        }
        struct pollfd pfd; memset(&pfd, 0, sizeof(pfd));
        pfd.fd = fd; pfd.events = POLLIN;
        int ready = poll(&pfd, 1, 100);
        if (ready < 0) { sc_close(fd); fd = -1; std::this_thread::sleep_for(std::chrono::milliseconds(250)); continue; }
        if (ready == 0) continue;
        ssize_t bytes_read = sc_read(fd, buffer, sizeof(buffer) - 1);
        if (bytes_read < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) { sc_close(fd); fd = -1; }
            continue;
        }
        if (bytes_read == 0) { continue; }
        buffer[bytes_read] = '\0';
        pending.append(buffer);
        size_t pos;
        while ((pos = pending.find('\n')) != std::string::npos) {
            std::string line2 = pending.substr(0, pos);
            if (!line2.empty() && line2.back() == '\r') line2.pop_back();
            push_realtime_log_line(line2);
            pending.erase(0, pos + 1);
        }
        if (pending.size() > 4096) { push_realtime_log_line(pending.substr(0, 4096)); pending.clear(); }
    }
    if (fd >= 0) sc_close(fd);
}

static void start_realtime_log_reader() {
    if (realtime_logs_thread_running.exchange(true)) return;
    std::thread(realtime_log_reader_thread_fn).detach();
}

// ─── Skin system (matches draw.h SkinGunEntry) ────────────────────────────────
struct SkinGunEntry {
    int              equip_id    = 0;
    std::string      name;
    std::vector<int> skins;
    int              selected_idx = 0;
};
static std::vector<SkinGunEntry>     g_skin_list;
static bool                          g_skin_list_loaded     = false;
static double                        g_last_skin_load_try   = -5.0;
static std::map<std::string, int>    g_saved_skin_selections;

static void WriteSkinSelections() {
    nlohmann::json j = nlohmann::json::object();
    for (auto& e : g_skin_list)
        if (e.selected_idx >= 0 && e.selected_idx < (int)e.skins.size())
            j[std::to_string(e.equip_id)] = e.skins[e.selected_idx];
    std::string path = std::string(xorstr_("/data/user/0/com.ryukobs.app/cache/skinsel"));
    int fd = sc_open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) { std::string s = j.dump(); sc_write(fd, s.c_str(), s.size()); sc_close(fd); }
}

static void LoadSkinList() {
    std::string path = std::string(xorstr_("/data/user/0/com.ryukobs.app/cache/skinlists"));
    int fd = sc_open(path.c_str(), O_RDONLY, 0);
    if (fd < 0) return;
    off_t sz = sc_lseek(fd, 0, SEEK_END);
    sc_lseek(fd, 0, SEEK_SET);
    if (sz <= 0) { sc_close(fd); return; }
    std::string buf(sz, '\0');
    ssize_t got = sc_read(fd, &buf[0], (size_t)sz);
    sc_close(fd);
    if (got <= 0) return;
    buf.resize((size_t)got);
    try {
        auto j = nlohmann::json::parse(buf);
        g_skin_list.clear();
        for (auto& item : j) {
            SkinGunEntry e;
            e.equip_id    = item[xorstr_("id")].get<int>();
            e.name        = item[xorstr_("name")].get<std::string>();
            e.selected_idx = 0;
            for (auto& s : item[xorstr_("skins")])
                e.skins.push_back(s.get<int>());
            if (!e.skins.empty()) g_skin_list.push_back(e);
        }
        for (auto& e : g_skin_list) {
            auto it = g_saved_skin_selections.find(e.name);
            if (it != g_saved_skin_selections.end()) {
                int idx = it->second;
                if (idx >= 0 && idx < (int)e.skins.size())
                    e.selected_idx = idx;
            }
        }
        g_skin_list_loaded = !g_skin_list.empty();
        if (g_skin_list_loaded) WriteSkinSelections();
    } catch (...) {}
}

// ─── Firewall (see include/FireWall.h) ───────────────────────────────────────

// ─── Texture loader ───────────────────────────────────────────────────────────
GLuint SafeLoadTexture(const unsigned char* data, int size) {
    if (!data || size <= 0) return 0;
    int ch, w, h;
    unsigned char* img = stbi_load_from_memory(data, size, &w, &h, &ch, 4);
    if (!img) return 0;
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(img);
    return tex;
}

static ImVec2 CalcTextSize2(const char* text, ImFont*, float font_size) {
    float scale = font_size / ImGui::GetFontSize();
    ImVec2 sz   = ImGui::CalcTextSize(text);
    return ImVec2(sz.x * scale, font_size);
}

// ─── CopyLinkToClipboard ─────────────────────────────────────────────────────
static void CopyLinkToClipboard(const std::string& text) {
    JNIEnv* env = nullptr;
    if (jvm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
    jclass    atClass  = env->FindClass(OBFUSCATE("android/app/ActivityThread"));
    jmethodID curAT    = env->GetStaticMethodID(atClass, OBFUSCATE("currentActivityThread"), OBFUSCATE("()Landroid/app/ActivityThread;"));
    jobject   at       = env->CallStaticObjectMethod(atClass, curAT);
    jmethodID getApp   = env->GetMethodID(atClass, OBFUSCATE("getApplication"), OBFUSCATE("()Landroid/app/Application;"));
    jobject   ctx      = env->CallObjectMethod(at, getApp);
    jclass    ctxClass = env->FindClass(OBFUSCATE("android/content/Context"));
    jmethodID getSvc   = env->GetMethodID(ctxClass, OBFUSCATE("getSystemService"), OBFUSCATE("(Ljava/lang/String;)Ljava/lang/Object;"));
    jstring   clipSvc  = env->NewStringUTF(OBFUSCATE("clipboard"));
    jobject   cm       = env->CallObjectMethod(ctx, getSvc, clipSvc);
    env->DeleteLocalRef(clipSvc);
    jclass    cmClass  = env->FindClass(OBFUSCATE("android/content/ClipboardManager"));
    jclass    cdClass  = env->FindClass(OBFUSCATE("android/content/ClipData"));
    jmethodID newPlain = env->GetStaticMethodID(cdClass, OBFUSCATE("newPlainText"), OBFUSCATE("(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;"));
    jstring   label    = env->NewStringUTF(OBFUSCATE("RyukoBS"));
    jstring   content  = env->NewStringUTF(text.c_str());
    jobject   clip     = env->CallStaticObjectMethod(cdClass, newPlain, label, content);
    env->DeleteLocalRef(label); env->DeleteLocalRef(content);
    jmethodID setPrim  = env->GetMethodID(cmClass, OBFUSCATE("setPrimaryClip"), OBFUSCATE("(Landroid/content/ClipData;)V"));
    env->CallVoidMethod(cm, setPrim, clip);
    env->DeleteLocalRef(clip); env->DeleteLocalRef(cm); env->DeleteLocalRef(ctx);
    env->DeleteLocalRef(at); env->DeleteLocalRef(atClass); env->DeleteLocalRef(ctxClass);
    env->DeleteLocalRef(cmClass); env->DeleteLocalRef(cdClass);
    jvm->DetachCurrentThread();
}

// ─── Mkdir helper ─────────────────────────────────────────────────────────────
static void mkdir_p(const char* path) {
    char tmp[256]; snprintf(tmp, sizeof(tmp), xorstr_("%s"), path);
    for (char* p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = '\0'; sc_mkdir(tmp, 0777); *p = '/'; }
    }
    sc_mkdir(tmp, 0777);
}

// ─── HWID persistence (matches draw.h) ───────────────────────────────────────
static void SaveHwidToFile(const std::string& uuid) {
    if (uuid.empty()) return;
    sc_mkdir(xorstr_("/sdcard/RyukoBSMod"), 0777);
    sc_mkdir(xorstr_("/sdcard/RyukoBSMod/files"), 0777);
    int fd = sc_open(UUID_SAVE_PATH.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) { sc_write(fd, uuid.c_str(), uuid.size()); sc_close(fd); }
}
static std::string LoadHwidFromFile() {
    int fd = sc_open(UUID_SAVE_PATH.c_str(), O_RDONLY, 0);
    if (fd < 0) return xorstr_("");
    char buf[64] = {};
    int i = 0;
    char c;
    while (i < (int)sizeof(buf) - 1) {
        ssize_t n = sc_read(fd, &c, 1);
        if (n <= 0 || c == '\n') break;
        buf[i++] = c;
    }
    buf[i] = '\0';
    sc_close(fd);
    return std::string(buf);
}

// ─── Key persistence ──────────────────────────────────────────────────────────
static void SaveKeyToFile(const std::string& key) {
    if (key.empty()) return;
    sc_mkdir(xorstr_("/sdcard/RyukoBSMod"), 0777);
    sc_mkdir(xorstr_("/sdcard/RyukoBSMod/key"), 0777);
    int fd = sc_open(KEY_SAVE_PATH.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) { sc_write(fd, key.c_str(), key.size()); sc_close(fd); }
}
static std::string LoadKeyFromFile() {
    int fd = sc_open(KEY_SAVE_PATH.c_str(), O_RDONLY, 0);
    if (fd < 0) return xorstr_("");
    char buf[64] = {};
    int i = 0;
    char c;
    while (i < (int)sizeof(buf) - 1) {
        ssize_t n = sc_read(fd, &c, 1);
        if (n <= 0 || c == '\n') break;
        buf[i++] = c;
    }
    buf[i] = '\0';
    sc_close(fd);
    return std::string(buf);
}

// ─── SaveConfig / LoadConfig ───────────────────────────────────────────────────
static bool SaveConfig() {
    sc_mkdir(xorstr_("/sdcard/RyukoBSMod"), 0777);
    sc_mkdir(xorstr_("/sdcard/RyukoBSMod/config"), 0777);
    int fd = sc_open(CONFIG_SAVE_PATH.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return false;
    for (auto& kv : sync_bool) {
        // Never persist premium-only bypass flags — prevents raw-file bypass
        if (kv.first == xorstr_("bBypassPlugin") || kv.first == xorstr_("bBypassGameAndReport")) continue;
        sc_writef(fd, xorstr_("b|%s|%d\n"), kv.first.c_str(), kv.second ? 1 : 0);
    }
    for (auto& kv : sync_float)
        sc_writef(fd, xorstr_("f|%s|%.6f\n"), kv.first.c_str(), kv.second);
    for (auto& kv : sync_int)
        sc_writef(fd, xorstr_("i|%s|%d\n"), kv.first.c_str(), kv.second);
    // Save ESP colors (sync_colors map)
    for (auto& kv : sync_colors)
        sc_writef_large(fd, xorstr_("v|%s|%.6f|%.6f|%.6f|%.6f\n"), kv.first.c_str(),
                kv.second.x, kv.second.y, kv.second.z, kv.second.w);
    sc_writef(fd, xorstr_("x|enableRainbow|%d\n"),    enableRainbow     ? 1 : 0);
    sc_writef(fd, xorstr_("x|enableRainbowWall|%d\n"), enableRainbowWall ? 1 : 0);
    for (auto& e : g_skin_list)
        sc_writef(fd, xorstr_("s|%s|%d\n"), e.name.c_str(), e.selected_idx);
    sc_close(fd);
    push_realtime_log_line(xorstr_("[CFG] Config saved."));
    return true;
}

static void LoadConfig() {
    int fd = sc_open(CONFIG_SAVE_PATH.c_str(), O_RDONLY, 0);
    if (fd < 0) return;
    char line[512];
    while (sc_readline(fd, line, sizeof(line))) {
        char type[4], key[128];
        if (sscanf(line, xorstr_("%3[^|]|%127[^|]|"), type, key) != 2) continue;
        char* valPtr = strchr(strchr(line, '|') + 1, '|');
        if (!valPtr) continue; valPtr++;
        std::string k(key);
        if (type[0] == 'b') {
            // Never load premium-only bypass flags from config — prevents raw-file bypass
            if (k == xorstr_("bBypassPlugin") || k == xorstr_("bBypassGameAndReport")) continue;
            int v = 0; sscanf(valPtr, xorstr_("%d"), &v);
            if (sync_bool.count(k)) sync_bool[k] = (v != 0);
        } else if (type[0] == 'f') {
            float v = 0.f; sscanf(valPtr, xorstr_("%f"), &v);
            if (sync_float.count(k)) sync_float[k] = v;
        } else if (type[0] == 'i') {
            int v = 0; sscanf(valPtr, xorstr_("%d"), &v);
            if (sync_int.count(k)) sync_int[k] = v;
        } else if (type[0] == 'x') {
            int v = 0; sscanf(valPtr, xorstr_("%d"), &v);
            if      (k == xorstr_("enableRainbow"))     enableRainbow     = (v != 0);
            else if (k == xorstr_("enableRainbowWall")) enableRainbowWall = (v != 0);
        } else if (type[0] == 'v') {
            // ESP colors (sync_colors map)
            float r = 0, g = 0, b = 0, a = 1.f;
            if (sscanf(valPtr, xorstr_("%f|%f|%f|%f"), &r, &g, &b, &a) >= 3)
                if (sync_colors.count(k)) sync_colors[k] = ImVec4(r, g, b, a);
        } else if (type[0] == 's') {
            int sel = 0; sscanf(valPtr, xorstr_("%d"), &sel);
            g_saved_skin_selections[k] = sel;
            for (auto& e : g_skin_list) {
                if (e.name == k) {
                    if (sel >= 0 && sel < (int)e.skins.size())
                        e.selected_idx = sel;
                    break;
                }
            }
        }
    }
    sc_close(fd);
    if (g_skin_list_loaded) WriteSkinSelections();
    push_realtime_log_line(xorstr_("[CFG] Config loaded."));
}

// ─── Device name ──────────────────────────────────────────────────────────────
static std::string getDeviceName() {
    static std::string s_cached;
    if (s_cached.empty()) {
        char model[PROP_VALUE_MAX] = {};
        __system_property_get(xorstr_("ro.product.model"), model);
        s_cached = model;
    }
    return s_cached;
}

// ─── Crypto / HWID (matches draw.h exactly) ──────────────────────────────────
static std::string GetMD5Hash(const std::string& input) {
    unsigned char digest[MD5_DIGEST_LENGTH];
    MD5((unsigned char*)input.c_str(), input.size(), digest);
    std::ostringstream ss;
    for (int i = 0; i < MD5_DIGEST_LENGTH; i++)
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)digest[i];
    return ss.str();
}

static std::string GetHMACSHA256(const std::string& key, const std::string& data) {
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int  digest_len = 0;
    HMAC(EVP_sha256(),
         key.c_str(),  static_cast<int>(key.size()),
         reinterpret_cast<const unsigned char*>(data.c_str()), data.size(),
         digest, &digest_len);
    std::ostringstream ss;
    for (unsigned int i = 0; i < digest_len; i++)
        ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(digest[i]);
    return ss.str();
}

static std::string GetCleanUUID_RBS() {
    JNIEnv* env; jvm->AttachCurrentThread(&env, NULL);
    jclass    atClass  = env->FindClass(xorstr_("android/app/ActivityThread"));
    jmethodID currentAT= env->GetStaticMethodID(atClass, xorstr_("currentActivityThread"),
                                                 xorstr_("()Landroid/app/ActivityThread;"));
    jobject   at       = env->CallStaticObjectMethod(atClass, currentAT);
    jmethodID getApp   = env->GetMethodID(atClass, xorstr_("getApplication"),
                                          xorstr_("()Landroid/app/Application;"));
    jobject   app      = env->CallObjectMethod(at, getApp);
    std::string raw_id = GetAndroidID(env, app);
    raw_id += GetDeviceModel(env);
    raw_id += GetDeviceBrand(env);
    std::string final_uuid = GetDeviceUniqueIdentifier(env, raw_id.c_str());
    jvm->DetachCurrentThread();
    return final_uuid;
}

static void UpdateHardwareId() {
    if (cached_uuid.empty()) {
        std::string loaded = LoadHwidFromFile();
        if (loaded.empty()) {
            std::string gen = GetCleanUUID_RBS();
            SaveHwidToFile(gen);
            cached_uuid = LoadHwidFromFile();
        } else {
            cached_uuid = loaded;
        }
    } else {
        std::string saved = LoadHwidFromFile();
        if (saved != cached_uuid) cached_uuid = saved;
    }
}

static std::string GenerateSecuritySignature_RBS(const std::string& hwid, const std::string& version) {
    std::string secret = xorstr_("SJSIDIIDJEJRKRKRKKRDIIDIDKDKDKDKFKTJTJJFJFJJFFKFKKFKFKFKFIDIR");
    std::string data   = std::string(xorstr_("hwid=")) + hwid + version;
    return GetHMACSHA256(secret, data);
}

static std::string GetKeyGeneratorLink_RBS(const std::string& uuid) {
    std::string sig = GenerateSecuritySignature_RBS(uuid, myLauncherVersion);
    return std::string(xorstr_("https://ryukobs-hacks.up.railway.app/?hwid="))
         + uuid + xorstr_("&v=") + myLauncherVersion + xorstr_("&signature=") + sig;
}

// ─── VerifyKeyWithServer_RBS (CURL + MD5 HMAC, matches draw.h) ───────────────
static bool VerifyKeyWithServer_RBS(const std::string& key, const std::string& uuid) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        snprintf(auth_status, sizeof(auth_status), xorstr_("Error: CURL failed to initialize"));
        return false;
    }
    char  errbuf[CURL_ERROR_SIZE]; errbuf[0] = 0;
    char* ek = curl_easy_escape(curl, key.c_str(), key.length());
    char* eu = curl_easy_escape(curl, uuid.c_str(), uuid.length());
    if (!ek || !eu) {
        if (ek) curl_free(ek); if (eu) curl_free(eu);
        curl_easy_cleanup(curl);
        snprintf(auth_status, sizeof(auth_status), xorstr_("Error: URL Encoding failed"));
        return false;
    }
    long long req_ts = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::system_clock::now().time_since_epoch()).count();
    std::string req_ts_str = std::to_string(req_ts);
    std::string req_sign_data = key + xorstr_(":") + uuid + xorstr_(":") + req_ts_str;
    std::string req_sign_key  = xorstr_("SJSIDIIDJEJRKRKRKKRDIIDIDKDKDKDKFKTJTJJFJFJJFFKFKKFKFKFKFIDIR");
    std::string req_sig = GetHMACSHA256(req_sign_key, req_sign_data);
    char* ets = curl_easy_escape(curl, req_ts_str.c_str(), req_ts_str.length());
    char* esig = curl_easy_escape(curl, req_sig.c_str(), req_sig.length());
    std::string url = xorstr_("https://ryukobs-hacks.up.railway.app/verify?key=");
    url += ek; url += xorstr_("&hwid="); url += eu;
    if (ets)  { url += xorstr_("&ts=");  url += ets;  curl_free(ets);  }
    if (esig) { url += xorstr_("&sig="); url += esig; curl_free(esig); }
    curl_free(ek); curl_free(eu);
    struct MemoryStruct chunk{}; chunk.memory = (char*)malloc(1); chunk.size = 0;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)&chunk);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, xorstr_("libcurl-agent/1.0"));
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errbuf);
    CURLcode res    = curl_easy_perform(curl);
    bool isSuccess  = false;
    if (res == CURLE_OK) {
        using json = nlohmann::json;
        auto data  = json::parse(chunk.memory, nullptr, false);
        if (data.is_discarded()) {
            snprintf(auth_status, sizeof(auth_status), xorstr_("Bad Server Response!"));
        } else if (data.contains(xorstr_("sig")) && data.contains(xorstr_("ts"))) {
            bool        sv   = data.value(xorstr_("success"), false);
            std::string sm   = data.value(xorstr_("message"), std::string(""));
            std::string sts  = data[xorstr_("ts")].get<std::string>();
            std::string ssig = data[xorstr_("sig")].get<std::string>();
            std::string tier = data.value(xorstr_("tier"), std::string(xorstr_("free")));
            // Sanitize tier to only known values to prevent injection
            if (tier != xorstr_("vip") && tier != xorstr_("tester")) tier = xorstr_("free");
            std::string SALT = xorstr_("sksoosirkdkeoeoKKAKKAKSKDjdjdjrjjrjrjrjrjr0292838383kdkdk");
            std::string raw  = (sv ? xorstr_("true") : xorstr_("false")) + sts + uuid + tier;
            std::string csig = GetHMACSHA256(SALT, raw);
            if (csig == ssig) {
                long long ts_val = std::stoll(sts);
                long long now    = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::system_clock::now().time_since_epoch()).count();
                if (std::abs(now - ts_val) < 300000LL) {
                    if (sv) {
                        // Store tier — covered by the hash so it can't be spoofed
                        g_key_tier   = tier;
                        g_is_premium = (tier == xorstr_("vip") || tier == xorstr_("tester"));
                        // Free users: force bypass flags off regardless of config
                        if (!g_is_premium) {
                            sync_bool[xorstr_("bBypassPlugin")]        = false;
                            sync_bool[xorstr_("bBypassGameAndReport")] = false;
                        }
                        snprintf(auth_status, sizeof(auth_status), xorstr_("%s"),
                                 sm.empty() ? xorstr_("Login Successful!") : sm.c_str());
                        auth_state.store(AUTH_SUCCESS);
                        SaveKeyToFile(key);
                        isSuccess = true;
                        push_realtime_log_line(xorstr_("[AUTH] Login successful."));
                    } else {
                        snprintf(auth_status, sizeof(auth_status), xorstr_("%s"),
                                 sm.empty() ? xorstr_("Login Failed") : sm.c_str());
                        push_realtime_log_line(std::string(xorstr_("[AUTH] Failed: ")) + sm);
                    }
                } else {
                    snprintf(auth_status, sizeof(auth_status), xorstr_("Security: Response Expired"));
                }
            } else {
                snprintf(auth_status, sizeof(auth_status), xorstr_("Security: Hash Mismatch Detected"));
            }
        } else {
            snprintf(auth_status, sizeof(auth_status), xorstr_("Server Error: Invalid Protocol"));
        }
    } else {
        size_t len = strlen(errbuf);
        if (len > 0) snprintf(auth_status, sizeof(auth_status), xorstr_("CURL %d: %s"), res, errbuf);
        else         snprintf(auth_status, sizeof(auth_status), xorstr_("CURL Error Code: %d"), res);
    }
    free(chunk.memory); curl_easy_cleanup(curl);
    return isSuccess;
}

// ─── CheckVersion_RBS (matches draw.h exactly) ───────────────────────────────
static bool CheckVersion_RBS(const std::string& current_version) {
    CURL* curl = curl_easy_init();
    if (!curl) return true;
    struct MemoryStruct chunk{}; chunk.memory = (char*)malloc(1); chunk.size = 0;
    std::string url = xorstr_("https://ryukobs-hacks.up.railway.app/version?v=") + current_version;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)&chunk);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    CURLcode res  = curl_easy_perform(curl);
    bool isValid  = true;
    if (res == CURLE_OK) {
        using json = nlohmann::json;
        auto result = json::parse(chunk.memory, nullptr, false);
        if (!result.is_discarded() && result.contains(xorstr_("sig")) && result.contains(xorstr_("ts"))) {
            bool        sv   = result.value(xorstr_("valid"), false);
            std::string sm   = result.value(xorstr_("message"), std::string(""));
            std::string sts  = result[xorstr_("ts")].get<std::string>();
            std::string ssig = result[xorstr_("sig")].get<std::string>();
            std::string SALT = xorstr_("039393oekdkdkdodoododkdkdkkdkdkdkdkdkkdejjejej3");
            std::string raw  = (sv ? xorstr_("true") : xorstr_("false")) + sts + current_version;
            std::string csig = GetHMACSHA256(SALT, raw);
            if (csig == ssig) {
                isValid = sv;
                if (!isValid && !sm.empty())
                    snprintf(auth_status, sizeof(auth_status), xorstr_("%s"), sm.c_str());
            } else {
                isValid = false;
                snprintf(auth_status, sizeof(auth_status), xorstr_("Security: Version check tampered!"));
            }
        } else if (result.is_discarded()) {
            isValid = false;
        }
    }
    free(chunk.memory); curl_easy_cleanup(curl);
    return isValid;
}



// ─── ESP overlay ─────────────────────────────────────────────────────────────
struct My_Patches { MemoryPatch Recoil,Magic,Assist,Smooth; } hexPatches;
static bool recoil = false, magic = false, assist = false, smooth = false;

// ── visiblePlayerss: pill overlay showing count of enemies watching the player ──
void visiblePlayerss(ImDrawList* draw) {
    static const std::string k_head = xorstr_("head");
    if (!sync_bool[xorstr_("bESP")]) return;
    const auto& valid_entities = get_frame_entities();
    // Filter to entities with a head bone
    std::vector<Entity> entities;
    entities.reserve(valid_entities.size());
    for (const auto& e : valid_entities) {
        if (e.bones.count(k_head)) entities.push_back(e);
    }
    // Sort only every 3 frames for FPS savings
    static int vis_frame_ctr = 0;
    static std::vector<Entity> vis_cache;
    if (vis_frame_ctr == 0 || vis_cache.empty()) {
        std::sort(entities.begin(), entities.end(),
            [&](const Entity& a, const Entity& b) {
                return a.bones.at(k_head)[2] < b.bones.at(k_head)[2]; });
        if ((int)entities.size() > 20) entities.resize(20);
        vis_cache = entities;
    } else {
        entities = vis_cache;
    }
    vis_frame_ctr = (vis_frame_ctr + 1) % 3;

    int visible = 0;
    for (const Entity& e : entities)
        if (!e.is_bot && e.is_visible) visible++;

    bool  danger   = (visible > 0);
    float fontSize = 20.0f;
    float centerX  = Width  / 2.0f;
    float pillY    = 108.0f;
    float pillH    = 26.0f;
    float padX     = 18.0f;
    float radius   = pillH * 0.5f;

    char pillTxt[64];
    if (danger)
        snprintf(pillTxt, sizeof(pillTxt), "  %d PLAYER(S) WATCHING YOU  ", visible);
    else
        snprintf(pillTxt, sizeof(pillTxt), "  YOU ARE SAFE  ");

    ImVec2 textSize = CalcTextSize2(pillTxt, nullptr, fontSize);
    float pillW     = textSize.x + padX * 2.0f;
    float pillX     = centerX - pillW * 0.5f;

    ImU32 bgColor  = danger ? IM_COL32(140,20,20,220)  : IM_COL32(18,110,38,210);
    ImU32 rimColor = danger ? IM_COL32(255,60,60,200)  : IM_COL32(50,220,90,190);

    draw->AddRectFilled(ImVec2(pillX,pillY), ImVec2(pillX+pillW,pillY+pillH), bgColor, radius);
    draw->AddRect      (ImVec2(pillX,pillY), ImVec2(pillX+pillW,pillY+pillH), rimColor, radius, 0, 1.4f);
    draw->AddText(NULL, fontSize,
        ImVec2(pillX + padX, pillY + (pillH - textSize.y)*0.5f),
        IM_COL32(255,255,255,240), pillTxt);
}

// ── noMore: full ESP overlay (skeleton, lines, labels, box, aim, fov circle) ──
void noMore(ImDrawList* draw) {
    // Static key cache — deobfuscated once, reused every frame
    static const std::string k_head             = xorstr_("head");
    static const std::string k_spine            = xorstr_("spine");
    static const std::string k_spine1           = xorstr_("spine1");
    static const std::string k_r_upperarm       = xorstr_("limbs_r_upperarm");
    static const std::string k_r_forearm        = xorstr_("limbs_r_forearm");
    static const std::string k_r_hand           = xorstr_("limbs_r_hand");
    static const std::string k_r_thigh          = xorstr_("limbs_r_thigh");
    static const std::string k_r_calf           = xorstr_("limbs_r_calf");
    static const std::string k_l_upperarm       = xorstr_("limbs_l_upperarm");
    static const std::string k_l_forearm        = xorstr_("limbs_l_forearm");
    static const std::string k_l_hand           = xorstr_("limbs_l_hand");
    static const std::string k_l_thigh          = xorstr_("limbs_l_thigh");
    static const std::string k_l_calf           = xorstr_("limbs_l_calf");
    static const std::string k_r_foot           = xorstr_("limbs_r_foot");
    static const std::string k_l_foot           = xorstr_("limbs_l_foot");
    static const std::string k_r_toe            = xorstr_("limbs_r_toe");
    static const std::string k_l_toe            = xorstr_("limbs_l_toe");
    static const std::string k_cESP_Skeleton    = xorstr_("cESP_Skeleton");
    static const std::string k_cESP_SkelHid     = xorstr_("cESP_SkeletonHidden");
    static const std::string k_cESP_LineBots    = xorstr_("cESP_LineBots");
    static const std::string k_cESP_LineBotsHid = xorstr_("cESP_LineBotsHidden");
    static const std::string k_cESP_Line        = xorstr_("cESP_Line");
    static const std::string k_cESP_LineHid     = xorstr_("cESP_LineHidden");
    static const std::string k_cESP_Box         = xorstr_("cESP_Box");
    static const std::string k_cESP_BoxHid      = xorstr_("cESP_BoxHidden");

    if (!sync_bool[xorstr_("bESP")]) return;

    const auto& all_entities = get_frame_entities();
    float espFontSize = ImGui::GetFontSize() * 0.43f;

    // Cache sync flags + colors ONCE before entity loop
    const bool  do_skeleton  = sync_bool[xorstr_("bESP_Skeleton")];
    const bool  do_line_bots = sync_bool[xorstr_("bESP_LineBots")];
    const bool  do_line      = sync_bool[xorstr_("bESP_Line")];
    const bool  do_snapline  = sync_bool[xorstr_("bAIM_SnapLine")];
    const bool  do_magic     = sync_bool[xorstr_("bMagic")];
    const bool  do_teamid    = sync_bool[xorstr_("bESP_TeamID")];
    const bool  do_name      = sync_bool[xorstr_("bESP_Name")];
    const bool  do_distance  = sync_bool[xorstr_("bESP_Distance")];
    const bool  do_health    = sync_bool[xorstr_("bESP_Health")];
    const bool  do_box       = sync_bool[xorstr_("bESP_Box")];
    const bool  do_danger    = sync_bool[xorstr_("bESP_DangerCircle")];
    const float thickness    = sync_float[xorstr_("fESP_LineThickness")];
    const float aimFov       = sync_float[xorstr_("fAIM_Fov")];

    auto col32 = [](const ImVec4& v) -> ImU32 {
        return IM_COL32((int)(v.x*255),(int)(v.y*255),(int)(v.z*255),(int)(v.w*255));
    };
    const ImU32 skeletonCol    = col32(sync_colors[k_cESP_Skeleton]);
    const ImU32 skeletonHidCol = col32(sync_colors[k_cESP_SkelHid]);
    const ImU32 lineBotCol     = col32(sync_colors[k_cESP_LineBots]);
    const ImU32 lineBotHidCol  = col32(sync_colors[k_cESP_LineBotsHid]);
    const ImU32 lineCol        = col32(sync_colors[k_cESP_Line]);
    const ImU32 lineHidCol     = col32(sync_colors[k_cESP_LineHid]);

    // Filter + cap entities
    std::vector<Entity> valid_entities;
    valid_entities.reserve(all_entities.size());
    for (const auto& e : all_entities)
        if (e.bones.count(k_head)) valid_entities.push_back(e);

    // Sort only every 3 frames
    static int nm_frame_ctr = 0;
    static std::vector<Entity> nm_cache;
    if (nm_frame_ctr == 0 || nm_cache.empty()) {
        std::sort(valid_entities.begin(), valid_entities.end(),
            [&](const Entity& a, const Entity& b) {
                return a.bones.at(k_head)[2] < b.bones.at(k_head)[2]; });
        if ((int)valid_entities.size() > 20) valid_entities.resize(20);
        nm_cache = valid_entities;
    } else {
        valid_entities = nm_cache;
    }
    nm_frame_ctr = (nm_frame_ctr + 1) % 3;

    const int    esp_point    = sync_int[xorstr_("iESP_Point")];
    const float  half_w       = Width  * 0.5f;
    const float  half_h       = Height * 0.5f;
    const ImVec2 screenCenter(half_w, half_h);
    const ImVec2 From_bottom(half_w, (float)Height);
    const ImVec2 From_center(half_w, half_h);
    const ImVec2 From_top   (half_w, 0.0f);

    int players = 0, bots = 0;

    for (const Entity& e : valid_entities) {
        if (e.is_bot) bots++; else players++;
        if (!e.is_on_screen) continue;

        // Feature 11: distance filter — skip entities beyond max distance
        {
            const float maxD = sync_float[xorstr_("fESP_MaxDistance")];
            if (maxD > 0.f && e.bones.count(k_head) && e.bones.count(k_l_calf) && e.bones.count(k_r_calf)) {
                ImVec2 hd = ToImVec2(e.bones.at(k_head));
                ImVec2 fl = ToImVec2(e.bones.at(k_l_calf));
                ImVec2 fr = ToImVec2(e.bones.at(k_r_calf));
                float  oh = ((fl.y > fr.y) ? fl.y : fr.y) - hd.y;
                float  dd = 200.f / (oh > 0.f ? oh : 1.f);
                if (dd > maxD) continue;
            }
        }

        ImVec2 From;
        switch (esp_point) {
            case 0:  From = From_bottom; break;
            case 1:  From = From_center; break;
            default: From = From_top;    break;
        }

        // ── Skeleton ───────────────────────────────────────────────────────
        if (do_skeleton) {
            bool has_all = e.bones.count(k_head)      && e.bones.count(k_spine)
                        && e.bones.count(k_r_upperarm) && e.bones.count(k_r_forearm)
                        && e.bones.count(k_r_hand)     && e.bones.count(k_r_thigh)
                        && e.bones.count(k_r_calf)     && e.bones.count(k_l_upperarm)
                        && e.bones.count(k_l_forearm)  && e.bones.count(k_l_hand)
                        && e.bones.count(k_l_thigh)    && e.bones.count(k_l_calf)
                        && e.bones.count(k_r_foot)     && e.bones.count(k_l_foot)
                        && e.bones.count(k_r_toe)      && e.bones.count(k_l_toe);
            if (has_all) {
                auto head          = ToImVec2(e.bones.at(k_head));
                auto spine         = ToImVec2(e.bones.at(k_spine));
                auto ru            = ToImVec2(e.bones.at(k_r_upperarm));
                auto rf            = ToImVec2(e.bones.at(k_r_forearm));
                auto rh            = ToImVec2(e.bones.at(k_r_hand));
                auto rt            = ToImVec2(e.bones.at(k_r_thigh));
                auto rc            = ToImVec2(e.bones.at(k_r_calf));
                auto rft           = ToImVec2(e.bones.at(k_r_foot));
                auto rto           = ToImVec2(e.bones.at(k_r_toe));
                auto lu            = ToImVec2(e.bones.at(k_l_upperarm));
                auto lf            = ToImVec2(e.bones.at(k_l_forearm));
                auto lh            = ToImVec2(e.bones.at(k_l_hand));
                auto lt            = ToImVec2(e.bones.at(k_l_thigh));
                auto lc            = ToImVec2(e.bones.at(k_l_calf));
                auto lft           = ToImVec2(e.bones.at(k_l_foot));
                auto lto           = ToImVec2(e.bones.at(k_l_toe));
                ImVec2 chest((ru.x+lu.x)*0.5f, (ru.y+lu.y)*0.5f);
                ImU32 lcolor = e.is_visible ? skeletonCol : skeletonHidCol;
                draw->AddLine(head,  chest, lcolor, thickness);
                draw->AddLine(chest, spine, lcolor, thickness);
                draw->AddLine(chest, ru,    lcolor, thickness);  draw->AddLine(chest, lu,  lcolor, thickness);
                draw->AddLine(ru,    rf,    lcolor, thickness);  draw->AddLine(lu,    lf,  lcolor, thickness);
                draw->AddLine(rf,    rh,    lcolor, thickness);  draw->AddLine(lf,    lh,  lcolor, thickness);
                draw->AddLine(spine, rt,    lcolor, thickness);  draw->AddLine(spine, lt,  lcolor, thickness);
                draw->AddLine(rt,    rc,    lcolor, thickness);  draw->AddLine(lt,    lc,  lcolor, thickness);
                draw->AddLine(rc,    rft,   lcolor, thickness);  draw->AddLine(lc,    lft, lcolor, thickness);
                draw->AddLine(rft,   rto,   lcolor, thickness);  draw->AddLine(lft,   lto, lcolor, thickness);
            }
        }

        ImVec2 To(ToImVec2(e.bones.at(k_head)));

        // ── Snap / direction lines ─────────────────────────────────────────
        if (e.is_bot) {
            if (do_line_bots)
                draw->AddLine(From, To, e.is_visible ? lineBotCol : lineBotHidCol, thickness);
        } else {
            if (do_line)
                draw->AddLine(From, To, e.is_visible ? lineCol : lineHidCol, thickness);
        }
/*
        if (do_snapline) {
            float dx = To.x - screenCenter.x, dy = To.y - screenCenter.y;
            if (e.is_visible && sqrtf(dx*dx+dy*dy) <= aimFov)
                draw->AddLine(screenCenter, To, IM_COL32(255,255,0,255), thickness);
        }
*/
        // ── Magic bullet FOV indicator ─────────────────────────────────────
        if (do_magic && e.is_visible && e.bones.count(k_head)) {
            ImVec2 eh = ToImVec2(e.bones.at(k_head));
            float  dx = eh.x - screenCenter.x, dy = eh.y - screenCenter.y;
            if (sqrtf(dx*dx+dy*dy) <= magicBulletRadius) {
                draw->AddCircle(eh, 15.0f, IM_COL32(255,100,0,200), 16, 2.0f);
                draw->AddText(ImVec2(eh.x+20,eh.y-10), IM_COL32(255,100,0,255), "MAGIC");
            }
        }

        // ── Info label + HP/Armor bar ──────────────────────────────────────
        if ((do_teamid||do_name||do_distance||do_health)
            && e.bones.count(k_head) && e.bones.count(k_l_calf) && e.bones.count(k_r_calf)) {

            ImVec2 head   = ToImVec2(e.bones.at(k_head));
            ImVec2 foot_l = ToImVec2(e.bones.at(k_l_calf));
            ImVec2 foot_r = ToImVec2(e.bones.at(k_r_calf));
            ImVec2 feet   = (foot_l.y > foot_r.y) ? foot_l : foot_r;

            float origH  = feet.y - head.y;
            float topY   = head.y - origH * 0.12f;
            float dist   = 200.0f / (origH > 0.f ? origH : 1.f);

            std::string tag      = e.is_knocked ? (e.is_bot ? "KNOCK BOT" : "KNOCK PLAYER") : (e.is_bot ? "BOT" : e.entity_name);
            std::string teamText = std::to_string((int)e.team_id);
            std::string distText = std::to_string((int)dist) + "m";

            bool  isVis   = e.is_visible;
            ImU32 visCol  = isVis ? IM_COL32(255,50,50,255)   : IM_COL32(50,220,90,255);
            ImU32 visBgC  = isVis ? IM_COL32(139,0,0,255)     : IM_COL32(10,14,10,215);
            ImU32 rimC    =         IM_COL32(60,200,80,90);

            float infSz  = espFontSize / 1.35f;
            float smSz   = infSz * 0.76f;
            float hpBarH = 3.5f, padX = 6.0f, padY = 4.0f;

            ImVec2 nameSz = CalcTextSize2(tag.c_str(),      nullptr, infSz);
            ImVec2 distSz = CalcTextSize2(distText.c_str(), nullptr, smSz);
            ImVec2 teamSz = CalcTextSize2(teamText.c_str(), nullptr, smSz);

            float dotR   = infSz * 0.30f;
            float dotD   = dotR * 2.0f + 4.0f;
            float teamBW = do_teamid   ? (teamSz.x + 8.0f + 4.0f) : 0.0f;
            float distBW = do_distance ? (distSz.x + 8.0f + 4.0f) : 0.0f;
            float rowH   = fmaxf(nameSz.y, dotD);
            float panelW = dotD + teamBW + nameSz.x + distBW + padX*2.0f;
            float panelH = padY + rowH + (do_health ? 3.0f + hpBarH : 0.0f) + padY;

            float panelBotY = topY - 12.0f;
            float panelTopY = panelBotY - panelH;
            ImVec2 pMin(head.x - panelW*0.5f, panelTopY);
            ImVec2 pMax(pMin.x + panelW,       panelBotY);

            // Leader line from panel center-bottom → head
            draw->AddLine(ImVec2(pMin.x+panelW*0.5f, pMax.y), head, visCol, 1.0f);
            draw->AddCircleFilled(head, 2.5f, visCol);

            draw->AddRectFilled(pMin, pMax, visBgC, 4.0f);
            draw->AddRect      (pMin, pMax, rimC,   4.0f, 0, 1.2f);

            float cx = pMin.x + padX;
            float cy = panelTopY + padY + (rowH - infSz)*0.5f;

            // Visibility dot
            float dotCX = cx + dotR, dotCY = panelTopY + padY + rowH*0.5f;
            draw->AddCircleFilled(ImVec2(dotCX, dotCY), dotR+1.5f, IM_COL32(0,0,0,120));
            draw->AddCircleFilled(ImVec2(dotCX, dotCY), dotR, visCol);
            cx += dotD;

            // Team badge
            if (do_teamid) {
                float bW = teamSz.x + 8.0f, bH = rowH, bY = panelTopY + padY;
                draw->AddRectFilled(ImVec2(cx,bY), ImVec2(cx+bW,bY+bH), IM_COL32(190,85,0,220), 3.0f);
                draw->AddText(NULL, smSz, ImVec2(cx+(bW-teamSz.x)*0.5f+1, bY+(bH-teamSz.y)*0.5f+1), IM_COL32(0,0,0,140),   teamText.c_str());
                draw->AddText(NULL, smSz, ImVec2(cx+(bW-teamSz.x)*0.5f,   bY+(bH-teamSz.y)*0.5f),   IM_COL32(255,255,255,255), teamText.c_str());
                cx += bW + 4.0f;
            }

            // Name
            if (do_name) {
                ImU32 nc = e.is_knocked ? IM_COL32(255,160,50,255)
                         : (e.is_bot   ? IM_COL32(150,195,255,255)
                                       : IM_COL32(255,255,255,255));
                draw->AddText(NULL, infSz, ImVec2(cx+1,cy+1), IM_COL32(0,0,0,180), tag.c_str());
                draw->AddText(NULL, infSz, ImVec2(cx,  cy),   nc,                  tag.c_str());
                cx += nameSz.x + 4.0f;
            }

            // Distance
            if (do_distance) {
                float dY = panelTopY + padY + (rowH - smSz)*0.5f;
                draw->AddCircleFilled(ImVec2(cx+2.0f, dY+smSz*0.5f), 1.5f, IM_COL32(140,140,140,180));
                cx += 6.0f;
                draw->AddText(NULL, smSz, ImVec2(cx+1,dY+1), IM_COL32(0,0,0,150),      distText.c_str());
                draw->AddText(NULL, smSz, ImVec2(cx,  dY),   IM_COL32(200,200,200,230), distText.c_str());
            }

            // HP + Armor bar
            if (do_health) {
                float armorPct  = e.max_armor  > 0.f ? std::min(e.is_armor  / e.max_armor,  1.f) : 0.f;
                float maxHp     = e.max_health > 0.f ? e.max_health : 125.f;
                float hpPct     = std::min(e.is_health / maxHp, 1.f);
                float barX1 = pMin.x + padX, barX2 = pMax.x - padX;
                float barW  = barX2 - barX1;
                float barY  = pMax.y - padY - hpBarH;
                draw->AddRectFilled(ImVec2(barX1,barY), ImVec2(barX2,barY+hpBarH), IM_COL32(0,0,0,160), 2.0f);
                float arW = barW * armorPct;
                if (armorPct > 0.f)
                    draw->AddRectFilled(ImVec2(barX1,barY), ImVec2(barX1+arW,barY+hpBarH), IM_COL32(100,60,220,255), 2.0f);
                if (hpPct > 0.f) {
                    float hW  = (barW-arW)*hpPct;
                    ImU32 hcl = e.is_knocked          ? IM_COL32(255,50,50,255)
                              : hpPct > 0.6f          ? IM_COL32(60,230,100,255)
                              :                         IM_COL32(255,200,50,255);
                    draw->AddRectFilled(ImVec2(barX1+arW,barY), ImVec2(barX1+arW+hW,barY+hpBarH), hcl, 2.0f);
                }
            }
        }

        // ── Corner box ESP ─────────────────────────────────────────────────
        if (do_box && e.bones.count(k_head) && e.bones.count(k_l_calf) && e.bones.count(k_r_calf)) {
            ImVec2 bh = ToImVec2(e.bones.at(k_head));
            ImVec2 fl = ToImVec2(e.bones.at(k_l_calf));
            ImVec2 fr = ToImVec2(e.bones.at(k_r_calf));
            float  bH = fabsf(((fl.y+fr.y)*0.5f) - bh.y)*2.0f;
            float  bW = bH * 0.5f;
            ImVec2 tl(bh.x-bW*0.5f, bh.y-bH*0.2f);
            ImVec2 br2(tl.x+bW, tl.y+bH);
            ImVec2 tr(br2.x,tl.y), bl(tl.x,br2.y);
            ImU32  bc = e.is_visible ? col32(sync_colors[k_cESP_Box]) : col32(sync_colors[k_cESP_BoxHid]);
            float  ll = bW * 0.2f;
            draw->AddLine(tl,  ImVec2(tl.x+ll,tl.y),   bc, thickness);
            draw->AddLine(tl,  ImVec2(tl.x,tl.y+ll),   bc, thickness);
            draw->AddLine(tr,  ImVec2(tr.x-ll,tr.y),   bc, thickness);
            draw->AddLine(tr,  ImVec2(tr.x,tr.y+ll),   bc, thickness);
            draw->AddLine(bl,  ImVec2(bl.x+ll,bl.y),   bc, thickness);
            draw->AddLine(bl,  ImVec2(bl.x,bl.y-ll),   bc, thickness);
            draw->AddLine(br2, ImVec2(br2.x-ll,br2.y), bc, thickness);
            draw->AddLine(br2, ImVec2(br2.x,br2.y-ll), bc, thickness);
        }

        // ── Danger circle ──────────────────────────────────────────────────
        if (do_danger && e.is_visible) {
            draw->AddCircle(To, 30.f, IM_COL32(255,0,0,180), 32, 2.f);
            draw->AddText(ImVec2(To.x-20,To.y+25), IM_COL32(255,0,0,255), "DANGER!");
        }
    }

    // ── Player / Bot counter overlay ──────────────────────────────────────────
     // ── Enhanced Player / Bot Counter ────────────────────────────────────────
    float    ctrFontSize = 20.0f;
    float    centerX     = Width / 2.0f;
    float    pillY       = 68.0f;
    float    pillH       = 26.0f;
    float    pillRadius  = pillH * 0.5f;
    float    padX        = 14.0f;
    float    badgeGap    = 8.0f;

    bool empty = (players + bots == 0);

    if (empty) {
        // Single centered "CLEAR" badge
        const char* safeStr = "  AREA CLEAR  ";
        ImVec2 sz = CalcTextSize2(safeStr, 0, ctrFontSize);
        float px  = centerX - (sz.x + padX * 2.0f) * 0.5f;
        draw->AddRectFilled(ImVec2(px, pillY),
            ImVec2(px + sz.x + padX * 2.0f, pillY + pillH),
            IM_COL32(18, 110, 38, 215), pillRadius); 
        draw->AddRect(ImVec2(px, pillY),
            ImVec2(px + sz.x + padX * 2.0f, pillY + pillH),
            IM_COL32(50, 220, 90, 180), pillRadius, 0, 1.4f);
        draw->AddText(NULL, ctrFontSize, ImVec2(px + padX, pillY + (pillH - sz.y) * 0.5f),
            IM_COL32(255, 255, 255, 240), safeStr);
    } else {
        // Two badges side by side: [P: X] [B: X]
        char pStr[32], bStr[32];
        snprintf(pStr, sizeof(pStr), "  P : %d  ", players);
        snprintf(bStr, sizeof(bStr), "  B : %d  ", bots);
        ImVec2 pSz = CalcTextSize2(pStr, 0, ctrFontSize);
        ImVec2 bSz = CalcTextSize2(bStr, 0, ctrFontSize);
        float totalW = pSz.x + padX * 2.0f + badgeGap + bSz.x + padX * 2.0f;
        float startX = centerX - totalW * 0.5f;

        // Player badge — orange tint
        float px1 = startX;
        draw->AddRectFilled(ImVec2(px1, pillY),
            ImVec2(px1 + pSz.x + padX * 2.0f, pillY + pillH),
            IM_COL32(160, 50, 10, 220), pillRadius);
        draw->AddRect(ImVec2(px1, pillY),
            ImVec2(px1 + pSz.x + padX * 2.0f, pillY + pillH),
            IM_COL32(255, 120, 30, 200), pillRadius, 0, 1.4f);
        draw->AddText(NULL, ctrFontSize, ImVec2(px1 + padX, pillY + (pillH - pSz.y) * 0.5f),
            IM_COL32(255, 200, 150, 255), pStr);

        // Bot badge — gray/blue tint
        float bx1 = px1 + pSz.x + padX * 2.0f + badgeGap;
        draw->AddRectFilled(ImVec2(bx1, pillY),
            ImVec2(bx1 + bSz.x + padX * 2.0f, pillY + pillH),
            IM_COL32(30, 50, 90, 210), pillRadius);
        draw->AddRect(ImVec2(bx1, pillY),
            ImVec2(bx1 + bSz.x + padX * 2.0f, pillY + pillH),
            IM_COL32(80, 130, 220, 180), pillRadius, 0, 1.4f);
        draw->AddText(NULL, ctrFontSize, ImVec2(bx1 + padX, pillY + (pillH - bSz.y) * 0.5f),
            IM_COL32(180, 210, 255, 255), bStr);
    }

    // ── Aim line + FOV circle ─────────────────────────────────────────────────
    update_aim_target();
    if (do_snapline && aim_target_visible)
        draw->AddLine(ImVec2(Width*0.5f,Height*0.5f), aim_target_screen, IM_COL32(220,20,20,255), 2.f);
    bool hasTargets = (players > 0 || bots > 0);
    if (!sync_bool[xorstr_("bAIM_NoTargetHideFov")] || hasTargets) {
        if (sync_bool[xorstr_("bAIM_DrawFov")])
            draw->AddCircle(ImVec2(Width*0.5f,Height*0.5f),
                sync_float[xorstr_("fAIM_Fov")], IM_COL32(220,20,20,200), 0,
                sync_float[xorstr_("fESP_LineThickness")]);
    }
}

// ─── Floating icon snap state ──────────────────────────────────────────────────
static ImVec2 g_iconPos        = ImVec2(-1.f, -1.f);
static bool   g_iconSnapping   = false;
static ImVec2 g_iconSnapTarget = ImVec2(0.f, 0.f);
static bool   g_iconDragging   = false;

// ─── DrawMenu ─────────────────────────────────────────────────────────────────
void DrawMenu(ImGuiIO& io) {
    bool need_sync = false;

    // Throttle passive sync to 5x/sec — only sync immediately when UI changes (need_sync)
    static double s_last_passive_sync = -1.0;
    double now_t = ImGui::GetTime();
    bool   do_passive_sync = (now_t - s_last_passive_sync) >= 0.2;

    // Always update screen dimensions in the map; they sync when triggered below
    static float s_prev_h = 0.f, s_prev_w = 0.f;
    if ((float)Height != s_prev_h || (float)Width != s_prev_w) {
        s_prev_h = (float)Height; s_prev_w = (float)Width;
        sync_float[xorstr_("fHeight")] = s_prev_h;
        sync_float[xorstr_("fWidth")]  = s_prev_w;
        need_sync = true;
    }
    if (do_passive_sync) { s_last_passive_sync = now_t; sync_with_py(); }

    // Cache obfuscated keys once per process so map lookups don't allocate
    // a new deobfuscated std::string on every render frame.
    static const std::string K_ESP            = xorstr_("bESP");
    static const std::string K_ESP_LINE       = xorstr_("bESP_Line");
    static const std::string K_ESP_LINEBOTS   = xorstr_("bESP_LineBots");
    static const std::string K_ESP_BOX        = xorstr_("bESP_Box");
    static const std::string K_ESP_SKEL       = xorstr_("bESP_Skeleton");
    static const std::string K_AIM            = xorstr_("bAIM");
    static const std::string K_AIM_DRAWFOV    = xorstr_("bAIM_DrawFov");
    static const std::string K_AIM_NOTARGET   = xorstr_("bAIM_NoTargetHideFov");
    static const std::string K_ESP_LINETHICK  = xorstr_("fESP_LineThickness");
    static const std::string K_AIM_FOV        = xorstr_("fAIM_Fov");
    (void)K_ESP; (void)K_ESP_LINE; (void)K_ESP_LINEBOTS; (void)K_ESP_BOX;
    (void)K_ESP_SKEL; (void)K_AIM; (void)K_AIM_DRAWFOV; (void)K_AIM_NOTARGET;
    (void)K_ESP_LINETHICK; (void)K_AIM_FOV;

    float scrW = io.DisplaySize.x;
    float scrH = io.DisplaySize.y;
    float minDimension   = fminf(scrW, scrH);
    float baseScreenScale= fmaxf(minDimension / 1080.f, 0.72f);

    static const ImVec4 themeColor = ImVec4(0.90f,0.08f,0.08f,1.f);   // red
    static const ImVec4 themeDim   = ImVec4(0.90f,0.08f,0.08f,0.28f);
    static const ImVec4 bgFrame    = ImVec4(0.12f,0.12f,0.13f,1.f);   // near-black frame
    static const ImVec4 textDim    = ImVec4(0.45f,0.45f,0.48f,1.f);

    // ── 22 global colour pushes ──────────────────────────────────────────────
    ImGui::PushStyleColor(ImGuiCol_WindowBg,             ImVec4(0.04f,0.04f,0.04f,0.98f));  // black
    ImGui::PushStyleColor(ImGuiCol_ChildBg,              ImVec4(0.07f,0.07f,0.07f,1.f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,              bgFrame);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,       ImVec4(0.20f,0.10f,0.10f,1.f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive,        ImVec4(0.28f,0.12f,0.12f,1.f));
    ImGui::PushStyleColor(ImGuiCol_Button,               bgFrame);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,        ImVec4(0.24f,0.10f,0.10f,1.f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,         themeDim);
    ImGui::PushStyleColor(ImGuiCol_Header,               themeDim);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,        ImVec4(0.90f,0.08f,0.08f,0.38f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive,         ImVec4(0.90f,0.08f,0.08f,0.55f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab,           themeColor);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive,     ImVec4(1.f,0.35f,0.35f,1.f));
    ImGui::PushStyleColor(ImGuiCol_CheckMark,            themeColor);
    ImGui::PushStyleColor(ImGuiCol_Separator,            ImVec4(0.20f,0.20f,0.22f,1.f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          ImVec4(0.04f,0.04f,0.04f,0.98f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        ImVec4(0.22f,0.14f,0.14f,1.f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.36f,0.16f,0.16f,1.f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg,              ImVec4(0.07f,0.07f,0.07f,1.f));
    ImGui::PushStyleColor(ImGuiCol_Border,               ImVec4(0.18f,0.18f,0.20f,1.f));
    ImGui::PushStyleColor(ImGuiCol_Text,                 ImVec4(0.96f,0.96f,0.96f,1.f));  // white
    ImGui::PushStyleColor(ImGuiCol_TextDisabled,         textDim);

    // ── 8 global style var pushes ────────────────────────────────────────────
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,   8.f * baseScreenScale);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,    6.f * baseScreenScale);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,    4.f * baseScreenScale);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding,     4.f * baseScreenScale);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding,    6.f * baseScreenScale);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,      ImVec2(6.f*baseScreenScale, 5.f*baseScreenScale));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,     ImVec2(8.f*baseScreenScale, 6.f*baseScreenScale));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.f);

    // ── Auto-login (once per session, matches draw.h) ────────────────────────
    if (!g_autologin_tried && auth_state.load() != AUTH_SUCCESS && !is_authenticating.load()) {
        g_autologin_tried = true;
        std::string saved_key = LoadKeyFromFile();
        if (!saved_key.empty()) {
            strncpy(user_input_key, saved_key.c_str(), sizeof(user_input_key) - 1);
            user_input_key[sizeof(user_input_key) - 1] = '\0';
            snprintf(auth_status, sizeof(auth_status), xorstr_("Auto-login: checking saved key..."));
            is_authenticating = true;
            UpdateHardwareId();
            std::string tmp_key(saved_key), tmp_hwid(cached_uuid);
            std::thread([tmp_key, tmp_hwid]() {
                JNIEnv* env; bool did_attach = false;
                int stat = jvm->GetEnv((void**)&env, JNI_VERSION_1_6);
                if (stat == JNI_EDETACHED && jvm->AttachCurrentThread(&env, NULL) == JNI_OK)
                    did_attach = true;
                if (CheckVersion_RBS(myLauncherVersion)) {
                    snprintf(auth_status, sizeof(auth_status), xorstr_("Auto-login: connecting to server..."));
                    VerifyKeyWithServer_RBS(tmp_key, tmp_hwid);
                }
                is_authenticating = false;
                if (did_attach) jvm->DetachCurrentThread();
            }).detach();
        }
    }

    // ── Config: load once on first frame after auth success ──────────────────
    if (auth_state.load() == AUTH_SUCCESS && !g_config_loaded) {
        g_config_loaded = true;
        
        // Install firewall only for premium users, deferred to after auth
        if (g_is_premium && !g_firewall_installed) {
            g_firewall_installed = true;
            install_firewall();
            rbs_start_security_monitor();
        }
                LoadConfig();
    }

    // ── Per-frame bypass clamp: free users NEVER get bypass, every frame ──────
    // This overrides sync_with_py.h defaults (both true), stale config files,
    // and any value the Python sync thread may have written back.
    if (auth_state.load() == AUTH_SUCCESS && !g_is_premium) {
        sync_bool[xorstr_("bBypassPlugin")]        = false;
        sync_bool[xorstr_("bBypassGameAndReport")] = false;
    }
    if (auth_state.load() == AUTH_SUCCESS && g_is_premium) {
        sync_bool[xorstr_("bBypassPlugin")]        = true;
        sync_bool[xorstr_("bBypassGameAndReport")] = true;
    }

    // ── FLOATING ICON — pure foreground drawlist, no ImGui window ────────────
    // ImGui window drag is unreliable on Android touch. Instead we draw directly
    // on the foreground drawlist and do our own hit-test + delta tracking.
    if (!showMenu) {
        float iconBase = (sync_float[xorstr_("fIcon_Size")] > 0.f) ? sync_float[xorstr_("fIcon_Size")] : 90.f;
        float btnSize = rbs_clamp(iconBase * baseScreenScale, 50.f, 160.f);
        float radius  = btnSize * 0.5f;

        if (g_iconPos.x < 0.f)
            g_iconPos = ImVec2(
                rbs_clamp(scrW * 0.80f - radius, 0.f, scrW - btnSize),
                rbs_clamp(scrH * 0.15f - radius, 0.f, scrH - btnSize));

        // Lazy-load logo (GL calls are always safe inside the render loop)
        if (rbsLogoTexture == 0) {
            int channels = 0;
            unsigned char* px = stbi_load_from_memory(
                rbs_logo_png_data, (int)rbs_logo_png_size,
                &rbsLogoW, &rbsLogoH, &channels, 4);
            if (px) {
                glGenTextures(1, &rbsLogoTexture);
                glBindTexture(GL_TEXTURE_2D, rbsLogoTexture);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rbsLogoW, rbsLogoH,
                             0, GL_RGBA, GL_UNSIGNED_BYTE, px);
                stbi_image_free(px);
            }
        }

        // Snap animation
        static bool   g_snapAnim = false;
        static ImVec2 g_snapFrom = ImVec2(0,0);
        static ImVec2 g_snapTo   = ImVec2(0,0);
        static float  g_snapT    = 0.f;
        if (g_snapAnim) {
            g_snapT += io.DeltaTime * 9.f;
            float t    = rbs_clamp(g_snapT, 0.f, 1.f);
            float ease = 1.f - (1.f-t)*(1.f-t)*(1.f-t);
            g_iconPos  = ImVec2(
                g_snapFrom.x + (g_snapTo.x - g_snapFrom.x)*ease,
                g_snapFrom.y + (g_snapTo.y - g_snapFrom.y)*ease);
            if (t >= 1.f) { g_snapAnim = false; g_iconPos = g_snapTo; }
        }

        ImVec2 center = ImVec2(g_iconPos.x + radius, g_iconPos.y + radius);

        // Manual touch tracking — bypasses ImGui window event routing entirely.
        static bool   s_iT  = false;  // icon currently touched
        static ImVec2 s_dP  = ImVec2(0,0);  // finger-down screen pos
        static ImVec2 s_dI  = ImVec2(0,0);  // icon TL at finger-down

        float dist   = hypotf(io.MousePos.x - center.x, io.MousePos.y - center.y);
        bool  inIcon = (dist <= radius + 14.f);  // generous hit-area for touch

        if (io.MouseDown[0]) {
            if (!s_iT && inIcon) {
                s_iT = true;
                s_dP = io.MousePos;
                s_dI = g_iconPos;
            }
            if (s_iT && !g_snapAnim) {
                g_iconPos.x = rbs_clamp(s_dI.x + (io.MousePos.x - s_dP.x), 0.f, scrW - btnSize);
                g_iconPos.y = rbs_clamp(s_dI.y + (io.MousePos.y - s_dP.y), 0.f, scrH - btnSize);
                center = ImVec2(g_iconPos.x + radius, g_iconPos.y + radius);
            }
        } else if (s_iT) {
            float dx = io.MousePos.x - s_dP.x;
            float dy = io.MousePos.y - s_dP.y;
            if (dx*dx + dy*dy < 30.f*30.f) {
                showMenu = true;
            } else {
                float snapX = ((g_iconPos.x + radius) < scrW * 0.5f) ? 0.f : (scrW - btnSize);
                g_snapFrom  = g_iconPos;
                g_snapTo    = ImVec2(snapX, rbs_clamp(g_iconPos.y, 0.f, scrH - btnSize));
                g_snapT     = 0.f;
                g_snapAnim  = true;
            }
            s_iT = false;
        }

        // Draw on foreground drawlist (always on top of ESP)
        ImDrawList* fdl = ImGui::GetForegroundDrawList();
        if (showFloatingIcon) {
            // Outer glow (pulsing while held)
            float glowR = s_iT ? radius + 8.f : radius + 3.f;
            ImU32 glowA = s_iT ? IM_COL32(255,40,40,70) : IM_COL32(200,20,20,35);
            fdl->AddCircleFilled(center, glowR, glowA);
            // Shadow
            fdl->AddCircleFilled(ImVec2(center.x+2.f, center.y+2.f), radius, IM_COL32(0,0,0,90));
            // Background
            fdl->AddCircleFilled(center, radius, IM_COL32(10,5,5,242));
            // Logo
            if (rbsLogoTexture != 0) {
                float imgR = radius - 5.f;
                fdl->AddImageRounded((ImTextureID)(uintptr_t)rbsLogoTexture,
                    ImVec2(center.x - imgR, center.y - imgR),
                    ImVec2(center.x + imgR, center.y + imgR),
                    ImVec2(0,0), ImVec2(1,1), IM_COL32(255,255,255,255), radius);
            }
            // Ring
            ImU32 ringCol = s_iT ? IM_COL32(255,60,60,255) : IM_COL32(210,20,20,210);
            fdl->AddCircle(center, radius - 1.5f, ringCol, 48, 2.5f);
            // Sci-fi scan line accent
            float sy = center.y - radius * 0.28f;
            fdl->AddLine(ImVec2(center.x - radius*0.45f, sy),
                         ImVec2(center.x + radius*0.45f, sy), IM_COL32(255,80,80,55), 1.f);
        } else {
            fdl->AddCircleFilled(center, 10.f, IM_COL32(200,20,20,70));
        }

        ImGui::PopStyleVar(8);
        ImGui::PopStyleColor(22);
        return;
    }

    // ── LOGIN SCREEN — sci-fi / red-black-white redesign ─────────────────────
    if (auth_state.load() != AUTH_SUCCESS) {
        UpdateHardwareId();
        std::string link = GetKeyGeneratorLink_RBS(cached_uuid);

        // Fullscreen dark background + grid
        ImDrawList* bgdl = ImGui::GetBackgroundDrawList();
        bgdl->AddRectFilled(ImVec2(0,0), ImVec2(scrW,scrH), IM_COL32(4,3,3,255));
        float gs2 = 44.f * baseScreenScale;
        for (float gx = 0; gx < scrW; gx += gs2)
            bgdl->AddLine(ImVec2(gx,0), ImVec2(gx,scrH), IM_COL32(180,15,15,12));
        for (float gy = 0; gy < scrH; gy += gs2)
            bgdl->AddLine(ImVec2(0,gy), ImVec2(scrW,gy), IM_COL32(180,15,15,12));
        // Corner accent lines
        float al = fminf(scrW, scrH) * 0.12f;
        bgdl->AddLine(ImVec2(0,0), ImVec2(al,0), IM_COL32(210,20,20,180), 2.f);
        bgdl->AddLine(ImVec2(0,0), ImVec2(0,al), IM_COL32(210,20,20,180), 2.f);
        bgdl->AddLine(ImVec2(scrW,scrH), ImVec2(scrW-al,scrH), IM_COL32(210,20,20,180), 2.f);
        bgdl->AddLine(ImVec2(scrW,scrH), ImVec2(scrW,scrH-al), IM_COL32(210,20,20,180), 2.f);

        float winW   = fminf(scrW * 0.88f, 420.f);
        float pad    = 18.f * baseScreenScale;
        ImGui::SetNextWindowSizeConstraints(ImVec2(winW, 200), ImVec2(winW, scrH * 0.95f));
        ImGui::SetNextWindowPos(ImVec2(scrW*0.5f, scrH*0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,     ImVec2(pad, pad));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,    8.f * baseScreenScale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,  1.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,     4.f * baseScreenScale);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,      ImVec2(10.f*baseScreenScale, 10.f*baseScreenScale));
        ImGui::PushStyleColor(ImGuiCol_WindowBg,   ImVec4(0.055f,0.03f,0.03f,0.97f));
        ImGui::PushStyleColor(ImGuiCol_Border,     ImVec4(0.55f,0.06f,0.06f,0.80f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg,    ImVec4(0.10f,0.04f,0.04f,1.f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.16f,0.06f,0.06f,1.f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive,  ImVec4(0.20f,0.08f,0.08f,1.f));

        if (ImGui::Begin(xorstr_("##RBSKeySystem"), nullptr,
            ImGuiWindowFlags_NoCollapse  | ImGuiWindowFlags_NoTitleBar  |
            ImGuiWindowFlags_NoResize    | ImGuiWindowFlags_NoMove      |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_AlwaysAutoResize)) {

            float ww = ImGui::GetWindowSize().x;
            ImGui::SetWindowFontScale(baseScreenScale);

            // ── Sci-fi header block ──────────────────────────────────────────
            ImDrawList* ldl = ImGui::GetWindowDrawList();
            ImVec2 hdrTL = ImGui::GetWindowPos();

            // Logo + title row
            float logoSzL = fmaxf(48.f * baseScreenScale, 38.f);
            float logoRad  = logoSzL * 0.5f;
            ImVec2 lc = ImVec2(hdrTL.x + pad + logoRad, hdrTL.y + pad + logoRad + 4.f);
            ldl->AddCircleFilled(lc, logoRad + 3.f, IM_COL32(200,20,20,35));
            ldl->AddCircleFilled(lc, logoRad, IM_COL32(10,4,4,255));
            if (rbsLogoTexture != 0) {
                ldl->AddImageRounded((ImTextureID)(uintptr_t)rbsLogoTexture,
                    ImVec2(lc.x-logoRad, lc.y-logoRad), ImVec2(lc.x+logoRad, lc.y+logoRad),
                    ImVec2(0,0), ImVec2(1,1), IM_COL32(255,255,255,255), logoRad);
            }
            ldl->AddCircle(lc, logoRad, IM_COL32(210,20,20,200), 48, 1.5f);

            // Titles right of logo
            float titleFsz = fmaxf(22.f * baseScreenScale, 15.f);
            float subFsz   = fmaxf(11.f * baseScreenScale, 9.f);
            float textX    = hdrTL.x + pad + logoSzL + 10.f * baseScreenScale;
            float textY    = hdrTL.y + pad + 4.f;
            ldl->AddText(TitleFont, titleFsz, ImVec2(textX, textY),
                         IM_COL32(240,240,240,255), xorstr_("RYUKOBS MOD MENU"));
            float subY = textY + titleFsz + 3.f;
            ldl->AddText(nullptr, subFsz, ImVec2(textX, subY),
                         IM_COL32(180,20,20,220), xorstr_("KEY SYSTEM"));

            ImGui::SetCursorPos(ImVec2(0.f, logoSzL + pad * 2.f + 4.f));
            ImGui::SetWindowFontScale(baseScreenScale * 0.88f);

            // Divider with side brackets
            {
                ImVec2 cp = ImGui::GetCursorScreenPos();
                float dy   = cp.y + ImGui::GetTextLineHeight()*0.5f;
                float lx1  = cp.x, lx2 = cp.x + ww - pad*2;
                float bW   = 6.f * baseScreenScale;
                ldl->AddLine(ImVec2(lx1,dy), ImVec2(lx2,dy), IM_COL32(140,15,15,120), 1.f);
                ldl->AddRectFilled(ImVec2(lx1,dy-3.f), ImVec2(lx1+bW,dy+3.f), IM_COL32(210,20,20,200), 1.f);
                ldl->AddRectFilled(ImVec2(lx2-bW,dy-3.f), ImVec2(lx2,dy+3.f), IM_COL32(210,20,20,200), 1.f);
            }
            ImGui::Spacing(); ImGui::Spacing();

            // ── Device info card ────────────────────────────────────────────
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.07f,0.03f,0.03f,1.f));
            float cardH = ImGui::GetTextLineHeightWithSpacing() * 2.8f;
            ImGui::BeginChild(xorstr_("##devcard"), ImVec2(-1, cardH), false, ImGuiWindowFlags_NoScrollbar);
            ImGui::SetWindowFontScale(baseScreenScale * 0.82f);
            ImGui::TextColored(ImVec4(0.5f,0.5f,0.5f,0.7f), xorstr_("DEVICE"));
            ImGui::SameLine(0,0); ImGui::TextColored(ImVec4(0.55f,0.06f,0.06f,1.f), xorstr_(" : "));
            ImGui::SameLine(); ImGui::Text(xorstr_("%s"), getDeviceName().c_str());
            ImGui::TextColored(ImVec4(0.5f,0.5f,0.5f,0.7f), xorstr_("HWID  "));
            ImGui::SameLine(0,0); ImGui::TextColored(ImVec4(0.55f,0.06f,0.06f,1.f), xorstr_(" : "));
            ImGui::SameLine(); ImGui::Text(xorstr_("%.22s..."), cached_uuid.c_str());
            ImGui::EndChild();
            ImGui::PopStyleColor();

            float btnH = fmaxf(36.f * baseScreenScale, 30.f);
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.12f,0.04f,0.04f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f,0.06f,0.06f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.30f,0.08f,0.08f,1.f));
            if (ImGui::Button(xorstr_(" COPY HWID "), ImVec2(-1, btnH))) {
                CopyLinkToClipboard(cached_uuid);
                snprintf(auth_status, sizeof(auth_status), xorstr_("HWID copied to clipboard."));
            }
            ImGui::PopStyleColor(3);
            ImGui::Spacing();
            ImGui::SetCursorPosX((ww - ImGui::CalcTextSize(xorstr_("t.me/ryukobsnew")).x * baseScreenScale*0.82f) * 0.5f);
            ImGui::TextColored(ImVec4(0.40f,0.40f,0.40f,0.65f), xorstr_("t.me/ryukobsnew"));

            ImGui::Spacing();

            // ── Step 1 ──────────────────────────────────────────────────────
            {
                ImVec2 cp = ImGui::GetCursorScreenPos();
                float dy   = cp.y + ImGui::GetTextLineHeight()*0.5f;
                float lx1  = cp.x, lx2 = cp.x + ww - pad*2;
                ldl->AddLine(ImVec2(lx1,dy), ImVec2(lx2,dy), IM_COL32(140,15,15,100), 1.f);
            }
            ImGui::Spacing();
            ImGui::TextColored(themeColor, xorstr_("01 - "));
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.88f,0.88f,0.88f,1.f), xorstr_("GET YOUR FREE KEY"));
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.10f,0.04f,0.04f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.70f,0.06f,0.06f,0.50f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.80f,0.08f,0.08f,0.70f));
            if (ImGui::Button(xorstr_(" COPY GET-KEY LINK "), ImVec2(-1, btnH))) {
                CopyLinkToClipboard(link);
                snprintf(auth_status, sizeof(auth_status), xorstr_("Link copied! Paste in browser."));
            }
            ImGui::PopStyleColor(3);
            ImGui::Spacing();

            // ── Step 2 ──────────────────────────────────────────────────────
            {
                ImVec2 cp = ImGui::GetCursorScreenPos();
                float dy   = cp.y + ImGui::GetTextLineHeight()*0.5f;
                float lx1  = cp.x, lx2 = cp.x + ww - pad*2;
                ldl->AddLine(ImVec2(lx1,dy), ImVec2(lx2,dy), IM_COL32(140,15,15,100), 1.f);
            }
            ImGui::Spacing();
            ImGui::TextColored(themeColor, xorstr_("02 - "));
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.88f,0.88f,0.88f,1.f), xorstr_("ENTER YOUR KEY"));
            ImGui::Spacing();

            ImGui::PushItemWidth(-1);
            if (ImGui::InputTextWithHint(xorstr_("##rbs_key"), xorstr_("Paste your key here..."),
                user_input_key, IM_ARRAYSIZE(user_input_key)))
                ShowSoftKeyboardInput();
            ImGui::PopItemWidth();
            ImGui::Spacing();

            ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.10f,0.04f,0.04f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f,0.06f,0.06f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.30f,0.08f,0.08f,1.f));
            if (ImGui::Button(xorstr_(" PASTE FROM CLIPBOARD "), ImVec2(-1, btnH))) {
                std::string clip = getClipboard();
                if (!clip.empty()) {
                    strncpy(user_input_key, clip.c_str(), IM_ARRAYSIZE(user_input_key) - 1);
                    snprintf(auth_status, sizeof(auth_status), xorstr_("Key pasted!"));
                } else {
                    snprintf(auth_status, sizeof(auth_status), xorstr_("Clipboard is empty."));
                }
            }
            ImGui::PopStyleColor(3);
            ImGui::Spacing(); ImGui::Spacing();

            // ── Login button ─────────────────────────────────────────────────
            float mainBtnH = fmaxf(46.f * baseScreenScale, 38.f);
            ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.82f,0.07f,0.07f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.00f,0.12f,0.12f,1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.65f,0.04f,0.04f,1.f));
            ImGui::PushStyleColor(ImGuiCol_Text,          ImVec4(1.f,1.f,1.f,1.f));
            ImGui::SetWindowFontScale(baseScreenScale * 0.96f);
            if (is_authenticating.load()) {
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.55f);
                ImGui::Button(xorstr_("VERIFYING..."), ImVec2(-1, mainBtnH));
                ImGui::PopStyleVar();
            } else {
                if (ImGui::Button(xorstr_("VERIFY KEY"), ImVec2(-1, mainBtnH))) {
                    is_authenticating = true;
                    snprintf(auth_status, sizeof(auth_status), xorstr_("Checking version..."));
                    std::string temp_key(user_input_key), temp_hwid(cached_uuid);
                    std::thread([temp_key, temp_hwid]() {
                        JNIEnv* env; bool did_attach = false;
                        int stat = jvm->GetEnv((void**)&env, JNI_VERSION_1_6);
                        if (stat == JNI_EDETACHED && jvm->AttachCurrentThread(&env, NULL) == JNI_OK)
                            did_attach = true;
                        if (CheckVersion_RBS(myLauncherVersion)) {
                            snprintf(auth_status, sizeof(auth_status), xorstr_("Connecting to server..."));
                            VerifyKeyWithServer_RBS(temp_key, temp_hwid);
                        }
                        is_authenticating = false;
                        if (did_attach) jvm->DetachCurrentThread();
                    }).detach();
                }
            }
            ImGui::PopStyleColor(4);

            // ── Status message ───────────────────────────────────────────────
            ImGui::Spacing();
            ImGui::SetWindowFontScale(baseScreenScale * 0.82f);
            if (auth_status[0] != '\0') {
                float sw = ImGui::CalcTextSize(auth_status).x;
                ImGui::SetCursorPosX((ww - sw) * 0.5f);
                ImGui::TextColored(ImVec4(1.f,0.26f,0.26f,1.f), xorstr_("%s"), auth_status);
            }
            ImGui::SetWindowFontScale(1.f);
        }
        ImGui::End();
        ImGui::PopStyleColor(5);
        ImGui::PopStyleVar(5);
        ImGui::PopStyleVar(8);
        ImGui::PopStyleColor(22);
        return;
    }

    // ── MAIN MENU WINDOW ──────────────────────────────────────────────────────
    float defW = fminf(scrW * 0.96f, 680.f);
    float defH = fminf(scrH * 0.95f, 450.f);
    ImGui::SetNextWindowSize(ImVec2(defW, defH), ImGuiCond_FirstUseEver);

    // Feature 7: Slide-in animation — menu flies in from the right when opened
    {
        static bool  s_menu_prev_open = false;
        static float s_menu_slide_t   = 1.f;   // 0 = just opened, 1 = fully in
        if (showMenu && !s_menu_prev_open) s_menu_slide_t = 0.f;
        s_menu_prev_open = showMenu;
        if (showMenu && s_menu_slide_t < 1.f) {
            s_menu_slide_t = rbs_clamp(s_menu_slide_t + io.DeltaTime * 7.f, 0.f, 1.f);
            float ease   = 1.f - (1.f - s_menu_slide_t)*(1.f - s_menu_slide_t)*(1.f - s_menu_slide_t);
            float centX  = (scrW - defW) * 0.5f;
            float centY  = (scrH - defH) * 0.5f;
            float slideX = scrW + (centX - scrW) * ease;
            ImGui::SetNextWindowPos(ImVec2(slideX, centY), ImGuiCond_Always);
        }
    }

    // Feature 9: Menu opacity
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_menu_opacity);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));

    if (ImGui::Begin(xorstr_("##RBS_Main"), &showMenu, ImGuiWindowFlags_NoTitleBar)) {
        float ww = ImGui::GetWindowSize().x;
        float wh = ImGui::GetWindowSize().y;
        float resizeFactor  = ww / 680.f;
        float adaptiveScale = rbs_clamp(baseScreenScale * resizeFactor * (1.f/1.5f), 0.42f, 0.90f);

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,     ImVec2(6.f*adaptiveScale, 4.f*adaptiveScale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,      ImVec2(6.f*adaptiveScale, 5.f*adaptiveScale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(5.f*adaptiveScale, 4.f*adaptiveScale));
        ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing,    12.f*adaptiveScale);
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,    45.f);
        ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize,      12.f*adaptiveScale);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,    4.f*adaptiveScale);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,    5.f*adaptiveScale);

        ImDrawList* wdl  = ImGui::GetWindowDrawList();
        ImVec2      wpos = ImGui::GetWindowPos();

        static ImVec2 g_gest   = ImVec2(-9999.f,-9999.f);
        static bool   g_prevDn = false;
        { bool dn = io.MouseDown[0]; if (dn && !g_prevDn) g_gest = io.MousePos; if (!dn) g_gest = ImVec2(-9999.f,-9999.f); g_prevDn = dn; }

        float resizeGs = fmaxf(40.f*adaptiveScale, 36.f);

        // ── Header ────────────────────────────────────────────────────────────
        float headerH    = fmaxf(112.f*adaptiveScale, 88.f);
        float logoSz     = headerH * 0.50f;
        float hdrFontSz  = fmaxf(24.f*adaptiveScale, 16.f);
        float subFontSz  = fmaxf(14.f*adaptiveScale, 10.f);
        float closeBtnSz = fmaxf(headerH*0.45f, 40.f);
        float rightPad   = 8.f * adaptiveScale;

        wdl->AddRectFilledMultiColor(wpos, ImVec2(wpos.x+ww, wpos.y+headerH),
            IM_COL32(24,6,6,255),IM_COL32(10,5,12,255),IM_COL32(10,5,12,255),IM_COL32(24,6,6,255));
        wdl->AddLine(ImVec2(wpos.x,wpos.y+headerH-1.5f), ImVec2(wpos.x+ww,wpos.y+headerH-1.5f),
                     IM_COL32(210,20,20,220), 1.5f);

        float  logoPad    = (headerH-logoSz)*0.5f;
        ImVec2 logoCenter = ImVec2(wpos.x+logoPad+logoSz*0.5f, wpos.y+headerH*0.5f);
        float  logoR      = logoSz*0.5f;
        wdl->AddCircleFilled(logoCenter, logoR+2.f, IM_COL32(200,20,20,45));
        wdl->AddCircleFilled(logoCenter, logoR,     IM_COL32(8,4,4,255));
        if (rbsLogoTexture != 0) {
            ImVec2 imgMin = ImVec2(logoCenter.x-logoR, logoCenter.y-logoR);
            ImVec2 imgMax = ImVec2(logoCenter.x+logoR, logoCenter.y+logoR);
            wdl->PushClipRect(imgMin, imgMax, true);
            wdl->AddImageRounded((ImTextureID)(uintptr_t)rbsLogoTexture,
                imgMin, imgMax, ImVec2(0,0), ImVec2(1,1), IM_COL32(255,255,255,255), logoR);
            wdl->PopClipRect();
        }
        wdl->AddCircle(logoCenter, logoR, IM_COL32(210,20,20,190), 64, 1.5f);

        float  titleStartX = logoPad + logoSz + 8.f*adaptiveScale;
        float  titleY      = wpos.y + headerH*0.5f - hdrFontSz*0.5f;
        wdl->AddText(TitleFont, hdrFontSz, ImVec2(wpos.x+titleStartX, titleY),
                     IM_COL32(245,245,245,255), xorstr_("RyukoBS"));

        float  strW   = ImGui::CalcTextSize(xorstr_("RyukoBS")).x * (hdrFontSz/ImGui::GetFontSize());
        float  badgeX = wpos.x + titleStartX + strW + 8.f*adaptiveScale;
        float  badgeY = titleY + (hdrFontSz-subFontSz)*0.5f;
        float  badgeW = ImGui::CalcTextSize(xorstr_("MOD MENU")).x * (subFontSz/ImGui::GetFontSize());
        wdl->AddRectFilled(ImVec2(badgeX-3,badgeY-2.f), ImVec2(badgeX+badgeW+6,badgeY+subFontSz+2.f),
                           IM_COL32(180,15,15,70), 3.f);
        wdl->AddRect(ImVec2(badgeX-3,badgeY-2.f), ImVec2(badgeX+badgeW+6,badgeY+subFontSz+2.f),
                     IM_COL32(210,20,20,130), 3.f, 0, 1.f);
        wdl->AddText(NULL, subFontSz, ImVec2(badgeX+1.f,badgeY), IM_COL32(230,210,210,220), xorstr_("MOD MENU"));

        char   fpsTxt[20]; snprintf(fpsTxt, sizeof(fpsTxt), xorstr_("%.0f FPS"), io.Framerate);
        ImVec2 fpsSz = CalcTextSize2(fpsTxt, nullptr, subFontSz);
        ImVec2 cbMin = ImVec2(wpos.x+ww-closeBtnSz-rightPad, wpos.y+(headerH-closeBtnSz)*0.5f);
        ImVec2 cbMax = ImVec2(cbMin.x+closeBtnSz, cbMin.y+closeBtnSz);
        // FPS indicator above close button
        wdl->AddText(NULL, subFontSz,
            ImVec2(cbMin.x - 8.f*adaptiveScale - fpsSz.x, wpos.y+(headerH-fpsSz.y)*0.5f),
            IM_COL32(180,60,60,200), fpsTxt);
        // Subtitle under title
        float subTitleY = titleY + hdrFontSz + 2.f;
        wdl->AddText(NULL, subFontSz, ImVec2(wpos.x+titleStartX, subTitleY),
                     IM_COL32(120,20,20,200), xorstr_("BLOODSTRIKE INTERNAL"));
        // Close button
        wdl->AddRectFilled(cbMin, cbMax, IM_COL32(70,10,10,240), 5.f);
        wdl->AddRect(cbMin, cbMax, IM_COL32(210,20,20,200), 5.f, 0, 1.5f);
        float  xFsz = closeBtnSz * 0.45f;
        ImVec2 xSz  = CalcTextSize2(xorstr_("X"), nullptr, xFsz);
        wdl->AddText(NULL, xFsz, ImVec2(cbMin.x+(closeBtnSz-xSz.x)*0.5f, cbMin.y+(closeBtnSz-xSz.y)*0.5f),
                     IM_COL32(240,240,240,255), xorstr_("X"));

        ImGui::SetCursorPos(ImVec2(ww-closeBtnSz-rightPad, 0.f));
        if (ImGui::InvisibleButton(xorstr_("##HdrClose"), ImVec2(closeBtnSz+rightPad, headerH)))
            showMenu = false;

        { float dragW = ww-closeBtnSz-rightPad-4.f;
          bool inHdr  = g_gest.x>=wpos.x && g_gest.x<=(wpos.x+dragW) && g_gest.y>=wpos.y && g_gest.y<=(wpos.y+headerH);
          if (inHdr && ImGui::IsMouseDragging(0,5.f)) {
              ImVec2 np = ImVec2(rbs_clamp(wpos.x+io.MouseDelta.x,0.f,scrW-ww),
                                 rbs_clamp(wpos.y+io.MouseDelta.y,0.f,scrH-wh));
              ImGui::SetWindowPos(np); wpos = np;
          }
        }

        // ── Sidebar ───────────────────────────────────────────────────────────
        static int ActiveTab    = 1;
        static int ActiveSubTab = 1;

        float bodyY    = headerH;
        float bodyH    = wh - bodyY;
        float sideW    = rbs_clamp(ww*0.20f, 85.f, 150.f);
        float contentX = sideW;
        float contentW = ww - sideW;

        // Sidebar background with subtle gradient top strip
        wdl->AddRectFilled(ImVec2(wpos.x,wpos.y+bodyY),ImVec2(wpos.x+sideW,wpos.y+wh),IM_COL32(5,3,3,255));
        wdl->AddRectFilledMultiColor(ImVec2(wpos.x,wpos.y+bodyY),ImVec2(wpos.x+sideW,wpos.y+bodyY+3.f),
            IM_COL32(210,20,20,80),IM_COL32(210,20,20,80),IM_COL32(0,0,0,0),IM_COL32(0,0,0,0));
        wdl->AddLine(ImVec2(wpos.x+sideW,wpos.y+bodyY),ImVec2(wpos.x+sideW,wpos.y+wh),IM_COL32(180,15,15,80),1.f);

        static std::string navLabelStrs[8];
        static bool navLabelsInited = false;
        if (!navLabelsInited) {
            navLabelStrs[0] = xorstr_("ESP");      navLabelStrs[1] = xorstr_("COMBAT");
            navLabelStrs[2] = xorstr_("MOVE");     navLabelStrs[3] = xorstr_("SKIN");
            navLabelStrs[4] = xorstr_("INFO");     navLabelStrs[5] = xorstr_("SHIELD");
            navLabelStrs[6] = xorstr_("LOGS");     navLabelStrs[7] = xorstr_("SETTINGS");
            navLabelsInited = true;
        }
        const char* navLabels[8] = {
            navLabelStrs[0].c_str(), navLabelStrs[1].c_str(), navLabelStrs[2].c_str(), navLabelStrs[3].c_str(),
            navLabelStrs[4].c_str(), navLabelStrs[5].c_str(), navLabelStrs[6].c_str(), navLabelStrs[7].c_str()
        };
        static const int navIds[8] = {1, 2, 3, 8, 5, 6, 7, 9};

        float itemH = bodyH / 8.f;
        ImGui::SetWindowFontScale(adaptiveScale);

        for (int i = 0; i < 8; i++) {
            bool  active = (ActiveTab == navIds[i]);
            float iy     = bodyY + (float)i * itemH;
            float iy_abs = wpos.y + iy;

            if (active) {
                // Active: red bg fill + left indicator bar + right dot
                wdl->AddRectFilled(ImVec2(wpos.x,iy_abs),ImVec2(wpos.x+sideW,iy_abs+itemH),IM_COL32(185,15,15,28));
                wdl->AddRectFilled(ImVec2(wpos.x,iy_abs+3),ImVec2(wpos.x+3.5f,iy_abs+itemH-3),IM_COL32(220,20,20,255));
                wdl->AddCircleFilled(ImVec2(wpos.x+sideW-6.f, iy_abs+itemH*0.5f), 2.5f, IM_COL32(220,20,20,200));
            } else {
                // Inactive: faint separator
                wdl->AddLine(ImVec2(wpos.x+8.f,iy_abs+itemH-0.5f), ImVec2(wpos.x+sideW-8.f,iy_abs+itemH-0.5f),
                             IM_COL32(255,255,255,7));
            }

            ImVec2 lblSz = ImGui::CalcTextSize(navLabels[i]);
            ImGui::SetCursorPos(ImVec2((sideW-lblSz.x)*0.5f, iy+(itemH-lblSz.y)*0.5f));
            ImGui::PushStyleColor(ImGuiCol_Text,
                active ? ImVec4(0.96f,0.93f,0.93f,1.f) : ImVec4(0.45f,0.35f,0.35f,1.f));
            ImGui::Text(xorstr_("%s"), navLabels[i]);
            ImGui::PopStyleColor();
            ImGui::SetCursorPos(ImVec2(0.f, iy));
            char bid[20]; snprintf(bid, sizeof(bid), xorstr_("##nb%d"), i);
            if (ImGui::InvisibleButton(bid, ImVec2(sideW, itemH))) { ActiveTab = navIds[i]; ActiveSubTab = 1; }
        }

        // ── Content child ─────────────────────────────────────────────────────
        ImGui::SetCursorPos(ImVec2(contentX+6.f, bodyY+6.f));
        float contentAvailH = bodyH - resizeGs;
        ImGui::BeginChild(xorstr_("##RBS_Content"), ImVec2(contentW-10.f, contentAvailH),
            false, ImGuiWindowFlags_AlwaysVerticalScrollbar);
        ImGui::SetWindowFontScale(adaptiveScale);


        auto SubBtn = [&](const char* label, int id) {
            bool active = (ActiveSubTab == id);
            ImGui::PushStyleColor(ImGuiCol_Button,        active ? ImVec4(0.90f,0.08f,0.08f,0.22f) : bgFrame);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? ImVec4(0.90f,0.08f,0.08f,0.35f) : ImVec4(0.20f,0.12f,0.12f,1.f));
            ImGui::PushStyleColor(ImGuiCol_Text,          active ? themeColor : textDim);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.f*adaptiveScale,6.f*adaptiveScale));
            if (ImGui::Button(label, ImVec2(0,0))) ActiveSubTab = id;
            ImGui::PopStyleVar(); ImGui::PopStyleColor(3); ImGui::SameLine();
        };

        // ── TAB 1: ESP ────────────────────────────────────────────────────────
        if (ActiveTab == 1) {
            SubBtn(xorstr_("Main"),1); SubBtn(xorstr_("Extra"),2); SubBtn(xorstr_("Colors"),3);
            ImGui::NewLine(); ImGui::Separator(); ImGui::Spacing();
            if (ActiveSubTab == 1) {
                ImGui::TextColored(themeColor, xorstr_("ESP SETTINGS"));
                ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("ENABLE ESP"),   &sync_bool[xorstr_("bESP")]);          ImGui::Spacing();
                Toggle(xorstr_("ESP LINE"),     &sync_bool[xorstr_("bESP_Line")]);     ImGui::Spacing();
                Toggle(xorstr_("ESP BOT LINE"), &sync_bool[xorstr_("bESP_LineBots")]); ImGui::Spacing();
                Toggle(xorstr_("ESP BOX"),      &sync_bool[xorstr_("bESP_Box")]);      ImGui::Spacing();
                Toggle(xorstr_("ESP SKELETON"), &sync_bool[xorstr_("bESP_Skeleton")]); ImGui::Spacing();
                ImGui::Separator(); ImGui::Spacing();
                ImGui::TextDisabled(xorstr_("LINE POSITION"));
                ImGui::PushItemWidth(-1);
                need_sync |= ImGui::Combo(xorstr_("##LinePos"), &sync_int[xorstr_("iESP_Point")], espPoint, IM_ARRAYSIZE(espPoint));
                ImGui::PopItemWidth(); ImGui::Spacing();
                ImGui::Text(xorstr_("LINE SIZE"));
                ImGui::PushItemWidth(-1);
                need_sync |= ImGui::SliderFloat(xorstr_("##LineThick"), &sync_float[xorstr_("fESP_LineThickness")], 1.f, 10.f, xorstr_("%.2f"));
                ImGui::PopItemWidth();
            } else if (ActiveSubTab == 2) {
                ImGui::TextColored(themeColor, xorstr_("ESP EXTRA"));
                ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("ESP NAME"),       &sync_bool[xorstr_("bESP_Name")]);        ImGui::Spacing();
                Toggle(xorstr_("ESP HEALTH"),     &sync_bool[xorstr_("bESP_Health")]);      ImGui::Spacing();
                Toggle(xorstr_("ESP DISTANCE"),   &sync_bool[xorstr_("bESP_Distance")]);    ImGui::Spacing();
                ImGui::Text(xorstr_("MAX DISTANCE (m)"));
                ImGui::PushItemWidth(-1);
                need_sync |= ImGui::SliderFloat(xorstr_("##MaxDist"), &sync_float[xorstr_("fESP_MaxDistance")], 10.f, 500.f, xorstr_("%.0f m"));
                ImGui::PopItemWidth(); ImGui::Spacing();
                Toggle(xorstr_("ESP TEAM ID"),    &sync_bool[xorstr_("bESP_TeamID")]);      ImGui::Spacing();
                Toggle(xorstr_("DANGER CIRCLE"),  &sync_bool[xorstr_("bESP_DangerCircle")]);ImGui::Spacing();
                Toggle(xorstr_("PLAYER COUNTER"), &isPlayerBotEnabled);
            } else if (ActiveSubTab == 3) {
                ImGui::TextColored(themeColor, xorstr_("ESP COLORS"));
                ImGui::Separator(); ImGui::Spacing();
                auto ColorRow = [&](const char* nm, const char* k1, const char* k2) {
                    ImGui::Text(xorstr_("%s"), nm);
                    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 70.f);
                    ImGui::PushID(k1); ImGui::PushItemWidth(26);
                    if (ImGui::ColorEdit4(xorstr_("##vis"), &sync_colors[k1].x, ImGuiColorEditFlags_NoInputs|ImGuiColorEditFlags_NoLabel)) need_sync = true;
                    ImGui::PopItemWidth(); ImGui::PopID(); ImGui::SameLine();
                    ImGui::PushID(k2); ImGui::PushItemWidth(26);
                    if (ImGui::ColorEdit4(xorstr_("##hid"), &sync_colors[k2].x, ImGuiColorEditFlags_NoInputs|ImGuiColorEditFlags_NoLabel)) need_sync = true;
                    ImGui::PopItemWidth(); ImGui::PopID();
                };
                ColorRow(xorstr_("BOT"),   xorstr_("cESP_LineBots"),  xorstr_("cESP_LineBotsHidden")); ImGui::Spacing();
                ColorRow(xorstr_("ENEMY"), xorstr_("cESP_Line"),      xorstr_("cESP_LineHidden"));     ImGui::Spacing();
                ColorRow(xorstr_("SKEL"),  xorstr_("cESP_Skeleton"),  xorstr_("cESP_SkeletonHidden"));
            }
        }
        // ── TAB 2: COMBAT ─────────────────────────────────────────────────────
        else if (ActiveTab == 2) {
            SubBtn(xorstr_("Aimbot"),1); SubBtn(xorstr_("FOV"),2); SubBtn(xorstr_("Weapon"),3); SubBtn(xorstr_("Memory"),4);
            ImGui::NewLine(); ImGui::Separator(); ImGui::Spacing();
            if (ActiveSubTab == 1) {
                ImGui::TextColored(themeColor, xorstr_("AIMBOT SETTINGS"));
                ImGui::Separator(); ImGui::Spacing();
                ImGui::TextWrapped(xorstr_("Tip: Enable gyroscope in game sensitivity settings!"));
                ImGui::Spacing();
                Toggle(xorstr_("ENABLE AIMBOT"),    &sync_bool[xorstr_("bAIM")]);                ImGui::Spacing();
                Toggle(xorstr_("CHECK VISIBILITY"), &sync_bool[xorstr_("bAIM_CheckVisibility")]); ImGui::Spacing();
                Toggle(xorstr_("IGNORE KNOCKED"),   &sync_bool[xorstr_("bAIM_IgnoreKnocked")]);  ImGui::Spacing();
                Toggle(xorstr_("IGNORE BOTS"),      &sync_bool[xorstr_("bAIM_IgnoreBots")]);     ImGui::Spacing();
                Toggle(xorstr_("SNAP LINE"),        &sync_bool[xorstr_("bAIM_SnapLine")]);       ImGui::Spacing();
                ImGui::Separator(); ImGui::Spacing();
                ImGui::Text(xorstr_("TRIGGER"));
                ImGui::PushItemWidth(-1);
                need_sync |= ImGui::Combo(xorstr_("##Trig"), &sync_int[xorstr_("iAIM_Trigger")], aimbotTrigger, IM_ARRAYSIZE(aimbotTrigger));
                ImGui::PopItemWidth(); ImGui::Spacing();
                ImGui::Text(xorstr_("TARGET BONE"));
                ImGui::PushItemWidth(-1);
                need_sync |= ImGui::Combo(xorstr_("##Bone"), &sync_int[xorstr_("iAIM_TargetBone")], targetBone, IM_ARRAYSIZE(targetBone));
                ImGui::PopItemWidth(); ImGui::Spacing();
                ImGui::Text(xorstr_("STRENGTH"));    ImGui::PushItemWidth(-1); need_sync |= ImGui::SliderFloat(xorstr_("##AStr"), &sync_float[xorstr_("fAIM_SnapStrength")], 0.001f, 3.f, xorstr_("%.3f")); ImGui::PopItemWidth(); ImGui::Spacing();
                ImGui::Text(xorstr_("HUMAN ERROR")); ImGui::PushItemWidth(-1); need_sync |= ImGui::SliderFloat(xorstr_("##AErr"), &sync_float[xorstr_("fAIM_HumanError")], 0.f, 10.f, xorstr_("%.1f"));   ImGui::PopItemWidth(); ImGui::Spacing();
                ImGui::Text(xorstr_("SWIPE ARC"));   ImGui::PushItemWidth(-1); need_sync |= ImGui::SliderFloat(xorstr_("##AArc"), &sync_float[xorstr_("fAIM_SwipeArc")], 0.0001f, 1.f, xorstr_("%.4f"));   ImGui::PopItemWidth(); ImGui::Spacing();
                ImGui::Text(xorstr_("MICRO-JITTER")); ImGui::PushItemWidth(-1); need_sync |= ImGui::SliderFloat(xorstr_("##AJit"), &sync_float[xorstr_("fAIM_Jitter")], 0.0001f, 1.f, xorstr_("%.4f")); ImGui::PopItemWidth();
                ImGui::Spacing(); ImGui::Separator();
                ImGui::TextColored(themeColor, xorstr_("LOCK-ON AIMBOT")); ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("ENABLE LOCK-ON"), &lockOnEnabled); ImGui::Spacing();
                ImGui::Text(xorstr_("SMOOTHNESS")); ImGui::PushItemWidth(-1); ImGui::SliderFloat(xorstr_("##LSm"), &lockSmoothness, 0.05f, 100.f, xorstr_("%.2f")); ImGui::PopItemWidth(); ImGui::Spacing();
                Toggle(xorstr_("PREDICTION"), &lockPrediction); ImGui::Spacing();
                if (lockPrediction) { ImGui::Text(xorstr_("PREDICT STR")); ImGui::PushItemWidth(-1); ImGui::SliderFloat(xorstr_("##PStr"), &predictionStrength, 0.5f, 100.f, xorstr_("%.1f")); ImGui::PopItemWidth(); }
            } else if (ActiveSubTab == 2) {
                ImGui::TextColored(themeColor, xorstr_("FOV SETTINGS")); ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("SHOW FOV"),           &sync_bool[xorstr_("bAIM_DrawFov")]);        ImGui::Spacing();
                Toggle(xorstr_("HIDE FOV NO TARGET"), &sync_bool[xorstr_("bAIM_NoTargetHideFov")]); ImGui::Spacing();
                ImGui::Text(xorstr_("FOV SIZE")); ImGui::PushItemWidth(-1); need_sync |= ImGui::SliderFloat(xorstr_("##Fov"), &sync_float[xorstr_("fAIM_Fov")], 30.f, 1500.f, xorstr_("%.2f")); ImGui::PopItemWidth();
                ImGui::Spacing(); ImGui::Separator();
                ImGui::TextColored(themeColor, xorstr_("MAGIC BULLET FOV")); ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("ENABLE MAGIC"),   &sync_bool[xorstr_("bMagic")]); ImGui::Spacing();
                Toggle(xorstr_("SHOW FOV MAGIC"), &magicBulletDrawFov);           ImGui::Spacing();
                ImGui::Text(xorstr_("MAGIC RADIUS")); ImGui::PushItemWidth(-1); ImGui::SliderFloat(xorstr_("##MRad"), &magicBulletRadius, 10.f, 500.f, xorstr_("%.1f")); ImGui::PopItemWidth();
            } else if (ActiveSubTab == 3) {
                ImGui::TextColored(themeColor, xorstr_("WEAPON HACKS")); ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("NO RECOIL"),         &sync_bool[xorstr_("bNoRecoil")]);         ImGui::Spacing();
                Toggle(xorstr_("NO RECOIL ANIM"),    &sync_bool[xorstr_("bNoRecoilAnim")]);     ImGui::Spacing();
                Toggle(xorstr_("NO SPREAD"),         &sync_bool[xorstr_("bNoSpread")]);         ImGui::Spacing();
                Toggle(xorstr_("NO SHAKE"),          &sync_bool[xorstr_("bSwitch")]);           ImGui::Spacing();
                Toggle(xorstr_("RAPID FIRE"),        &sync_bool[xorstr_("bFastFireRate")]);     ImGui::Spacing();
                Toggle(xorstr_("FAST RELOAD"),       &sync_bool[xorstr_("bFastReload")]);       ImGui::Spacing();
                Toggle(xorstr_("FAST ADS"),          &sync_bool[xorstr_("bFastADS")]);          ImGui::Spacing();
                Toggle(xorstr_("FAST SWITCH"),       &sync_bool[xorstr_("bFastSwitch")]);       ImGui::Spacing();
                Toggle(xorstr_("FAST RAISE"),        &sync_bool[xorstr_("bFastRaise")]);        ImGui::Spacing();
                Toggle(xorstr_("FAST RECHAMBER"),    &sync_bool[xorstr_("bInstantRechamber")]); ImGui::Spacing();
                Toggle(xorstr_("NO PULL DELAY"),     &sync_bool[xorstr_("bNoPullDelay")]);      ImGui::Spacing();
                Toggle(xorstr_("NO TRIGGER DELAY"),  &sync_bool[xorstr_("bNoTriggerDelay")]);   ImGui::Spacing();
                Toggle(xorstr_("FAST BOLT"),         &sync_bool[xorstr_("bFastBolt")]);         ImGui::Spacing();
                Toggle(xorstr_("FAST SQUEEZE"),      &sync_bool[xorstr_("bFastSqueeze")]);      ImGui::Spacing();
                ImGui::Spacing(); ImGui::Separator();
                ImGui::TextColored(themeColor, xorstr_("MAGIC BULLET")); ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("ENABLE"),       &sync_bool[xorstr_("bBulletTrack")]);               ImGui::Spacing();
                Toggle(xorstr_("IGNORE KNOCK"), &sync_bool[xorstr_("bBulletTrack_IgnoreKnocked")]); ImGui::Spacing();
                Toggle(xorstr_("IGNORE BOT"),   &sync_bool[xorstr_("bBulletTrack_IgnoreBots")]);    ImGui::Spacing();
                ImGui::Text(xorstr_("PROBABILITY")); ImGui::PushItemWidth(-1);
                need_sync |= ImGui::SliderFloat(xorstr_("##BTP"), &sync_float[xorstr_("fBulletTrack_Probability")], 30.f, 100.f, xorstr_("%.2f"));
                ImGui::PopItemWidth();
                ImGui::Spacing(); ImGui::Separator();
                Toggle(xorstr_("BULLET TRACE"), &sync_bool[xorstr_("bulletTrace")]);
            } else if (ActiveSubTab == 4) {
                ImGui::TextColored(themeColor, xorstr_("WALLHACK")); ImGui::Separator(); ImGui::Spacing();
                Toggle(xorstr_("RED WALLHACK"), &sync_bool[xorstr_("bXray")]); ImGui::Spacing();
            }
        }
        // ── TAB 3: MOVE ───────────────────────────────────────────────────────
        else if (ActiveTab == 3) {
            ImGui::TextColored(themeColor, xorstr_("MOVEMENT")); ImGui::Separator(); ImGui::Spacing();
            Toggle(xorstr_("ENABLE SPEED"), &sync_bool[xorstr_("bSpeed")]); ImGui::Spacing();
            ImGui::Text(xorstr_("SPEED VALUE")); ImGui::PushItemWidth(-1);
            need_sync |= ImGui::SliderFloat(xorstr_("##Spd"), &sync_float[xorstr_("fSpeed")], 1.f, 15.f, xorstr_("%.2f"));
            ImGui::PopItemWidth();
        }
        // ── TAB 8: SKIN ───────────────────────────────────────────────────────
        else if (ActiveTab == 8) {
            ImGui::TextColored(themeColor, xorstr_("SKIN HACK")); ImGui::Separator(); ImGui::Spacing();
            need_sync |= Toggle(xorstr_("WEAPON SKIN HACK"),         &sync_bool[xorstr_("bSkinHack")]);       ImGui::Spacing();
            need_sync |= Toggle(xorstr_("SHOW WEAPON SKIN EFFECTS"), &sync_bool[xorstr_("bShowSkinEffect")]); ImGui::Spacing();
            
            if (sync_bool[xorstr_("bSkinHack")]) {
                if (!g_skin_list_loaded) {
                    double t = ImGui::GetTime();
                    if (t - g_last_skin_load_try > 2.0) { g_last_skin_load_try = t; LoadSkinList(); }
                }
                ImGui::Separator(); ImGui::Spacing();
                need_sync |= Toggle(xorstr_("RANDOMIZE SKIN"), &sync_bool[xorstr_("bSkinRandom")]); ImGui::Spacing();
                if (!sync_bool[xorstr_("bSkinRandom")]) {
                    ImGui::TextColored(themeColor, xorstr_("PER-GUN SKIN SELECTOR")); ImGui::Separator(); ImGui::Spacing();
                    if (g_skin_list_loaded && !g_skin_list.empty()) {
                        float avH    = ImGui::GetContentRegionAvail().y - 8.f;
                        float idealH = (float)g_skin_list.size() * 54.f * adaptiveScale;
                        float childH = (idealH < avH) ? idealH : (avH > 60.f ? avH : 60.f);
                        ImGui::BeginChild(xorstr_("##SkinScr"), ImVec2(0, childH), false, 0);
                        ImGui::SetWindowFontScale(adaptiveScale);
                        float avW = ImGui::GetContentRegionAvail().x;
                        for (int gi = 0; gi < (int)g_skin_list.size(); gi++) {
                            auto& entry = g_skin_list[gi];
                            ImGui::TextColored(themeColor, xorstr_("%s"), entry.name.c_str());
                            std::string cid = xorstr_("##Sk_") + std::to_string(entry.equip_id);
                            std::string cl;
                            if (entry.selected_idx >= 0 && entry.selected_idx < (int)entry.skins.size())
                                cl = xorstr_("Skin #") + std::to_string(entry.skins[entry.selected_idx]);
                            else cl = xorstr_("Default");
                            ImGui::PushItemWidth(avW);
                            if (ImGui::BeginCombo(cid.c_str(), cl.c_str())) {
                                for (int si = 0; si < (int)entry.skins.size(); si++) {
                                    bool sel = (si == entry.selected_idx);
                                    std::string sl = xorstr_("Skin #") + std::to_string(entry.skins[si]);
                                    if (ImGui::Selectable(sl.c_str(), sel)) {
                                        entry.selected_idx = si;
                                        g_saved_skin_selections[entry.name] = si;
                                        WriteSkinSelections();
                                    }
                                    if (sel) ImGui::SetItemDefaultFocus();
                                }
                                ImGui::EndCombo();
                            }
                            ImGui::PopItemWidth(); ImGui::Spacing();
                        }
                        ImGui::EndChild();
                    } else {
                        ImGui::TextDisabled(xorstr_("Waiting for skin data..."));
                        ImGui::TextDisabled(xorstr_("(Launch the game and wait a moment)"));
                        ImGui::Spacing();
                        if (ImGui::Button(xorstr_("Retry##SKR"), ImVec2(-1,0)))
                            { g_skin_list_loaded = false; g_last_skin_load_try = -5.0; LoadSkinList(); }
                    }
                } else {
                    ImGui::TextDisabled(xorstr_("Random skin on each weapon equip."));
                }
            } else {
                ImGui::TextDisabled(xorstr_("Enable Skin Hack to use skin features."));
            }
        }
        // ── TAB 5: INFO ───────────────────────────────────────────────────────
        else if (ActiveTab == 5) {
            ImGui::TextColored(themeColor, xorstr_("MENU INFORMATION")); ImGui::Separator(); ImGui::Spacing();
            ImGui::Text(xorstr_("Name    : RyukoBS Freemium")); ImGui::Spacing();
            ImGui::Text(xorstr_("Version : %s"), myLauncherVersion.c_str()); ImGui::Spacing();
            ImGui::Text(xorstr_("FPS     : %.1f"), io.Framerate);
            ImGui::Spacing(); ImGui::Separator();
            ImGui::TextColored(themeColor, xorstr_("DEVICE INFORMATION")); ImGui::Separator(); ImGui::Spacing();
            ImGui::Text(xorstr_("Model : %s"), getDeviceName().c_str()); ImGui::Spacing();
            ImGui::Text(xorstr_("HWID  : %.20s..."), cached_uuid.c_str());
            ImGui::Spacing();
            if (ImGui::Button(xorstr_("COPY HWID"), ImVec2(-1, 34.f*adaptiveScale)))
                CopyLinkToClipboard(cached_uuid);
            ImGui::Spacing(); ImGui::Separator();
            ImGui::TextColored(themeColor, xorstr_("CREDITS")); ImGui::Separator(); ImGui::Spacing();
            ImGui::Text(xorstr_("Developer : RYUKO")); ImGui::Spacing();
            ImGui::BulletText(xorstr_("Telegram  : t.me/ryukobsnew")); ImGui::Spacing();
            ImGui::Spacing(); ImGui::Separator();
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f,0.5f,0.f,1.f));
            ImGui::TextWrapped(xorstr_("WARNING: Use at your own risk. Play safe."));
            ImGui::PopStyleColor();
        }
        // ── TAB 6: SHIELD ─────────────────────────────────────────────────────
        else if (ActiveTab == 6) {
        if (!g_is_premium) {
            // ── Free-tier: upgrade prompt ────────────────────────────────────
            ImGui::Spacing(); ImGui::Spacing();
            ImGui::TextColored(ImVec4(1.f, 0.75f, 0.1f, 1.f), xorstr_("THIS FEATURE IS FOR PAID KEYS ONLY!"));
            ImGui::Spacing();
            ImGui::TextWrapped(xorstr_("Firewall, Anti-Cheat Bypass and Memory Security are premium features available to VIP and Tester key holders."));
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
            ImGui::TextWrapped(xorstr_("Purchase a PAID key to unlock:"));
            ImGui::Spacing();
            ImGui::BulletText(xorstr_("Network Firewall (block detection endpoints)"));
            ImGui::BulletText(xorstr_("Anti-Cheat & Plugin Bypass"));
            ImGui::BulletText(xorstr_("Memory Security (anti-dump, CRC32, canary)"));
            ImGui::BulletText(xorstr_("Report Packet Drop"));
            ImGui::BulletText(xorstr_("Cheat Scan Evasion"));
            ImGui::BulletText(xorstr_("Plugin Whitelist Spoof"));
            ImGui::BulletText(xorstr_("JNI / dlopen Hide"));
            ImGui::BulletText(xorstr_("DNS Redirect & TLS Fingerprint Randomizer"));
            ImGui::BulletText(xorstr_("Auto Disconnect on Detection"));
            ImGui::BulletText(xorstr_("And more..."));
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
            ImGui::TextColored(themeColor, xorstr_("Current tier: FREE"));
            ImGui::TextDisabled(xorstr_("Buy PAID key : t.me/ryukodevv"));
        } else {
            // ── Premium-tier: sub-tab bar ─────────────────────────────────────
            SubBtn(xorstr_("Bypass"),   1);
            SubBtn(xorstr_("Advanced"), 2);
            SubBtn(xorstr_("Firewall"), 3);
            SubBtn(xorstr_("Net I/O"),  4);
            SubBtn(xorstr_("Memory"),   5);
            SubBtn(xorstr_("Spoof"),    6);
            ImGui::NewLine(); ImGui::Separator(); ImGui::Spacing();

            // ══════════════════════════════════════════════════════════════════
            // ── SUB-TAB 1: BYPASS ─────────────────────────────────────────────
            // ══════════════════════════════════════════════════════════════════
            if (ActiveSubTab == 1) {
                // ── live counter snapshots ────────────────────────────────────
                int bp_root   = g_bp_root_blocked.load(std::memory_order_relaxed);
                int bp_debug  = g_bp_debug_blocked.load(std::memory_order_relaxed);
                int bp_emu    = g_bp_emu_blocked.load(std::memory_order_relaxed);
                int bp_integ  = g_bp_integrity_bypassed.load(std::memory_order_relaxed);
                int bp_svc    = g_bp_svc_patched.load(std::memory_order_relaxed);
                int bp_ban    = g_bp_ban_blocked.load(std::memory_order_relaxed);
                int bp_rep    = g_bp_reports_blocked.load(std::memory_order_relaxed);
                int bp_maps   = g_bp_maps_hidden.load(std::memory_order_relaxed);
                int bp_total  = bp_root + bp_debug + bp_emu + bp_integ + bp_svc + bp_ban + bp_rep + bp_maps;

                // ── header banner ─────────────────────────────────────────────
                ImGui::TextColored(ImVec4(0.3f,1.f,0.45f,1.f), xorstr_("STEALTH BYPASS"));
                ImGui::SameLine();
                ImGui::TextDisabled(xorstr_("  |  Total intercepts: %d"), bp_total);
                ImGui::Spacing();

                // ── total-intercepts progress bar ─────────────────────────────
                {
                    float barW = ImGui::GetContentRegionAvail().x;
                    float fill = bp_total > 0 ? fminf((float)bp_total / 200.f, 1.f) : 0.f;
                    ImVec2 bpos = ImGui::GetCursorScreenPos();
                    ImDrawList* bdl = ImGui::GetWindowDrawList();
                    bdl->AddRectFilled(bpos, ImVec2(bpos.x + barW, bpos.y + 8.f * adaptiveScale), IM_COL32(30,30,30,200), 4.f);
                    if (fill > 0.f)
                        bdl->AddRectFilled(bpos, ImVec2(bpos.x + barW * fill, bpos.y + 8.f * adaptiveScale), IM_COL32(50,220,100,220), 4.f);
                    ImGui::Dummy(ImVec2(barW, 8.f * adaptiveScale));
                }
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                // ── per-category rows ─────────────────────────────────────────
                auto BpRow = [&](const char* label, const char* detail, int count, ImVec4 activeCol) {
                    bool active = count > 0;
                    ImVec4 col  = active ? activeCol : ImVec4(0.45f,0.45f,0.45f,1.f);
                    // dot indicator
                    ImVec2 dpos = ImGui::GetCursorScreenPos();
                    ImGui::GetWindowDrawList()->AddCircleFilled(
                        ImVec2(dpos.x + 5.f * adaptiveScale, dpos.y + 7.f * adaptiveScale),
                        4.f * adaptiveScale,
                        active ? IM_COL32(80,255,130,230) : IM_COL32(70,70,70,180));
                    ImGui::SetCursorScreenPos(ImVec2(dpos.x + 14.f * adaptiveScale, dpos.y));
                    ImGui::TextColored(col, xorstr_("%s"), label);
                    float rEdge = ImGui::GetContentRegionAvail().x + ImGui::GetCursorScreenPos().x - ImGui::GetWindowPos().x - ImGui::GetScrollX();
                    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 46.f * adaptiveScale);
                    if (active)
                        ImGui::TextColored(ImVec4(0.3f,1.f,0.5f,1.f), xorstr_("x%d"), count);
                    else
                        ImGui::TextDisabled(xorstr_("idle"));
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX());
                    ImGui::Indent(14.f * adaptiveScale);
                    ImGui::TextDisabled(xorstr_("%s"), detail);
                    ImGui::Unindent(14.f * adaptiveScale);
                    ImGui::Spacing();
                };

                BpRow(xorstr_("Root Detection"),
                      xorstr_("GetRootDir / SetRootDir spoofed"),
                      bp_root,  ImVec4(0.3f,1.f,0.45f,1.f));

                BpRow(xorstr_("Anti-Debug"),
                      xorstr_("ptrace TRACEME · fork · Breakpad Suspend/Resume blocked"),
                      bp_debug, ImVec4(0.3f,0.85f,1.f,1.f));

                BpRow(xorstr_("Emulator Detection"),
                      xorstr_("BlueStacks check returns FALSE"),
                      bp_emu,   ImVec4(1.f,0.75f,0.2f,1.f));

                BpRow(xorstr_("Integrity Checks"),
                      xorstr_("EVP_DigestVerifyFinal · X509_verify_cert bypassed"),
                      bp_integ, ImVec4(0.85f,0.4f,1.f,1.f));

                BpRow(xorstr_("SVC Patch"),
                      xorstr_("libAndroidCrashHandler.so SVC 0xD4000001 → NOP"),
                      bp_svc,   ImVec4(1.f,0.5f,0.2f,1.f));

                BpRow(xorstr_("Ban Logic"),
                      xorstr_("OnBanVoiceChange · ihttpsock_block_gets intercepted"),
                      bp_ban,   ImVec4(1.f,0.35f,0.35f,1.f));

                BpRow(xorstr_("Report Block"),
                      xorstr_("JNI reportPlayer · C++ SendReport nulled"),
                      bp_rep,   ImVec4(1.f,0.35f,0.35f,1.f));

                BpRow(xorstr_("Maps Hide"),
                      xorstr_("/proc/self/maps fopen filtered — cheat lib invisible"),
                      bp_maps,  ImVec4(0.4f,0.85f,1.f,1.f));

                ImGui::Separator(); ImGui::Spacing();

                // ── SVC patch count inline display ────────────────────────────
                if (bp_svc > 0) {
                    ImGui::TextColored(ImVec4(1.f,0.6f,0.2f,1.f),
                        xorstr_("  SVC patch: %d instruction(s) NOP'd"), bp_svc);
                    ImGui::Spacing();
                }

                // ── legacy toggles kept for compatibility ─────────────────────
                ImGui::Separator(); ImGui::Spacing();
                ImGui::TextColored(themeColor, xorstr_("LEGACY OVERRIDES")); ImGui::Spacing();
                Toggle(xorstr_("Bypass Plugin Detection"),    &sync_bool[xorstr_("bBypassPlugin")]);         ImGui::Spacing();
                Toggle(xorstr_("Bypass Game Report System"),  &sync_bool[xorstr_("bBypassGameAndReport")]);  ImGui::Spacing();
                ImGui::Spacing();
                ImGui::TextDisabled(xorstr_("Counters above update live. Green dot = bypass fired at least once this session."));

            // ══════════════════════════════════════════════════════════════════
            // ── SUB-TAB 2: ADVANCED SHIELD ────────────────────────────────────
            // ══════════════════════════════════════════════════════════════════
            } else if (ActiveSubTab == 2) {
                ImGui::TextColored(themeColor, xorstr_("ADVANCED SHIELD")); ImGui::Separator(); ImGui::Spacing();

                int rd  = g_sa_reports_dropped.load(std::memory_order_relaxed);
                int se  = g_sa_scans_evaded.load(std::memory_order_relaxed);
                int ph  = g_sa_plugins_hidden.load(std::memory_order_relaxed);
                int jh  = g_sa_jni_hidden.load(std::memory_order_relaxed);
                int dns = g_sa_dns_poison_count.load(std::memory_order_relaxed);
                int tls = g_sa_tls_randomized.load(std::memory_order_relaxed);
                int dc  = g_sa_disconnects.load(std::memory_order_relaxed);

                // ── Status row helpers ──
                // Icons MUST NOT be wrapped in xorstr_ — it XOR-scrambles the UTF-8 bytes
                auto SARowToggle = [&](const char* label, bool& tog, int cnt) {
                    ImVec4 col = tog ? ImVec4(0.25f,1.f,0.4f,1.f) : ImVec4(0.5f,0.5f,0.5f,0.8f);
                    ImGui::TextColored(col, xorstr_("%s"), label);
                    float rEdge = ImGui::GetContentRegionAvail().x;
                    ImGui::SameLine(rEdge - 80.f * adaptiveScale);
                    ImGui::TextDisabled(xorstr_("x%d"), cnt);
                    ImGui::SameLine();
                    ImGui::PushID(label);
                    ImGui::Checkbox(xorstr_("##t"), &tog);
                    ImGui::PopID();
                    ImGui::Spacing();
                };
                auto SARowStat = [&](const char* label, bool active, int cnt) {
                    ImVec4 col = active ? ImVec4(0.25f,1.f,0.4f,1.f) : ImVec4(0.55f,0.55f,0.55f,1.f);
                    ImGui::TextColored(col, xorstr_("%s"), label);
                    float rEdge = ImGui::GetContentRegionAvail().x;
                    ImGui::SameLine(rEdge - 46.f * adaptiveScale);
                    ImGui::TextDisabled(xorstr_("x%d"), cnt);
                    ImGui::Spacing();
                };


                SARowToggle(              xorstr_("Report Packet Drop"),    g_sa_report_drop_en,     rd);
                SARowStat  (              xorstr_("Cheat Scan Evasion"),    se > 0,                  se);
                SARowStat  (              xorstr_("Plugin Whitelist Spoof"), ph > 0,                 ph);
                SARowStat  (              xorstr_("JNI / dlopen Hide"),     jh > 0,                  jh);
                SARowStat  (              xorstr_("DNS Redirect"),           dns > 0,                dns);
                SARowStat  (              xorstr_("TLS Fingerprint Rand"),   tls > 0,                tls);
                SARowToggle(              xorstr_("Auto Disconnect"),       g_sa_auto_disconnect_en, dc);

                ImGui::Separator(); ImGui::Spacing();
                ImGui::TextColored(themeColor, xorstr_("Payload Inspector")); ImGui::Spacing();
                {
                    auto paySnap = sa_get_payload_snapshot();
                    float payH = 110.f * adaptiveScale;
                    ImGui::BeginChild(xorstr_("##PayLog"), ImVec2(ImGui::GetContentRegionAvail().x, payH), true,
                                      ImGuiWindowFlags_AlwaysVerticalScrollbar);
                    ImGui::SetWindowFontScale(adaptiveScale * 0.82f);
                    if (paySnap.empty()) {
                        ImGui::TextDisabled(xorstr_("  No suspicious packets intercepted yet..."));
                    } else {
                        for (const auto& e : paySnap)
                            ImGui::TextColored(ImVec4(1.f,0.5f,0.15f,1.f), "  %s", e.c_str());
                        ImGui::SetScrollHereY(0.f);
                    }
                    ImGui::EndChild();
                }

            // ══════════════════════════════════════════════════════════════════
            // ── SUB-TAB 3: FIREWALL ───────────────────────────────────────────
            // ══════════════════════════════════════════════════════════════════
            } else if (ActiveSubTab == 3) {
                // Banner
                ImGui::TextColored(ImVec4(0.3f,1.f,0.4f,1.f), xorstr_("Firewall Active"));
                ImGui::SameLine();
                ImGui::TextDisabled(xorstr_("  |  Blocked total: %d"), g_fw_blocked_total.load());
                ImGui::Spacing();

                // Sparkline — blocks per second (60 s)
                {
                    static double s_spark_last = 0.0;
                    double nowS = ImGui::GetTime();
                    if (nowS - s_spark_last >= 1.0) { s_spark_last = nowS; fw_sparkline_tick(); }
                    float  spW = ImGui::GetContentRegionAvail().x;
                    float  spH = 42.f;
                    ImVec2 sp  = ImGui::GetCursorScreenPos();
                    ImDrawList* sdl = ImGui::GetWindowDrawList();
                    sdl->AddRectFilled(sp, ImVec2(sp.x+spW, sp.y+spH), IM_COL32(14,4,4,220), 4.f);
                    int mxV = 1;
                    for (int i = 0; i < 60; i++) if (g_fw_sparkline[i] > mxV) mxV = g_fw_sparkline[i];
                    float bW = spW / 60.f;
                    for (int i = 0; i < 60; i++) {
                        int   idx = (g_fw_sparkline_idx + i) % 60;
                        float h   = (float)g_fw_sparkline[idx] / (float)mxV * (spH - 6.f);
                        if (h < 1.f) continue;
                        float bx = sp.x + i * bW;
                        sdl->AddRectFilled(ImVec2(bx, sp.y+spH-h-3.f), ImVec2(bx+bW-1.f, sp.y+spH-3.f), IM_COL32(220,40,40,220));
                    }
                    sdl->AddText(NULL, adaptiveScale*ImGui::GetFontSize()*0.72f,
                        ImVec2(sp.x+4.f, sp.y+3.f), IM_COL32(160,60,60,200), "blk/s  60s");
                    ImGui::Dummy(ImVec2(spW, spH));
                }
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                // Blocked Domains
                ImGui::TextColored(themeColor, xorstr_("Blocked Domains:")); ImGui::Spacing();
                {
                    auto domSnap = get_fw_domain_snapshot();
                    if (domSnap.empty()) {
                        ImGui::TextDisabled(xorstr_("  No blocked domain attempts yet..."));
                    } else {
                        float dH = fminf((float)domSnap.size() * 22.f + 10.f, ImGui::GetContentRegionAvail().y * 0.45f);
                        ImGui::BeginChild(xorstr_("##FWDom"), ImVec2(ImGui::GetContentRegionAvail().x, dH), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);
                        ImGui::SetWindowFontScale(adaptiveScale * 0.88f);
                        for (const auto& e : domSnap) {
                            ImGui::TextColored(ImVec4(1.f,0.35f,0.35f,1.f), "  %s", e.name.c_str());
                            ImGui::SameLine();
                            ImGui::TextDisabled(xorstr_(" — %d req | %d blocked"), e.attempts, e.blocked);
                        }
                        ImGui::EndChild();
                    }
                }
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                // Blocked IPs
                ImGui::TextColored(themeColor, xorstr_("Blocked IPs:")); ImGui::Spacing();
                {
                    auto ipSnap = get_fw_ip_snapshot();
                    if (ipSnap.empty()) {
                        ImGui::TextDisabled(xorstr_("  No blocked IP attempts yet..."));
                    } else {
                        float iH = fminf((float)ipSnap.size() * 22.f + 10.f, ImGui::GetContentRegionAvail().y * 0.85f);
                        ImGui::BeginChild(xorstr_("##FWIp"), ImVec2(ImGui::GetContentRegionAvail().x, iH), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);
                        ImGui::SetWindowFontScale(adaptiveScale * 0.88f);
                        for (const auto& e : ipSnap) {
                            ImGui::TextColored(ImVec4(1.f,0.35f,0.35f,1.f), "  %s", e.name.c_str());
                            ImGui::SameLine();
                            ImGui::TextDisabled(xorstr_(" — %d req | %d blocked"), e.attempts, e.blocked);
                        }
                        ImGui::EndChild();
                    }
                }

            // ══════════════════════════════════════════════════════════════════
            // ── SUB-TAB 4: NETWORK I/O ────────────────────────────────────────
            // ══════════════════════════════════════════════════════════════════
            } else if (ActiveSubTab == 4) {
                ImGui::TextColored(themeColor, xorstr_("NETWORK I/O")); ImGui::Separator(); ImGui::Spacing();
                {
                    long long sc = g_fw_send_count.load(std::memory_order_relaxed);
                    long long rc = g_fw_recv_count.load(std::memory_order_relaxed);
                    long long sb = g_fw_bytes_sent.load(std::memory_order_relaxed);
                    long long rb = g_fw_bytes_recv.load(std::memory_order_relaxed);
                    int       sx = g_fw_suspicious_count.load(std::memory_order_relaxed);
                    int       dr = g_fw_replay_drops.load(std::memory_order_relaxed);

                    // TX card
                    ImGui::TextColored(ImVec4(0.3f,0.85f,1.f,1.f), xorstr_("TX"));
                    ImGui::SameLine(); ImGui::Text(xorstr_("  %lld calls   %.2f KB"), sc, sb/1024.f);
                    ImGui::Spacing();
                    // RX card
                    ImGui::TextColored(ImVec4(0.3f,1.f,0.6f,1.f), xorstr_("RX"));
                    ImGui::SameLine(); ImGui::Text(xorstr_("  %lld calls   %.2f KB"), rc, rb/1024.f);
                    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                    // Suspicious
                    if (sx > 0)
                        ImGui::TextColored(ImVec4(1.f,0.55f,0.f,1.f), xorstr_("Suspicious TX packets: %d"), sx);
                    else
                        ImGui::TextDisabled(xorstr_("  No suspicious packets detected"));
                    ImGui::Spacing();

                    // Replay drops
                    if (dr > 0)
                        ImGui::TextColored(ImVec4(1.f,0.4f,0.4f,1.f), xorstr_("Replay-dropped packets: %d"), dr);
                    else
                        ImGui::TextDisabled(xorstr_("  No duplicate (replay) packets dropped"));
                    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                    // Report drop + disconnect summary (mirrors Advanced tab)
                    int rd2 = g_sa_reports_dropped.load(std::memory_order_relaxed);
                    int dc2 = g_sa_disconnects.load(std::memory_order_relaxed);
                    ImGui::Text(xorstr_("Ban-report packets dropped:  %d"), rd2);
                    ImGui::Spacing();
                    ImGui::Text(xorstr_("Auto-disconnects triggered:  %d"), dc2);
                }

            // ══════════════════════════════════════════════════════════════════
            // ── SUB-TAB 5: MEMORY SECURITY ────────────────────────────────────
            // ══════════════════════════════════════════════════════════════════
            } else if (ActiveSubTab == 5) {
                uint32_t total_alerts = g_sec_total_alerts.load(std::memory_order_relaxed);
                bool any_alert = total_alerts > 0;

                if (any_alert)
                    ImGui::TextColored(ImVec4(1.f,0.3f,0.3f,1.f), xorstr_("%s  Memory Security: %u alert(s)"), ICON_FA_SHIELD, total_alerts);
                else
                    ImGui::TextColored(ImVec4(0.3f,1.f,0.4f,1.f), xorstr_("%s  Memory Security: All Clear"), ICON_FA_SHIELD);
                ImGui::SameLine();
                ImGui::TextDisabled(xorstr_("  %u pages protected"), g_sec_dump_pages.load());
                ImGui::Spacing();

                // Security events sparkline
                {
                    static double s_sec_sp_last = 0.0;
                    double nowM = ImGui::GetTime();
                    if (nowM - s_sec_sp_last >= 1.0) { s_sec_sp_last = nowM; sec_sparkline_tick(); }
                    float  mspW = ImGui::GetContentRegionAvail().x;
                    float  mspH = 32.f;
                    ImVec2 msp  = ImGui::GetCursorScreenPos();
                    ImDrawList* mdl = ImGui::GetWindowDrawList();
                    mdl->AddRectFilled(msp, ImVec2(msp.x+mspW, msp.y+mspH), IM_COL32(4,4,16,220), 4.f);
                    int mxM = 1;
                    for (int i = 0; i < 60; i++) if (g_sec_sparkline[i] > mxM) mxM = g_sec_sparkline[i];
                    float bWm = mspW / 60.f;
                    for (int i = 0; i < 60; i++) {
                        int   idx2 = (g_sec_sparkline_idx + i) % 60;
                        float h2   = (float)g_sec_sparkline[idx2] / (float)mxM * (mspH - 4.f);
                        if (h2 < 1.f) continue;
                        float bx2 = msp.x + i * bWm;
                        mdl->AddRectFilled(ImVec2(bx2, msp.y+mspH-h2-2.f), ImVec2(bx2+bWm-1.f, msp.y+mspH-2.f), IM_COL32(80,120,255,220));
                    }
                    mdl->AddText(NULL, adaptiveScale*ImGui::GetFontSize()*0.72f,
                        ImVec2(msp.x+4.f, msp.y+3.f), IM_COL32(80,80,200,200), "sec-evt/s  60s");
                    ImGui::Dummy(ImVec2(mspW, mspH));
                }
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                // Feature status rows
                auto SecRow = [&](const char* label, bool ok, const char* extra) {
                    ImVec4 dot = ok ? ImVec4(0.25f,1.f,0.35f,1.f) : ImVec4(1.f,0.25f,0.25f,1.f);
                    ImGui::TextColored(dot, ok ? xorstr_(" OK ") : xorstr_("ALRT"));
                    ImGui::SameLine();
                    ImGui::Text(xorstr_("%s"), label);
                    if (extra && extra[0]) { ImGui::SameLine(); ImGui::TextDisabled(xorstr_("%s"), extra); }
                    ImGui::Spacing();
                };
                char tmp[80];
                snprintf(tmp, sizeof(tmp), xorstr_("(%u pages DONTDUMP)"), g_sec_dump_pages.load());
                SecRow(xorstr_("Anti-Memory-Dump"), g_sec_dump_pages.load() > 0, tmp);
                snprintf(tmp, sizeof(tmp), xorstr_("(checks: %llu  alerts: %u)"), (unsigned long long)g_sec_crc_checks.load(), g_sec_crc_alerts.load());
                SecRow(xorstr_("Self-Integrity CRC32"), g_sec_crc_ok.load(), tmp);
                snprintf(tmp, sizeof(tmp), xorstr_("(checks: %llu  alerts: %u)"), (unsigned long long)g_sec_wm_checks.load(), g_sec_wm_alerts.load());
                SecRow(xorstr_("Code Watermark"), g_sec_wm_ok.load(), tmp);
                snprintf(tmp, sizeof(tmp), xorstr_("(checks: %llu  alerts: %u)"), (unsigned long long)g_sec_canary_checks.load(), g_sec_canary_alerts.load());
                SecRow(xorstr_("Stack Canary"), g_sec_canary_ok.load(), tmp);
                snprintf(tmp, sizeof(tmp), xorstr_("(%u suspicious maps  alerts: %u)"), g_sec_heap_suspicious.load(), g_sec_heap_alerts.load());
                SecRow(xorstr_("Heap Spray Detector"), g_sec_heap_ok.load(), tmp);
                snprintf(tmp, sizeof(tmp), xorstr_("(alerts: %u)"), g_sec_mirror_alerts.load());
                SecRow(xorstr_("Read-Only Flag Mirror"), g_sec_mirror_ok.load(), tmp);
                snprintf(tmp, sizeof(tmp), xorstr_("(baseline: %d  current: %d  alerts: %u)"), g_sec_fd_baseline.load(), g_sec_fd_current.load(), g_sec_fd_alerts.load());
                SecRow(xorstr_("FD Leak Monitor"), g_sec_fd_ok.load(), tmp);

                ImGui::Separator(); ImGui::Spacing();
                ImGui::TextColored(themeColor, xorstr_("Security Events:")); ImGui::Spacing();
                {
                    auto secSnap = sec_get_events_snapshot();
                    if (secSnap.empty()) {
                        ImGui::TextDisabled(xorstr_("  No events yet — monitor starting..."));
                    } else {
                        float logH = fminf((float)secSnap.size() * 20.f + 10.f, ImGui::GetContentRegionAvail().y * 0.85f);
                        if (logH < 40.f) logH = 40.f;
                        ImGui::BeginChild(xorstr_("##SecLog"), ImVec2(ImGui::GetContentRegionAvail().x, logH), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);
                        ImGui::SetWindowFontScale(adaptiveScale * 0.88f);
                        for (const auto& ev : secSnap) {
                            bool isAlert = ev.find("ALERT") != std::string::npos;
                            if (isAlert) ImGui::TextColored(ImVec4(1.f,0.35f,0.35f,1.f), "  %s", ev.c_str());
                            else         ImGui::TextDisabled("  %s", ev.c_str());
                        }
                        ImGui::SetScrollHereY(1.f);
                        ImGui::EndChild();
                    }
                }
            // ══════════════════════════════════════════════════════════════════
            // ── SUB-TAB 6: SPOOF (HWID · Signature · Integrity) ──────────────
            // ══════════════════════════════════════════════════════════════════
            } else if (ActiveSubTab == 6) {
                ImGui::TextColored(themeColor, xorstr_("SPOOF SHIELD")); ImGui::Separator(); ImGui::Spacing();

                // ── Shared status-row helper ──────────────────────────────────
                auto SpoofRow = [&](const char* title, const char* subtitle,
                                    bool active, int count) {
                    ImVec4 col = active ? ImVec4(0.25f,1.f,0.4f,1.f) : ImVec4(0.55f,0.55f,0.55f,1.f);
                    ImGui::TextColored(col, xorstr_("%s"), title);
                    float rEdge = ImGui::GetContentRegionAvail().x;
                    ImGui::SameLine(rEdge - 52.f * adaptiveScale);
                    ImGui::TextDisabled(xorstr_("x%d"), count);
                    ImGui::Spacing();
                    ImGui::Indent(22.f * adaptiveScale);
                    ImGui::TextDisabled(xorstr_("%s"), subtitle);
                    ImGui::Unindent(22.f * adaptiveScale);
                    ImGui::Spacing();
                };


                int hwid_cnt  = g_sp_hwid_spoofs.load(std::memory_order_relaxed);
                int sig_cnt   = g_sp_sig_intercepts.load(std::memory_order_relaxed);
                int integ_cnt = g_sp_integrity_blocks.load(std::memory_order_relaxed);

                // ── A: HWID Spoof ─────────────────────────────────────────────
                SpoofRow( xorstr_("HWID Spoof"),
                    xorstr_("ro.serialno · ro.boot.serialno · IMEI properties replaced"),
                    g_sp_hwid_en, hwid_cnt);
                ImGui::Indent(22.f * adaptiveScale);
                Toggle(xorstr_("Enable HWID Spoof"), &g_sp_hwid_en); ImGui::Spacing();
                ImGui::Unindent(22.f * adaptiveScale);

                // Fake IDs display card
                {
                    float cW = ImGui::GetContentRegionAvail().x;
                    float cH = 68.f * adaptiveScale;
                    ImGui::SetWindowFontScale(adaptiveScale * 0.82f);
                    ImGui::TextDisabled(xorstr_("Serial : ")); ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.5f,0.85f,1.f,1.f), "%s", sp_fake_serial_cstr());
                    ImGui::TextDisabled(xorstr_("AndID : ")); ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.5f,0.85f,1.f,1.f), "%s", sp_fake_android_id_cstr());
                    ImGui::TextDisabled(xorstr_("MAC : ")); ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.5f,0.85f,1.f,1.f), "%s", sp_fake_mac_cstr());
                }
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                // ── B: Signature Verifier Bypass ──────────────────────────────
                SpoofRow(
                    xorstr_("Signature Verifier Bypass"),
                    xorstr_("APK hash comparisons from libGame intercepted via memcmp hook"),
                    g_sp_sig_en, sig_cnt);
                ImGui::Indent(22.f * adaptiveScale);
                Toggle(xorstr_("Enable Signature Bypass"), &g_sp_sig_en); ImGui::Spacing();
                if (sig_cnt == 0)
                    ImGui::TextDisabled(xorstr_("No checks intercepted yet — fires on first launch."));
                else
                    ImGui::TextColored(ImVec4(0.25f,1.f,0.4f,1.f),
                                       xorstr_("%d APK signature comparison(s) spoofed."), sig_cnt);
                ImGui::Unindent(22.f * adaptiveScale);
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                // ── C: Integrity API Neutralizer ─────────────────────────────
                SpoofRow(
                    xorstr_("Integrity API Neutralizer"),
                    xorstr_("play-integrity-pa.googleapis.com redirected  +  SSL_read intercept"),
                    g_sp_integ_en, integ_cnt);
                ImGui::Indent(22.f * adaptiveScale);
                Toggle(xorstr_("Enable Integrity Neutralizer"), &g_sp_integ_en); ImGui::Spacing();
                {
                    ImVec4 bCol = integ_cnt > 0 ? ImVec4(1.f,0.45f,0.15f,1.f) : ImVec4(0.4f,0.4f,0.4f,1.f);
                    ImGui::TextColored(bCol, xorstr_("DNS + SSL blocks: %d"), integ_cnt);
                }
                ImGui::Unindent(22.f * adaptiveScale);
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                // ── Combined status banner ────────────────────────────────────
                {
                    int total = hwid_cnt + sig_cnt + integ_cnt;
                    if (total > 0) {
                        ImGui::TextColored(ImVec4(0.25f,1.f,0.4f,1.f),
                            xorstr_("Spoof Shield Active — %d total intercepts"), total);
                    } else {
                        ImGui::TextDisabled(xorstr_("Spoof Shield standing by — counters start on game load"));
                    }
                }
            } // end sub-tab switch
        } // end else (premium)
        } // end else if (ActiveTab == 6)
        // ── TAB 9: SETTINGS ───────────────────────────────────────────────────
        else if (ActiveTab == 9) {
            ImGui::TextColored(themeColor, xorstr_("SETTINGS")); ImGui::Separator(); ImGui::Spacing();

            // FPS & Optimization (moved from OTHER tab)
            ImGui::TextColored(themeColor, xorstr_("FPS & OPTIMIZATION")); ImGui::Separator(); ImGui::Spacing();
            Toggle(xorstr_("UNLOCK 144 FPS"), &sync_bool[xorstr_("bUnlockFps")]); ImGui::Spacing();
            ImGui::TextDisabled(xorstr_("Higher delay = Better FPS & Less Heat")); ImGui::Spacing();
            ImGui::Text(xorstr_("ESP DELAY"));  ImGui::PushItemWidth(-1); need_sync |= ImGui::SliderFloat(xorstr_("##EDel"), &sync_float[xorstr_("fESP_Delay")], 0.f, 0.1f, xorstr_("%.3f ms")); ImGui::PopItemWidth(); ImGui::Spacing();
            ImGui::Text(xorstr_("AIM DELAY"));  ImGui::PushItemWidth(-1); need_sync |= ImGui::SliderFloat(xorstr_("##ADel"), &sync_float[xorstr_("fAIM_Delay")], 0.f, 0.1f, xorstr_("%.3f ms")); ImGui::PopItemWidth(); ImGui::Spacing();
            ImGui::Separator(); ImGui::Spacing();

            // UI (moved from OTHER tab)
            ImGui::TextColored(themeColor, xorstr_("UI")); ImGui::Separator(); ImGui::Spacing();
            Toggle(xorstr_("SHOW FLOATING ICON"), &showFloatingIcon); ImGui::Spacing();
          //  Toggle(xorstr_("STEALTH MODE (Hide from Screenshots)"), &g_stealth_mode); ImGui::Spacing();
          //  ImGui::TextDisabled(xorstr_("Hides menu from screenshots & screen recording.")); ImGui::Spacing();
            ImGui::Separator(); ImGui::Spacing();

            // Configuration save (moved from OTHER tab)
            ImGui::TextColored(themeColor, xorstr_("CONFIGURATION")); ImGui::Separator(); ImGui::Spacing();
            {
                int  st = g_save_cfg_state.load();
                bool disabled = (st != SAVE_IDLE);
                if (st == SAVE_DONE && ([&]{ struct timespec _ts; sc_clock_gettime(CLOCK_MONOTONIC,&_ts); return (double)_ts.tv_sec+_ts.tv_nsec*1e-9; }()-g_save_cfg_state_time) > 1.5)
                    { g_save_cfg_state.store(SAVE_IDLE); st = SAVE_IDLE; disabled = false; }
                ImGui::BeginDisabled(disabled);
                ImVec2 bs2(-1, 34.f*adaptiveScale);
                bool clicked = false;
                if      (st == SAVE_INPROGRESS) clicked = ImGui::Button(xorstr_("Saving..."), bs2);
                else if (st == SAVE_DONE)       clicked = ImGui::Button(xorstr_("Saved!"),    bs2);
                else                            clicked = ImGui::Button(xorstr_("Save Config"),bs2);
                if (clicked && !disabled) {
                    g_save_cfg_state.store(SAVE_INPROGRESS);
                    g_save_cfg_state_time = ImGui::GetTime();
                    std::thread([] {
                        std::this_thread::sleep_for(std::chrono::milliseconds(350));
                        SaveConfig();
                        // ImGui::GetTime() is NOT thread-safe — use monotonic clock instead
                        struct timespec ts; sc_clock_gettime(CLOCK_MONOTONIC, &ts);
                        g_save_cfg_state_time = (double)ts.tv_sec + ts.tv_nsec * 1e-9;
                        g_save_cfg_state.store(SAVE_DONE);
                    }).detach();
                }
                ImGui::EndDisabled();
            }
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            // Floating icon size
            ImGui::TextColored(themeColor, xorstr_("FLOATING ICON")); ImGui::Separator(); ImGui::Spacing();
            ImGui::Text(xorstr_("ICON SIZE"));
            ImGui::PushItemWidth(-1);
            ImGui::SliderFloat(xorstr_("##IcSz"), &sync_float[xorstr_("fIcon_Size")], 40.f, 160.f, xorstr_("%.0f px"));
            ImGui::PopItemWidth(); ImGui::Spacing();
            if (ImGui::Button(xorstr_("Reset Icon Size"), ImVec2(-1, 0)))
                sync_float[xorstr_("fIcon_Size")] = 90.f;

            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            // Menu opacity
            ImGui::TextColored(themeColor, xorstr_("MENU")); ImGui::Separator(); ImGui::Spacing();
            ImGui::Text(xorstr_("OPACITY"));
            ImGui::PushItemWidth(-1);
            ImGui::SliderFloat(xorstr_("##MenuOp"), &g_menu_opacity, 0.30f, 1.f, xorstr_("%.2f"));
            ImGui::PopItemWidth(); ImGui::Spacing();
            if (ImGui::Button(xorstr_("Reset Opacity"), ImVec2(-1, 0))) g_menu_opacity = 0.97f;

            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            // Anti-debug status (Feature 45)
            ImGui::TextColored(themeColor, xorstr_("ANTI-DEBUG")); ImGui::Separator(); ImGui::Spacing();
            {
                bool traced = g_antidebug_tracer.load(std::memory_order_relaxed);
                int  kills  = g_antidebug_kills.load(std::memory_order_relaxed);
                if (traced)
                    ImGui::TextColored(ImVec4(1.f,0.3f,0.3f,1.f), xorstr_("  Tracer DETECTED — killed"));
                else
                    ImGui::TextColored(ImVec4(0.3f,1.f,0.4f,1.f), xorstr_("  Clean (no tracer/frida)"));
                ImGui::TextDisabled(xorstr_("  Hostile processes killed: %d"), kills);
            }
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            // Replay filter status (Feature 47)
            ImGui::TextColored(themeColor, xorstr_("REPLAY FILTER")); ImGui::Separator(); ImGui::Spacing();
            {
                int drops = g_fw_replay_drops.load(std::memory_order_relaxed);
                ImGui::TextDisabled(xorstr_("  Duplicate packets dropped: %d"), drops);
            }
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            // Crash reporter info
            ImGui::TextColored(themeColor, xorstr_("CRASH REPORTER")); ImGui::Separator(); ImGui::Spacing();
            ImGui::TextDisabled(xorstr_("Dumps crash info (signal, fault addr) to:"));
            ImGui::TextDisabled(xorstr_("/sdcard/RyukoBSMod/crash.txt"));

            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            // Memory usage (Feature 20)
            ImGui::TextColored(themeColor, xorstr_("MEMORY")); ImGui::Separator(); ImGui::Spacing();
            long rss = g_mem_rss_kb.load(std::memory_order_relaxed);
            if (rss > 0) {
                float mb = rss / 1024.f;
                ImU32 col = (mb > 512.f) ? IM_COL32(255,100,50,255)
                          : (mb > 256.f) ? IM_COL32(255,200,50,255)
                                         : IM_COL32(100,220,100,255);
                // mini bar
                float bw = ImGui::GetContentRegionAvail().x;
                float pct = rbs_clamp(mb / 1024.f, 0.f, 1.f);
                ImVec2 bp = ImGui::GetCursorScreenPos();
                ImDrawList* bdl = ImGui::GetWindowDrawList();
                bdl->AddRectFilled(bp, ImVec2(bp.x+bw, bp.y+8.f), IM_COL32(20,10,10,180), 3.f);
                bdl->AddRectFilled(bp, ImVec2(bp.x+bw*pct, bp.y+8.f), col, 3.f);
                ImGui::Dummy(ImVec2(bw, 8.f)); ImGui::Spacing();
                ImGui::TextColored(ImVec4(
                    ((col>>0)&0xFF)/255.f, ((col>>8)&0xFF)/255.f,
                    ((col>>16)&0xFF)/255.f, 1.f),
                    xorstr_("RAM: %ld KB (%.1f MB)"), rss, mb);
            } else {
                ImGui::TextDisabled(xorstr_("Collecting..."));
            }
        }
        // ── TAB 7: LOGS ───────────────────────────────────────────────────────
        else if (ActiveTab == 7) {
            ImGui::TextColored(themeColor, xorstr_("REALTIME LOGS")); ImGui::Separator(); ImGui::Spacing();
            ImGui::TextDisabled(xorstr_("Live logs from srcpy (Python engine) via FIFO.")); ImGui::Spacing();
            if (ImGui::Button(xorstr_("Clear"))) clear_realtime_logs();
            ImGui::SameLine();
            if (ImGui::Button(xorstr_("Copy Logs"))) {
                auto snap = get_realtime_logs_snapshot();
                std::string all; for (const auto& l : snap) { all += l; all += '\n'; }
                CopyLinkToClipboard(all);
            }
            ImGui::SameLine(); ImGui::Checkbox(xorstr_("Auto scroll"), &realtime_logs_autoscroll);
            ImGui::Spacing();
            float logsH = ImGui::GetContentRegionAvail().y;
            ImGui::BeginChild(xorstr_("##LogsChild"), ImVec2(0, logsH), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);
            ImGui::SetWindowFontScale(adaptiveScale);
            { auto snap = get_realtime_logs_snapshot();
              for (const auto& line : snap) ImGui::TextWrapped(xorstr_("%s"), line.c_str());
              if (realtime_logs_autoscroll) ImGui::SetScrollHereY(1.f);
            }
            ImGui::EndChild();
        }

        ImGui::EndChild(); // ##RBS_Content
        ImGui::SetWindowFontScale(1.f);

        // ── Resize handle ──────────────────────────────────────────────────────
        {
            ImVec2 osz  = ImGui::GetWindowSize();
            ImVec2 opos = ImGui::GetWindowPos();
            float  gs   = resizeGs;
            ImVec2 br   = ImVec2(opos.x+osz.x, opos.y+osz.y);
            ImVec2 btnTL= ImVec2(br.x-gs, br.y-gs);
            bool pHere  = g_gest.x>=btnTL.x && g_gest.x<=br.x && g_gest.y>=btnTL.y && g_gest.y<=br.y;
            bool cHere  = io.MousePos.x>=btnTL.x && io.MousePos.x<=br.x && io.MousePos.y>=btnTL.y && io.MousePos.y<=br.y;
            bool rAct   = pHere && io.MouseDown[0] && ImGui::IsMouseDragging(0, 1.f);
            bool rHov   = cHere && io.MouseDown[0];
            ImDrawList* fdl = ImGui::GetForegroundDrawList();
            ImU32 bgCol = rAct ? IM_COL32(90,8,8,230) : rHov ? IM_COL32(55,8,8,180) : IM_COL32(28,8,8,140);
            fdl->AddRectFilled(btnTL, br, bgCol, 6.f, ImDrawFlags_RoundCornersBottomRight);
            ImU32 lnCol = rAct ? IM_COL32(255,80,80,255) : rHov ? IM_COL32(220,40,40,235) : IM_COL32(190,20,20,205);
            float offs[3] = {gs*0.32f, gs*0.56f, gs*0.80f};
            for (int i = 0; i < 3; i++) {
                float d = offs[i];
                ImVec2 a = ImVec2(br.x-d, br.y-5.f), b = ImVec2(br.x-5.f, br.y-d);
                fdl->AddLine(ImVec2(a.x+1,a.y+1),ImVec2(b.x+1,b.y+1),IM_COL32(0,0,0,110),2.5f);
                fdl->AddLine(a, b, lnCol, 2.5f);
            }
            if (rAct) {
                float nW = rbs_clamp(osz.x+io.MouseDelta.x, 280.f, scrW*0.98f);
                float nH = rbs_clamp(osz.y+io.MouseDelta.y, 180.f, scrH*0.98f);
                ImGui::SetWindowSize(ImVec2(nW, nH));
            }
        }

        ImGui::PopStyleVar(8); // inner
    }
    ImGui::End();
    ImGui::PopStyleVar(); // WindowPadding
    ImGui::PopStyleVar(); // Alpha (opacity)
    ImGui::PopStyleVar(8);
    ImGui::PopStyleColor(22);

    if (need_sync) sync_with_py();
}

// ─── Python injection hook ────────────────────────────────────────────────────
DEFINES(void*, _v07,  const char* filename, int flags) { return nullptr; }
DEFINES(void*, _xv07, const char* filename, int flags) { return nullptr; }

static int iLoaded = 0, iLoadAt = 2;
DEFINES(void*, iMissMyWife, const char* v0, int v1, void* v2, void* v3, void* v4) {
    static bool isPythonInjected = false;
    if (v1 == 257) {
        iLoaded++;
        if (iLoaded >= iLoadAt && !isPythonInjected) {
            isPythonInjected = true;
            LOGI(xorstr_("[LOG] Executing main cheat."));
            _iMissMyWife(srcpy, 257, v2, v3, NULL);
        }
    }
    return _iMissMyWife(v0, v1, v2, v3, v4);
}

// ─── Pattern scan ─────────────────────────────────────────────────────────────
uintptr_t FindPattern(const char* libName, const std::string& pattern) {
    int fp = sc_open(xorstr_("/proc/self/maps"), O_RDONLY);
    if (fp < 0) return 0;
    uintptr_t start = 0, end = 0; char line[512];
    while (sc_readline(fp, line, sizeof(line))) {
        if (strstr(line, libName) && strstr(line, xorstr_("r-xp")))
            { sscanf(line, xorstr_("%lx-%lx"), &start, &end); break; }
    }
    sc_close(fp);
    if (start == 0) return 0;
    std::vector<int> pat;
    std::stringstream ss(pattern);
    std::string hexByte;
    while (ss >> hexByte) {
        if (hexByte == xorstr_("??") || hexByte == xorstr_("?")) pat.push_back(-1);
        else pat.push_back((int)std::strtol(hexByte.c_str(), nullptr, 16));
    }
    uint8_t* mem = (uint8_t*)start;
    size_t   sz  = end - start, patLen = pat.size();
    for (size_t i = 0; i < sz - patLen; i++) {
        bool found = true;
        for (size_t j = 0; j < patLen; j++)
            if (pat[j] != -1 && mem[i+j] != (uint8_t)pat[j]) { found = false; break; }
        if (found) return start + i;
    }
    return 0;
}

// ─── MyStart ──────────────────────────────────────────────────────────────────
extern "C" ANativeActivity* GetANativeActivity();

static void MyStart() {
    std::thread([] {
        sc_nanosleep(2, 0);
        ANativeActivity* activity = nullptr;
        while (!activity) {
            activity = GetANativeActivity();
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }

        android::AImGui imgui({ activity, true });
        g_imgui_ptr         = &imgui;
        bool drwSetup       = false;
        bool prevImguiValid = false;

        while (true) {
            auto frameStart = std::chrono::steady_clock::now();

            bool currImguiValid = (bool)imgui;

            // Detect context recreation (was valid, now valid again after reinit).
            // Reset drwSetup so fonts/textures are rebuilt for the new GL context.
            if (!prevImguiValid && currImguiValid && drwSetup) {
                drwSetup        = false;
                // Old GL textures belong to the destroyed context — null them out
                rbsLogoTexture = 0;
                rbsLogoW       = 0; rbsLogoH = 0;
                bg_texture     = 0;
                TitleFont       = nullptr;
                font::lexend_bold = nullptr;
            }
            prevImguiValid = currImguiValid;

            if (!drwSetup && currImguiValid) {
                ImGuiIO& io = ImGui::GetIO();
                io.ConfigWindowsMoveFromTitleBarOnly = true;
                io.IniFilename = NULL;

                // Clear any fonts left by InitEnvironment's AddFontDefault,
                // then build a minimal atlas (OversampleH/V = 1 for speed).
                io.Fonts->Clear();
                ImFontConfig font_cfg;
                font_cfg.OversampleH = 1; font_cfg.OversampleV = 1;
                font_cfg.PixelSnapH  = true;

                // Use GetGlyphRangesDefault() — covers ASCII + Latin Extension.
                // GetGlyphRangesChineseFull() produced a 8000-glyph atlas that
                // could fail to build on low-end devices, causing garbled text.
                TitleFont = io.Fonts->AddFontFromMemoryTTF(
                    (void*)roominfofont, (int)sizeof(roominfofont),
                    28.5f, &font_cfg, io.Fonts->GetGlyphRangesDefault());
                if (!TitleFont) TitleFont = io.Fonts->AddFontDefault();
                font::lexend_bold = io.Fonts->AddFontFromMemoryTTF(
                    (void*)lexend_bold, (int)lexend_bold_size, 28.f, &font_cfg,
                    io.Fonts->GetGlyphRangesDefault());
                if (!font::lexend_bold) font::lexend_bold = TitleFont;
                io.FontDefault = TitleFont;

                // Lazy-load rbs logo on first use (see floating icon section)
                bg_texture      = SafeLoadTexture((unsigned char*)bg,       (int)bg_len);

                if (sync_float[xorstr_("fESP_LineThickness")] <= 0.f)
                    sync_float[xorstr_("fESP_LineThickness")] = 2.f;
                if (sync_float[xorstr_("fAIM_Fov")] <= 0.f)
                    sync_float[xorstr_("fAIM_Fov")] = 150.f;

                ImGuiStyle& style = ImGui::GetStyle();
                style.WindowRounding    = 6.f; style.ChildRounding     = 5.f;
                style.FrameRounding     = 4.f; style.ScrollbarRounding = 4.f;
                style.GrabRounding      = 4.f; style.WindowBorderSize  = 1.f;
                style.FrameBorderSize   = 0.f;
                // Larger touch extra padding so small widgets are easier to hit
                style.TouchExtraPadding = ImVec2(16.f, 16.f);

                // Default values for new keys (no-op if already set by Python sync)
                if (sync_float[xorstr_("fESP_MaxDistance")] == 0.f)
                    sync_float[xorstr_("fESP_MaxDistance")] = 200.f;
                if (sync_float[xorstr_("fIcon_Size")] == 0.f)
                    sync_float[xorstr_("fIcon_Size")] = 90.f;

                start_realtime_log_reader();
                rbs_start_crash_reporter();
                // install_firewall() is deferred to post-auth; called only for premium users
                rbs_start_mem_monitor();
                rbs_start_antidebug();
                //rbs_start_security_monitor();
                drwSetup = true;
            }

            // Apply stealth mode if toggled
            if (g_stealth_mode != g_stealth_mode_prev) {
                android::ANwCreator::SetStealthMode(imgui.GetActivity(), imgui.GetNativeWindow(), g_stealth_mode);
                g_stealth_mode_prev = g_stealth_mode;
            }

            imgui.BeginFrame();
            ImGuiIO& io = ImGui::GetIO();
            Width  = (int)io.DisplaySize.x;
            Height = (int)io.DisplaySize.y;

            DrawMenu(io);

            // Refresh entity snapshot once per frame (single mutex lock, reused by all draw fns)
            refresh_frame_entities();

            ImGui::SetNextWindowPos(ImVec2(0.f, 0.f));
            ImGui::SetNextWindowSize(ImVec2((float)Width, (float)Height));
            ImGui::Begin(xorstr_("ESP_Overlay"), nullptr,
                ImGuiWindowFlags_NoTitleBar   | ImGuiWindowFlags_NoResize    |
                ImGuiWindowFlags_NoMove       | ImGuiWindowFlags_NoScrollbar |
                ImGuiWindowFlags_NoInputs     | ImGuiWindowFlags_NoBackground|
                ImGuiWindowFlags_NoSavedSettings);
            // Only draw ESP when entity data is actively flowing (in-game).
            // g_entityDataFlowing goes false 3 s after last entity packet — lobby state.
            if (g_entityDataFlowing.load()) {
                noMore(ImGui::GetWindowDrawList());
                visiblePlayerss(ImGui::GetWindowDrawList());
            }
            ImGui::End();

            imgui.EndFrame();

            auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - frameStart).count();
            long sleepUs = 16667L - elapsed;
            if (sleepUs > 500L)
                std::this_thread::sleep_for(std::chrono::microseconds(sleepUs));
        }
    }).detach();
}

// ─── Feature 19: Crash reporter ───────────────────────────────────────────────
static void rbs_crash_handler(int sig, siginfo_t* si, void* /*ucontext*/) {
    // Write crash info to a file then re-raise default handler
    sc_mkdir("/sdcard/RyukoBSMod", 0755);
    int fd = sc_open("/sdcard/RyukoBSMod/crash.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        time_t t = time(nullptr);
        char ts[64]; strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", localtime(&t));
        sc_writef(fd, "RyukoBS Crash Report\nTime   : %s\nSignal : %d\n", ts, sig);
        if (si) {
            sc_writef(fd, "Code   : %d\nAddress: %p\n", si->si_code, si->si_addr);
        }
        sc_close(fd);
    }
    // Restore default and re-raise so the system still produces a tombstone
    signal(sig, SIG_DFL);
    raise(sig);
} 

static void rbs_start_crash_reporter() {
    struct sigaction sa{};
    sa.sa_sigaction = rbs_crash_handler;
    sa.sa_flags     = SA_SIGINFO | SA_RESETHAND;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, nullptr);
    sigaction(SIGABRT, &sa, nullptr);
    sigaction(SIGBUS,  &sa, nullptr);
    sigaction(SIGFPE,  &sa, nullptr);
    sigaction(SIGILL,  &sa, nullptr);
    LOGI(xorstr_("[RBS] Crash reporter installed"));
}

// ─── Feature 20: Memory usage monitor ─────────────────────────────────────────
static void rbs_start_mem_monitor() {
    if (g_mem_monitor_running.exchange(true)) return; // already running
    std::thread([]() {
        while (g_mem_monitor_running.load()) {
            int f = sc_open("/proc/self/status", O_RDONLY);
            if (f >= 0) {
                char line[128];
                while (sc_readline(f, line, sizeof(line))) {
                    if (__builtin_strncmp(line, "VmRSS:", 6) == 0) {
                        long kb = 0;
                        sscanf(line, "VmRSS: %ld kB", &kb);
                        g_mem_rss_kb.store(kb, std::memory_order_relaxed);
                        break;
                    }
                }
                sc_close(f);
            }
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    }).detach();
    LOGI(xorstr_("[RBS] Memory monitor started"));
}
// apply bypass patch 

void rbs_start_bypass() {
    ANTIHOOK(oxorany("libNetEaseCrashSight.so"));
    ANTIHOOK(oxorany("libryukobs.so"));
    static uintptr_t isFoundLibrary = 0;
    while (!isFoundLibrary) {
        isFoundLibrary = Tools::GetBaseAddress(oxorany("libunitrace_dumper.so"));
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    LOGI(xorstr_("[OK] bypass found at address Ox%lx"), (unsigned long)isFoundLibrary);
    MemoryPatch::createWithHex(OBFUSCATE("libunitrace_dumper.so"), 0x6F7D4,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify();
    MemoryPatch::createWithHex(OBFUSCATE("libunitrace_dumper.so"), 0x686D0,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify();
    MemoryPatch::createWithHex(OBFUSCATE("libunitrace_dumper.so"), 0x6EB00,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify();
    MemoryPatch::createWithHex(OBFUSCATE("libunitrace_dumper.so"), 0xF3198,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify();
    MemoryPatch::createWithHex(OBFUSCATE("libunitrace_dumper.so"), 0xF3068,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify();
    MemoryPatch::createWithHex(OBFUSCATE("libunitrace_dumper.so"), 0x6A824,  OBFUSCATE("00 00 80 D2 C0 03 5F D6")).Modify();
    ANTIHOOK(oxorany("libunitrace_dumper.so"));
}
 
// ─── Hack thread ──────────────────────────────────────────────────────────────
void* hack_thread(void*) {
        MyStart();
    sc_nanosleep(3, 0);
    auto libGame = absoluteAddress(oxorany("libGame.so"));
    if (!libGame) { LOGI(xorstr_("[FATAL] Failed to get libGame base")); return 0; }
    LOGI(xorstr_("[OK] libGame.so at 0x%lx"), (unsigned long)libGame);
    
    create_directory_recursive(xorstr_("/data/user/0/com.ryukobs.app/cache"));
    

    std::string pyPat = xorstr_("FD 7B BB A9 F9 0B 00 F9 F8 5F 02 A9 F6 57 03 A9 F4 4F 04 A9 FD 03 00 91 F4 03 04 AA F5 03 03 AA F6 03 02 AA F7 03 01 2A F8 03 00 AA");
    uintptr_t pyAddr  = FindPattern(xorstr_("libGame.so"), pyPat);
    if (pyAddr != 0) {
        LOGI(xorstr_("[OK] Python Engine pattern found"));
        HOOKI(pyAddr, iMissMyWife);
    } else {
        LOGI(xorstr_("[WARN] Pattern not found, using fallback offset"));
        HOOKI((ptr)libGame + 0x471A918, iMissMyWife);
    }

    start_entity_reader();
    
    return 0;
}

// ─── JNI_OnLoad ───────────────────────────────────────────────────────────────
extern "C" void InitNativeActivityHelper(JavaVM* vm);

extern "C"
JNIEXPORT jint JNICALL
JNI_OnLoad(JavaVM* vm, void* reserved) {
    JNIEnv* env;
    jvm = vm;
    if (vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
    InitNativeActivityHelper(vm);
    LOGI(xorstr_("[JNI] JNI_OnLoad called"));
    static bool started = false;
    if (!started) {
        started = true;
        srand((unsigned)time(nullptr));
        sc_nanosleep(0, (long)(rand() % 1000 + 500) * 1000000L);
        LOGI(xorstr_("=============================="));
        LOGI(xorstr_("RyukoBS MOD - INITIATED"));
        LOGI(xorstr_("=============================="));
        std::thread(hack_thread, nullptr).detach();
        std::thread(rbs_start_bypass).detach();
    }
    return JNI_VERSION_1_6;
}

