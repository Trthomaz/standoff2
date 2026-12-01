
// ================================================================================
// Uploaded to @imguisource_bot
// Sub: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Sub: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "aimbot.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace {
    struct Vec3 { float x, y, z; };
    struct Vec4 { float x, y, z, w; };

    float g_lastView[16]{};
    bool  g_hasLastView = false;
    float g_remX = 0.f;
    float g_remY = 0.f;
    auto  g_lastMoveTime = std::chrono::steady_clock::now();

    Vec4 MatrixMultiply(const float* a, const Vec4& v) {
        return {
            a[0] * v.x + a[4] * v.y + a[8] * v.z + a[12] * v.w,
            a[1] * v.x + a[5] * v.y + a[9] * v.z + a[13] * v.w,
            a[2] * v.x + a[6] * v.y + a[10] * v.z + a[14] * v.w,
            a[3] * v.x + a[7] * v.y + a[11] * v.z + a[15] * v.w
        };
    }

    bool WorldToScreen(const Vec3& pos, const float* view, const float* proj, int screenW, int screenH, ImVec2& out) {
        if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z)) return false;

        Vec4 camera = MatrixMultiply(view, { pos.x, pos.y, pos.z, 1.f });
        Vec4 clip = MatrixMultiply(proj, camera);
        if (-camera.z <= 0.1f || !std::isfinite(clip.w) || std::fabs(clip.w) <= 0.0001f) {
            return false;
        }

        float nx = clip.x / clip.w;
        float ny = clip.y / clip.w;
        if (!std::isfinite(nx) || !std::isfinite(ny)) return false;

        float sw = static_cast<float>(screenW);
        float sh = static_cast<float>(screenH);

        out.x = (nx + 1.f) * 0.5f * sw;
        out.y = (1.f - ny) * 0.5f * sh;
        return out.x >= 0.f && out.x <= sw && out.y >= 0.f && out.y <= sh;
    }

    int GetAimVirtualKey() {
        switch (cfg::aim::key_idx) {
        case 0: return VK_RBUTTON;
        case 1: return VK_LBUTTON;
        case 2: return VK_SHIFT;
        case 3: return VK_MENU;
        case 4: return VK_XBUTTON1;
        case 5: return VK_XBUTTON2;
        default: return VK_RBUTTON;
        }
    }

    float GetAimBoneHeight() {
        switch (cfg::aim::bone) {
        case 0: return 1.36f; // Head (бывшая точка Neck)
        case 1: return 1.10f; // Neck (бывшая точка Chest)
        default: return 1.36f;
        }
    }

    void MoveMouseRelative(int dx, int dy) {
        if (dx == 0 && dy == 0) return;
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dx = dx;
        in.mi.dy = dy;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &in, sizeof(INPUT));
    }

    ImU32 ToCol32(const ImVec4& v) {
        return IM_COL32((int)(v.x * 255), (int)(v.y * 255), (int)(v.z * 255), (int)(v.w * 255));
    }
}

namespace aimbot {

    void RenderFov(int screenW, int screenH) {
        if (!cfg::aim::enabled || !cfg::aim::draw_fov) return;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        dl->AddCircle(ImVec2(screenW * 0.5f, screenH * 0.5f), cfg::aim::fov, ToCol32(cfg::aim::fov_col), 64, 1.2f);
    }

    void Update(const EspFramePacket& pkt, int screenW, int screenH, bool menuOpen, HWND rootTarget) {
        if (!cfg::aim::enabled || menuOpen || screenW <= 0 || screenH <= 0) {
            g_remX = g_remY = 0.f;
            return;
        }
        if (pkt.magic != 0x4B4F4348 || pkt.count == 0) return;

        float centerX = screenW * 0.5f;
        float centerY = screenH * 0.5f;

        bool hasTarget = false;
        float bestDist2D = cfg::aim::fov;
        ImVec2 bestAimPos{};

        uint32_t count = std::min<uint32_t>(pkt.count, 16);
        float boneH = GetAimBoneHeight();

        for (uint32_t i = 0; i < count; ++i) {
            const NetEnemy& e = pkt.enemies[i];
            if (e.hp <= 0 || e.dist < 1.0f || e.dist > cfg::aim::max_distance) continue;

            ImVec2 aimScreen;
            if (WorldToScreen({ e.x, e.y + boneH, e.z }, pkt.view, pkt.proj, screenW, screenH, aimScreen)) {
                float dx = aimScreen.x - centerX;
                float dy = aimScreen.y - centerY;
                float d2d = std::sqrt(dx * dx + dy * dy);
                if (d2d < bestDist2D) {
                    bestDist2D = d2d;
                    bestAimPos = aimScreen;
                    hasTarget = true;
                }
            }
        }

        if (!hasTarget) {
            g_remX = g_remY = 0.f;
            return;
        }

        if (cfg::aim::draw_target) {
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            dl->AddCircleFilled(bestAimPos, 3.5f, IM_COL32(255, 60, 80, 230));
        }

        HWND fg = GetForegroundWindow();
        if (fg != rootTarget && GetAncestor(fg, GA_ROOT) != rootTarget) return;

        if ((GetAsyncKeyState(GetAimVirtualKey()) & 0x8000) == 0) {
            g_remX = g_remY = 0.f;
            return;
        }

        auto now = std::chrono::steady_clock::now();
        auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_lastMoveTime).count();
        bool sameView = g_hasLastView && (std::memcmp(g_lastView, pkt.view, sizeof(g_lastView)) == 0);
        if (sameView && elapsedMs < 35) return;

        float dx = bestAimPos.x - centerX;
        float dy = bestAimPos.y - centerY;

        if (std::fabs(dx) <= cfg::aim::deadzone && std::fabs(dy) <= cfg::aim::deadzone) {
            g_remX = g_remY = 0.f;
            return;
        }

        float moveX = std::clamp(dx * cfg::aim::speed_x, -cfg::aim::max_step, cfg::aim::max_step) + g_remX;
        float moveY = std::clamp(dy * cfg::aim::speed_y, -cfg::aim::max_step, cfg::aim::max_step) + g_remY;

        int ix = static_cast<int>(std::trunc(moveX));
        int iy = static_cast<int>(std::trunc(moveY));

        g_remX = moveX - static_cast<float>(ix);
        g_remY = moveY - static_cast<float>(iy);

        if (ix != 0 || iy != 0) {
            MoveMouseRelative(ix, iy);
            std::memcpy(g_lastView, pkt.view, sizeof(g_lastView));
            g_hasLastView = true;
            g_lastMoveTime = now;
        }
    }

    void RenderMenuTab() {
        ImGui::Checkbox("Enable Aimbot", &cfg::aim::enabled);
        ImGui::Separator();
        ImGui::Checkbox("Draw FOV Circle", &cfg::aim::draw_fov);
        ImGui::Checkbox("Draw Target Dot", &cfg::aim::draw_target);

        const char* keys[] = { "Right Mouse (RMB)", "Left Mouse (LMB)", "Shift", "Alt", "Mouse 4", "Mouse 5" };
        ImGui::Combo("Aim Key", &cfg::aim::key_idx, keys, 6);

        const char* bones[] = { "Head", "Neck" };
        if (cfg::aim::bone < 0 || cfg::aim::bone > 1) cfg::aim::bone = 0;
        ImGui::Combo("Target Bone", &cfg::aim::bone, bones, 2);

        ImGui::SliderFloat("FOV Radius", &cfg::aim::fov, 20.f, 400.f, "%.0f px");
        ImGui::SliderFloat("Speed X", &cfg::aim::speed_x, 0.05f, 1.0f, "%.2f");
        ImGui::SliderFloat("Speed Y", &cfg::aim::speed_y, 0.05f, 1.0f, "%.2f");
        ImGui::SliderFloat("Max Step", &cfg::aim::max_step, 4.f, 40.f, "%.0f px");
        ImGui::SliderFloat("Deadzone", &cfg::aim::deadzone, 0.5f, 8.f, "%.1f px");
        ImGui::SliderFloat("Aim Distance", &cfg::aim::max_distance, 20.f, 250.f, "%.0f m");
    }

}