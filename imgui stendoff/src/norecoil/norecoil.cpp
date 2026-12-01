
// ================================================================================
// Скачано через бота @imguisource_bot
// Каналы проекта:
// -> ImGui Source: t.me/ImGui_Source_FIXNEY
// -> shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "norecoil.hpp"
#include <chrono>
#include <cmath>

namespace {
    bool  g_wasFiring = false;
    auto  g_fireStart = std::chrono::steady_clock::now();
    auto  g_lastTick  = std::chrono::steady_clock::now();
    float g_remX = 0.f;
    float g_remY = 0.f;

    void MoveMouseRelative(int dx, int dy) {
        if (dx == 0 && dy == 0) return;
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dx = dx;
        in.mi.dy = dy;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &in, sizeof(INPUT));
    }
}

namespace recoil {

    void Update(bool menuOpen, HWND rootTarget) {
        if (!cfg::recoil::enabled || menuOpen) {
            g_wasFiring = false;
            g_remX = g_remY = 0.f;
            return;
        }

        HWND fg = GetForegroundWindow();
        if (fg != rootTarget && GetAncestor(fg, GA_ROOT) != rootTarget) {
            g_wasFiring = false;
            return;
        }

        bool firing = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        auto now = std::chrono::steady_clock::now();

        if (!firing) {
            g_wasFiring = false;
            g_remX = g_remY = 0.f;
            return;
        }

        if (!g_wasFiring) {
            g_wasFiring = true;
            g_fireStart = now;
            g_lastTick = now;
            g_remX = g_remY = 0.f;
            return;
        }

        auto heldMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_fireStart).count();
        if (heldMs < cfg::recoil::start_delay_ms) return;

        auto sinceTick = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_lastTick).count();
        if (sinceTick < cfg::recoil::tick_ms) return;

        float moveX = cfg::recoil::pull_x + g_remX;
        float moveY = cfg::recoil::pull_y + g_remY;

        int ix = static_cast<int>(std::trunc(moveX));
        int iy = static_cast<int>(std::trunc(moveY));

        g_remX = moveX - static_cast<float>(ix);
        g_remY = moveY - static_cast<float>(iy);

        if (ix != 0 || iy != 0) {
            MoveMouseRelative(ix, iy);
        }
        g_lastTick = now;
    }

    void RenderMenuTab() {
        ImGui::Checkbox("Enable No Recoil (RCS)", &cfg::recoil::enabled);
        ImGui::Separator();

        ImGui::TextDisabled("Quick Presets:");
        if (ImGui::Button("AKR", ImVec2(75, 26))) {
            cfg::recoil::pull_y = 8.5f;
            cfg::recoil::pull_x = 0.0f;
            cfg::recoil::tick_ms = 16;
            cfg::recoil::start_delay_ms = 55;
        }
        ImGui::SameLine();
        if (ImGui::Button("M4 / M16", ImVec2(85, 26))) {
            cfg::recoil::pull_y = 5.5f;
            cfg::recoil::pull_x = 0.0f;
            cfg::recoil::tick_ms = 18;
            cfg::recoil::start_delay_ms = 60;
        }
        ImGui::SameLine();
        if (ImGui::Button("SMG / Soft", ImVec2(90, 26))) {
            cfg::recoil::pull_y = 3.5f;
            cfg::recoil::pull_x = 0.0f;
            cfg::recoil::tick_ms = 20;
            cfg::recoil::start_delay_ms = 70;
        }

        ImGui::Spacing();
        ImGui::SliderFloat("Vertical Pull (Y)", &cfg::recoil::pull_y, 0.5f, 25.0f, "%.1f px");
        ImGui::SliderFloat("Horizontal (X)", &cfg::recoil::pull_x, -10.0f, 10.0f, "%.1f px");
        ImGui::SliderInt("Tick Speed", &cfg::recoil::tick_ms, 8, 50, "%d ms");
        ImGui::SliderInt("1-Tap Delay", &cfg::recoil::start_delay_ms, 0, 200, "%d ms");
    }

}