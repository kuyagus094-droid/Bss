#pragma once

#include <iostream>
#include <map>
#include <string>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include "xorstr.hpp"
#include "json.hpp"
using json = nlohmann::json;

#include "includes.h"
#include "../AImGui/ImGui/imgui.h"


#define FIFO_PATH xorstr_("/data/user/0/com.dualspace.multispace.android/cache/sync")

static std::map<std::string, bool> sync_bool = {
    // Aimbot
    {xorstr_("bAIM"),                   false},
    {xorstr_("bAIM_IgnoreBots"),        false},
    {xorstr_("bAIM_CheckVisibility"),   false},
    {xorstr_("bAIM_IgnoreKnocked"),     false},
    {xorstr_("bAIM_SnapLine"),          false},
    {xorstr_("bAIM_DrawFov"),           false},
    {xorstr_("bAIM_NoTargetHideFov"),   false},
    {xorstr_("bAIM_DoSnap"),            false},

    // ESP
    {xorstr_("bESP"),                   false},
    {xorstr_("bESP_Line"),              false},
    {xorstr_("bESP_LineBots"),          false},
    {xorstr_("bESP_Skeleton"),          false},
    {xorstr_("bESP_Box"),               false},
    {xorstr_("bESP_Health"),            false},
    {xorstr_("bESP_Name"),              false},
    {xorstr_("bESP_Distance"),          false},
    {xorstr_("bESP_TeamID"),            false},
    {xorstr_("bESP_DangerCircle"),      false},
    {xorstr_("bWall"),                  true},

    // Bullet
    {xorstr_("bBulletTrack"),               false},
    {xorstr_("bBulletTrack_IgnoreKnocked"), false},
    {xorstr_("bBulletTrack_IgnoreBots"),    false},
    {xorstr_("bulletTrace"),                false},

    // Wallhack / Chams
    {xorstr_("bXray"),                  false},

    // Skin
    {xorstr_("bSkinHack"),              false},
    {xorstr_("bShowSkinEffect"),        false},
    {xorstr_("bSkinRandom"),            false},

    // Movement
    {xorstr_("bSpeed"),                 false},
    {xorstr_("bSlide"),                 false},

    // Weapon Hacks
    {xorstr_("bNoRecoil"),              false},
    {xorstr_("bNoRecoilAnim"),          false},
    {xorstr_("bNoSpread"),              false},
    {xorstr_("bSwitch"),                false},
    {xorstr_("bLessRecoil"),            true},
    {xorstr_("bFastFireRate"),          false},
    {xorstr_("bFastReload"),            false},
    {xorstr_("bFastADS"),               false},
    {xorstr_("bFastSwitch"),            false},
    {xorstr_("bFastRaise"),             false},
    {xorstr_("bInstantRechamber"),      false},
    {xorstr_("bNoPullDelay"),           false},
    {xorstr_("bNoTriggerDelay"),        false},
    {xorstr_("bFastBolt"),              false},
    {xorstr_("bFastSqueeze"),           false},

    // Magic Bullet
    {xorstr_("bMagic"),                 false}, 

    // Bypass / Misc
    {xorstr_("bBypassGameAndReport"),   true},
    {xorstr_("bBypassPlugin"),          true},
    {xorstr_("bUnlockFps"),             false},
    
};

static std::map<std::string, float> sync_float = {
    {xorstr_("fAIM_Fov"),             150.0f},
    {xorstr_("fAIM_SnapStrength"),      0.1f},
    {xorstr_("fAIM_HumanError"),        0.0f},
    {xorstr_("fAIM_SwipeArc"),          0.01f},
    {xorstr_("fAIM_Jitter"),            0.0001f},
    {xorstr_("fAIM_Delay"),             0.0f},
    {xorstr_("fAIM_DeltaX"),            0.0f},
    {xorstr_("fAIM_DeltaY"),            0.0f},
    {xorstr_("fAIM_FovOffsetY"),        1.0f},
    {xorstr_("fESP_LineThickness"),     2.0f},
    {xorstr_("fESP_Delay"),             0.0f},
    {xorstr_("fBulletTrack_Probability"), 70.0f},
    {xorstr_("fSpeed"),                 1.0f},
    {xorstr_("fHeight"),                0.0f},
    {xorstr_("fWidth"),                 0.0f},
};

static std::map<std::string, int> sync_int = {
    {xorstr_("iAIM_TargetBone"),    1},
    {xorstr_("iAIM_Trigger"),       0},
    {xorstr_("iESP_Point"),         2},
    {xorstr_("iBulletTrack_TargetBone"), 0},
};

static std::map<std::string, ImVec4> sync_colors = {
    {xorstr_("cESP_Line"),            ImVec4(0.0f, 1.0f, 0.0f, 1.0f)},
    {xorstr_("cESP_LineHidden"),      ImVec4(1.0f, 0.0f, 0.0f, 1.0f)},
    {xorstr_("cESP_LineBots"),        ImVec4(1.0f, 1.0f, 1.0f, 1.0f)},
    {xorstr_("cESP_LineBotsHidden"),  ImVec4(1.0f, 0.0f, 0.0f, 1.0f)},
    {xorstr_("cESP_Skeleton"),        ImVec4(0.0f, 1.0f, 0.5f, 1.0f)},
    {xorstr_("cESP_SkeletonHidden"),  ImVec4(1.0f, 0.3f, 0.0f, 1.0f)},
};

static const char* targetBone[]    = { "Head", "Upper Chest", "L Hand", "R Hand", "L Foot", "R Foot", "Pelvis", "Neck", "Lower Chest" };
static const char* aimbotTrigger[] = { "Aim+Shoot", "Aim", "Shoot", "Always" };
static const char* espPoint[]      = { "Bottom", "Center", "Top" };

// Persistent write fd — avoids repeated open/close on every sync call.
// Re-opened automatically if the fd becomes invalid (EPIPE / ENXIO).
static int  s_sync_fifo_fd        = -1;
static bool s_sync_fifo_created   = false;

static void sync_with_py() {
    json j = json::object();

    for (const auto& pair : sync_bool)  j[pair.first] = pair.second;
    for (const auto& pair : sync_float) j[pair.first] = pair.second;
    for (const auto& pair : sync_int)   j[pair.first] = pair.second;

    std::string serialized = j.dump();
    serialized += '\n';

    // Ensure FIFO exists (create once)
    if (!s_sync_fifo_created) {
        struct stat st{};
        if (stat(FIFO_PATH, &st) == 0) {
            if (!S_ISFIFO(st.st_mode)) unlink(FIFO_PATH);
        }
        mkfifo(FIFO_PATH, 0666);
        s_sync_fifo_created = true;
    }

    // Open persistent write fd if not open
    if (s_sync_fifo_fd < 0) {
        s_sync_fifo_fd = open(FIFO_PATH, O_WRONLY | O_NONBLOCK);
        if (s_sync_fifo_fd < 0) return;
    }

    // Write; if broken re-open next call
    ssize_t written = write(s_sync_fifo_fd, serialized.c_str(), serialized.size());
    if (written < 0 && (errno == EPIPE || errno == ENXIO || errno == EBADF)) {
        close(s_sync_fifo_fd);
        s_sync_fifo_fd = -1;
    }
}
