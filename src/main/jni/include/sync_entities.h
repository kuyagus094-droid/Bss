#pragma once

#include "../syscall.h"
#include <iostream>
#include <string>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include <poll.h>

#include <vector>
#include <thread>
#include <chrono>
#include <atomic>
#include <mutex>
#include <sstream>
#include <map>

#include "json.hpp"
using json = nlohmann::json;

static ImVec2 aim_target_screen = ImVec2(0, 0);
static std::atomic<bool> aim_target_valid{false};
static std::atomic<bool> aim_target_visible{false};  // ✅ TAMBAHKAN INI

static const char* ENTITY_FIFO_PATH = "/data/user/0/com.dualspace.multispace.android/cache/esync";


struct Entity {
    std::map<std::string, std::vector<float>> bones;
    std::string entity_name;
    bool is_on_screen;
    bool is_bot;
    bool is_knocked;
    bool is_visible;
    int team_id;
    bool is_alive;
    bool is_snap;
    int id;
    float is_health = 0.0f;     
    float max_health = 125.0f;  
    float is_armor = 0.0f;    
    float max_armor = 100.0f;  
};



static std::vector<Entity> entities;
static std::mutex entities_mutex;
static std::atomic<bool> entity_thread_running{false};

// ============= MATCH STATE TRACKING =============
// These atomics let main.cpp know whether srcpy is actually producing entity
// data (i.e. it ran inside a live match) vs. ran dry in the lobby.
//
// g_entityDataFlowing  → true while the FIFO is delivering entities
// g_lastEntityTime     → monotonic second-timestamp of the last entity batch
// g_scrpyNeedsRerun    → set true by the reader when flow was lost; cleared
//                        by iMissMyWife after it re-runs srcpy
static std::atomic<bool>    g_entityDataFlowing{false};
static std::atomic<int64_t> g_lastEntityTime{0};
static std::atomic<bool>    g_scrpyNeedsRerun{false};

static bool ensure_entity_fifo() {
    // Check for existing path via open + sc_fstat (bypasses libc stat hook)
    {
        int _tmpfd = sc_open(ENTITY_FIFO_PATH, O_RDONLY | O_NONBLOCK);
        if (_tmpfd >= 0) {
            struct stat st;
            bool is_fifo = (sc_fstat(_tmpfd, &st) == 0 && S_ISFIFO(st.st_mode));
            sc_close(_tmpfd);
            if (is_fifo) {
                LOGI("Using existing FIFO at %s", ENTITY_FIFO_PATH);
                return true;
            }
            sc_unlink(ENTITY_FIFO_PATH);
        }
    }

    if (sc_mkfifo(ENTITY_FIFO_PATH, 0666) != 0) {
        LOGI("Failed to create entity FIFO: %s", strerror(errno));
        return false;
    }
    
    LOGI("Entity FIFO created at %s", ENTITY_FIFO_PATH);
    return true;
}

static void entity_reader_thread_func() {
    LOGI("Entity reader thread started");
    
    if (!ensure_entity_fifo()) {
        LOGI("Failed to create entity FIFO, thread exiting");
        return;
    }
    
    int fd = -1;
    
    while (entity_thread_running) {
        if (fd < 0) {
            fd = sc_open(ENTITY_FIFO_PATH, O_RDONLY | O_NONBLOCK);

            if (fd < 0) {
                if (errno == ENXIO) { // No writer attached yet, this is normal
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    continue;
                } else {
                    LOGI("Error opening entity FIFO: %s", strerror(errno));
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    continue;
                }
            }
        }
        
        struct pollfd pfd = {0};
        pfd.fd = fd;
        pfd.events = POLLIN;
        
        int poll_result = poll(&pfd, 1, 100);
        
        if (poll_result < 0) {
            LOGI("Poll error on entity FIFO: %s", strerror(errno));
            sc_close(fd);
            fd = -1;
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        } else if (poll_result == 0) {
            // FIFO is idle — check if entity flow has gone stale.
            if (g_entityDataFlowing.load()) {
                int64_t now = (int64_t)time(nullptr);
                if (now - g_lastEntityTime.load() > 3) {
                    g_entityDataFlowing = false;
                    g_scrpyNeedsRerun   = true;
                    // Clear stale entities so ESP ghosts vanish immediately
                    {
                        std::lock_guard<std::mutex> lk(entities_mutex);
                        entities.clear();
                    }
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }
        
        // ── Accumulate raw bytes; process only complete newline-delimited lines ─
        //
        // Two bugs in the old code caused the firing-mode crash:
        //
        // 1. BUFFER TOO SMALL — char buffer[15536] can hold at most ~15 KB.
        //    A real match with 10+ players and 17 bones each produces 50-100 KB
        //    of entity JSON per tick.  read() would silently truncate every
        //    batch mid-line, so json::parse() would throw on every single frame.
        //
        // 2. EXCEPTION UNWINDING BROKEN FOR MANUALLY MAPPED LIBS — The Android
        //    C++ runtime finds exception-handling tables (.eh_frame) by walking
        //    the list of registered shared objects via dl_iterate_phdr.  A
        //    manually mapped library is never registered with the linker, so the
        //    unwinder cannot locate its tables.  Any thrown exception calls
        //    std::terminate() instead of reaching the catch block — instant crash.
        //
        // Fix A: keep a persistent accumulator string and only consume lines
        //        that end with '\n', so partial lines wait for the next read().
        // Fix B: use json::parse(..., nullptr, false) — the noexcept overload —
        //        which returns a discarded value instead of throwing.

        static std::string line_accumulator;

        char tmp[65536];
        ssize_t bytes_read = sc_read(fd, tmp, sizeof(tmp) - 1);

        if (bytes_read < 0) {
            if (errno != EAGAIN) {
                LOGI("Error reading from entity FIFO: %s", strerror(errno));
                sc_close(fd);
                fd = -1;
                line_accumulator.clear();
            }
            continue;
        } else if (bytes_read == 0) {
            sc_close(fd);
            fd = -1;
            line_accumulator.clear();
            continue;
        }

        tmp[bytes_read] = '\0';
        line_accumulator.append(tmp, bytes_read);

        std::vector<Entity> new_entities;
        int entity_count = 0;
        size_t newline_pos;

        while ((newline_pos = line_accumulator.find('\n')) != std::string::npos) {
            std::string line = line_accumulator.substr(0, newline_pos);
            line_accumulator.erase(0, newline_pos + 1);
            if (line.empty()) continue;

            // noexcept parse — never throws regardless of input
            json entities_json = json::parse(line, nullptr, false);
            if (entities_json.is_discarded() || !entities_json.is_array()) {
                LOGI("Entity JSON parse failed or not array — skipping batch");
                continue;
            }

            for (const auto& entity_json : entities_json) {
                if (!entity_json.is_object()) continue;
                if (!entity_json.contains("bones") || !entity_json.contains("is_on_screen")) continue;

                Entity entity;
                entity.bones       = entity_json["bones"].get<std::map<std::string, std::vector<float>>>();
                entity.is_on_screen = entity_json.value("is_on_screen", false);
                entity.is_bot      = entity_json.value("is_bot",       false);
                entity.is_knocked  = entity_json.value("is_knocked",   false);
                entity.is_visible  = entity_json.value("is_visible",   false);
                entity.is_health   = entity_json.value("is_health",    0.0f);
                entity.max_health  = entity_json.value("max_health",   0.0f);
                entity.is_armor    = entity_json.value("is_armor",     0.0f);
                entity.max_armor   = entity_json.value("max_armor",    0.0f);
                entity.team_id     = entity_json.value("team_id",      0);
                entity.entity_name = entity_json.value("entity_name",  std::string(""));

                if (entity.is_on_screen) {
                    new_entities.push_back(entity);
                    entity_count++;
                }
            }
        }

        // Safety valve: if a broken srcpy writes 512 KB without a newline,
        // clear the accumulator so we don't run out of memory
        if (line_accumulator.size() > 512 * 1024) {
            LOGI("Entity accumulator overflow — clearing");
            line_accumulator.clear();
        }

        {
            std::lock_guard<std::mutex> lock(entities_mutex);
            entities = new_entities;
        }

        if (!new_entities.empty()) {
            g_lastEntityTime    = (int64_t)time(nullptr);
            g_entityDataFlowing = true;
            g_scrpyNeedsRerun   = false;
        }
    }
    
    if (fd >= 0) {
        sc_close(fd);
        fd = -1;
    }
    
    LOGI("Entity reader thread stopped");
}



static void update_aim_target() {
    // Throttle: read at most once every 16 ms to avoid file I/O on every render frame
    static auto s_last_aim_read = std::chrono::steady_clock::time_point{};
    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - s_last_aim_read).count() < 16)
        return;
    s_last_aim_read = now;

    const char* AIM_PATH = "/data/user/0/com.dualspace.multispace.android/cache/aim_target";

    // Use direct syscall fd read — bypasses any libc hook on open/read/close
    int fd = sc_open(AIM_PATH, O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        aim_target_valid   = false;
        aim_target_visible = false;
        return;
    }

    char buf[512];
    ssize_t n = sc_read(fd, buf, sizeof(buf) - 1);
    sc_close(fd);

    if (n <= 0) {
        aim_target_valid   = false;
        aim_target_visible = false;
        return;
    }
    buf[n] = '\0';

    // Find end of first line
    char* nl = (char*)memchr(buf, '\n', n);
    if (nl) *nl = '\0';

    // noexcept parse — safe for manually mapped libraries
    json j = json::parse(buf, nullptr, false);
    if (j.is_discarded() || !j.contains("x") || !j.contains("y") || !j.contains("valid")) {
        aim_target_valid   = false;
        aim_target_visible = false;
        return;
    }
    aim_target_screen  = ImVec2(j["x"], j["y"]);
    aim_target_valid   = j["valid"];
    aim_target_visible = j.value("visible", true);
}

static void start_entity_reader() {
    if (entity_thread_running.exchange(true)) {
        LOGI("Entity reader thread already running");
        return;
    }
    
    std::thread(entity_reader_thread_func).detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
}

static void stop_entity_reader() {
    entity_thread_running = false;
    LOGI("Stopping entity reader thread...");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
}

// Per-frame entity snapshot — populated once per frame via refresh_frame_entities()
// and consumed by all draw functions. Avoids multiple mutex lock + full vector copies
// per frame when more than one draw function needs the entity list.
static std::vector<Entity> g_frame_entities;

static void refresh_frame_entities() {
    std::lock_guard<std::mutex> lock(entities_mutex);
    // Reuse existing buffer capacity to avoid reallocation every frame
    g_frame_entities = entities;
}

static const std::vector<Entity>& get_frame_entities() {
    return g_frame_entities;
}

static std::vector<Entity> get_entities() {
    std::lock_guard<std::mutex> lock(entities_mutex);
    return entities;
}

