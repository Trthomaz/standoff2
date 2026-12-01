
// ================================================================================
// +------------------------------------------------+
// | TG Bot: @imguisource_bot                       |
// | ImGui Source: @ImGui_Source_FIXNEY                        |
// | shit src 🧨: @il2cpp_src                        |
// +------------------------------------------------+
// ================================================================================

#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include "../../ImGui/imgui.h"

#pragma pack(push, 1)
struct NetEnemy {
    float   x, y, z;
    int32_t hp;
    float   dist;
    char    name[32];
};

struct EspFramePacket {
    uint32_t magic;        // 0x4B4F4348 ('KOCH')
    uint32_t count;
    float    view[16];
    float    proj[16];
    NetEnemy enemies[16];
};
#pragma pack(pop)

namespace cfg::aim {
    inline bool   enabled = false;
    inline bool   draw_fov = true;
    inline bool   draw_target = true;
    inline int    key_idx = 0;       // 0=RMB, 1=LMB, 2=Shift, 3=Alt, 4=M4, 5=M5
    inline int    bone = 0;       // 0=Head, 1=Neck
    inline float  fov = 120.f;
    inline float  speed_x = 0.35f;
    inline float  speed_y = 0.35f;
    inline float  max_step = 20.f;
    inline float  deadzone = 3.5f;
    inline float  max_distance = 150.f;
    inline ImVec4 fov_col = ImVec4(75 / 255.f, 155 / 255.f, 255 / 255.f, 0.75f);
}

namespace aimbot {
    void RenderFov(int screenW, int screenH);
    void Update(const EspFramePacket& pkt, int screenW, int screenH, bool menuOpen, HWND rootTarget);
    void RenderMenuTab();
}