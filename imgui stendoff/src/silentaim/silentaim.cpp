
// ================================================================================
// Сурс взят из бота @imguisource_bot
// Подпишись на ImGui Source: t.me/ImGui_Source_FIXNEY
// Подпишись на shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "silentaim.hpp"
#include <algorithm>
#include <cmath>

namespace {
    struct Vec3 { float x, y, z; };
    struct Vec4 { float x, y, z, w; };

    enum class FlickStage {
        Idle,
        WaitShoot,
        WaitReturn
    };

    FlickStage g_stage = FlickStage::Idle;
    ULONGLONG  g_stageTime = 0;
    ULONGLONG  g_lastShot = 0;
    LONG       g_savedDx = 0;
    LONG       g_savedDy = 0;

    Vec4 MatMul(const float* a, const Vec4& v) {
        return {
            a[0] * v.x + a[4] * v.y + a[8] * v.z + a[12] * v.w,
            a[1] * v.x + a[5] * v.y + a[9] * v.z + a[13] * v.w,
            a[2] * v.x + a[6] * v.y + a[10] * v.z + a[14] * v.w,
            a[3] * v.x + a[7] * v.y + a[11] * v.z + a[15] * v.w
        };
    }

    bool W2S(const Vec3& pos, const float* view, const float* proj, int w, int h, ImVec2& out) {
        Vec4 cam = MatMul(view, { pos.x, pos.y, pos.z, 1.f });
        Vec4 clip = MatMul(proj, cam);
        if (-cam.z <= 0.05f || !std::isfinite(clip.w) || std::fabs(clip.w) <= 0.0001f)
            return false;

        float nx = clip.x / clip.w;
        float ny = clip.y / clip.w;
        out.x = (nx + 1.f) * 0.5f * static_cast<float>(w);
        out.y = (1.f - ny) * 0.5f * static_cast<float>(h);
        return out.x >= 0.f && out.x <= static_cast<float>(w) &&
               out.y >= 0.f && out.y <= static_cast<float>(h);
    }

    int GetSilentVK() {
        switch (cfg::silent::key_idx) {
        case 0: return VK_RBUTTON;
        case 1: return VK_LBUTTON;
        case 2: return VK_SHIFT;
        case 3: return VK_MENU;
        case 4: return VK_XBUTTON1;
        case 5: return VK_XBUTTON2;
        default: return VK_XBUTTON1;
        }
    }

    float GetBoneHeight() {
        switch (cfg::silent::bone) {
        case 0: return 1.56f; // Head
        case 1: return 1.38f; // Neck
        case 2: return 1.12f; // Chest
        default: return 1.56f;
        }
    }

    void SendMouseMove(LONG dx, LONG dy) {
        if (dx == 0 && dy == 0) return;
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dx = dx;
        in.mi.dy = dy;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &in, sizeof(INPUT));
    }

    void SendLeftClick() {
        INPUT in[2]{};
        in[0].type = INPUT_MOUSE;
        in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        in[1].type = INPUT_MOUSE;
        in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(2, in, sizeof(INPUT));
    }
}

namespace silentaim {

    void RenderFov(int screenW, int screenH) {
        if (!cfg::silent::enabled || !cfg::silent::draw_fov || screenW <= 0 || screenH <= 0) return;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        if (!dl) return;

        ImU32 col = IM_COL32(
            static_cast<int>(cfg::silent::fov_col.x * 255),
            static_cast<int>(cfg::silent::fov_col.y * 255),
            static_cast<int>(cfg::silent::fov_col.z * 255),
            static_cast<int>(cfg::silent::fov_col.w * 255)
        );
        dl->AddCircle(ImVec2(screenW * 0.5f, screenH * 0.5f), cfg::silent::fov, col, 64, 1.2f);
    }

    void Update(const EspFramePacket& pkt, int screenW, int screenH, bool menuOpen, HWND rootTarget) {
        if (!cfg::silent::enabled || menuOpen || !rootTarget || GetForegroundWindow() != rootTarget) {
            g_stage = FlickStage::Idle;
            return;
        }

        ULONGLONG now = GetTickCount64();

        // Шаг 2: ждём кадр BS5 после флика и стреляем
        if (g_stage == FlickStage::WaitShoot) {
            if (now - g_stageTime >= static_cast<ULONGLONG>(cfg::silent::flick_delay_ms)) {
                if (cfg::silent::auto_shoot) {
                    SendLeftClick();
                }
                if (cfg::silent::return_back) {
                    g_stage = FlickStage::WaitReturn;
                    g_stageTime = now;
                } else {
                    g_stage = FlickStage::Idle;
                    g_lastShot = now;
                }
            }
            return;
        }

        // Шаг 3: возвращаем камеру обратно
        if (g_stage == FlickStage::WaitReturn) {
            if (now - g_stageTime >= static_cast<ULONGLONG>(cfg::silent::flick_delay_ms)) {
                SendMouseMove(-g_savedDx, -g_savedDy);
                g_stage = FlickStage::Idle;
                g_lastShot = now;
            }
            return;
        }

        // Шаг 1: ждём нажатие бинда и ищем ближайшую цель в FOV
        if ((GetAsyncKeyState(GetSilentVK()) & 0x8000) == 0) return;
        if (now - g_lastShot < static_cast<ULONGLONG>(cfg::silent::cooldown_ms)) return;

        float cx = screenW * 0.5f;
        float cy = screenH * 0.5f;
        float bestDist = cfg::silent::fov;
        ImVec2 bestPos{};
        bool found = false;

        float boneY = GetBoneHeight();
        uint32_t count = std::min<uint32_t>(pkt.count, 16);

        for (uint32_t i = 0; i < count; ++i) {
            const NetEnemy& e = pkt.enemies[i];
            if (e.hp <= 0 || e.dist < 0.5f || e.dist > cfg::silent::max_distance) continue;

            ImVec2 sp;
            if (!W2S({ e.x, e.y + boneY, e.z }, pkt.view, pkt.proj, screenW, screenH, sp)) continue;

            float d = std::hypot(sp.x - cx, sp.y - cy);
            if (d < bestDist) {
                bestDist = d;
                bestPos = sp;
                found = true;
            }
        }

        if (!found) return;

        g_savedDx = static_cast<LONG>(std::round((bestPos.x - cx) * cfg::silent::sens_scale));
        g_savedDy = static_cast<LONG>(std::round((bestPos.y - cy) * cfg::silent::sens_scale));

        SendMouseMove(g_savedDx, g_savedDy);
        g_stage = FlickStage::WaitShoot;
        g_stageTime = now;
    }

    void RenderMenuTab() {
        ImGui::Checkbox("Enable Silent Aim", &cfg::silent::enabled);
        ImGui::Separator();
        ImGui::Checkbox("Draw Silent FOV", &cfg::silent::draw_fov);
        ImGui::Checkbox("Auto Shoot", &cfg::silent::auto_shoot);
        ImGui::Checkbox("Return Crosshair", &cfg::silent::return_back);

        const char* keys[] = { "RMB", "LMB", "SHIFT", "ALT", "Mouse 4", "Mouse 5" };
        ImGui::Combo("Silent Key", &cfg::silent::key_idx, keys, 6);

        const char* bones[] = { "Head", "Neck", "Chest" };
        ImGui::Combo("Target Bone", &cfg::silent::bone, bones, 3);

        ImGui::SliderFloat("Silent FOV", &cfg::silent::fov, 20.f, 350.f, "%.0f px");
        ImGui::SliderFloat("Sens Scale", &cfg::silent::sens_scale, 0.2f, 3.0f, "%.2f");
        ImGui::SliderInt("Flick Delay", &cfg::silent::flick_delay_ms, 5, 40, "%d ms");
        ImGui::SliderInt("Cooldown", &cfg::silent::cooldown_ms, 60, 500, "%d ms");
        ImGui::SliderFloat("Max Distance", &cfg::silent::max_distance, 20.f, 250.f, "%.0f m");
    }

}