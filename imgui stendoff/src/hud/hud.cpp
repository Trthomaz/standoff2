
// ================================================================================
// Telegram bot: t.me/imguisource_bot
// Telegram channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Telegram channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "hud.hpp"
#include "../aimbot/aimbot.hpp"
#include "../norecoil/norecoil.hpp"
#include <cstdio>
#include <string>
#include <vector>

namespace {
    const char* GetAimKeyName() {
        switch (cfg::aim::key_idx) {
        case 0: return "RMB";
        case 1: return "LMB";
        case 2: return "SHIFT";
        case 3: return "ALT";
        case 4: return "M4";
        case 5: return "M5";
        default: return "HOLD";
        }
    }

    int GetAimVK() {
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
}

namespace hud {

    void Render(float fps, int enemyCount, bool bridgeConnected, bool espEnabled) {
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        if (!dl) return;

        const ImU32 bgCol = IM_COL32(14, 18, 26, 225);
        const ImU32 borderCol = IM_COL32(45, 75, 125, 175);
        const ImU32 accentCol = IM_COL32(75, 155, 255, 255);
        const ImU32 textCol = IM_COL32(240, 244, 252, 255);
        const ImU32 dimCol = IM_COL32(145, 160, 185, 255);
        const ImU32 activeCol = IM_COL32(110, 235, 145, 255);

        // --- Watermark (без верхней полосы) ---
        if (cfg::hud::watermark) {
            char buf[128];
            if (bridgeConnected) {
                snprintf(buf, sizeof(buf), "kochDLC  |  %.0f FPS  |  Enemies: %d", fps, enemyCount);
            }
            else {
                snprintf(buf, sizeof(buf), "kochDLC  |  %.0f FPS  |  WAITING", fps);
            }

            ImVec2 ts = ImGui::CalcTextSize(buf);
            ImVec2 pos(14.f, 14.f);
            ImVec2 size(ts.x + 22.f, ts.y + 14.f);

            dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), bgCol, 6.f);
            dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), borderCol, 6.f, 0, 1.f);
            dl->AddText(ImVec2(pos.x + 11.f, pos.y + 7.f), textCol, buf);
        }

        // --- Keybinds (без верхней полосы) ---
        if (cfg::hud::keybinds) {
            struct BindRow {
                std::string name;
                std::string state;
                bool activeNow;
            };
            std::vector<BindRow> rows;

            if (espEnabled) {
                rows.push_back({ "ESP", "[ON]", true });
            }
            if (cfg::aim::enabled) {
                bool held = (GetAsyncKeyState(GetAimVK()) & 0x8000) != 0;
                std::string st = std::string("[") + GetAimKeyName() + "]";
                rows.push_back({ "Aimbot", st, held });
            }
            if (cfg::recoil::enabled) {
                bool held = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
                rows.push_back({ "No Recoil", "[ON]", held });
            }

            if (!rows.empty()) {
                float boxW = 168.f;
                float headerH = 26.f;
                float rowH = 20.f;
                float boxH = headerH + 6.f + rows.size() * rowH + 6.f;

                ImVec2 pos(14.f, cfg::hud::watermark ? 58.f : 14.f);

                dl->AddRectFilled(pos, ImVec2(pos.x + boxW, pos.y + boxH), bgCol, 6.f);
                dl->AddRect(pos, ImVec2(pos.x + boxW, pos.y + boxH), borderCol, 6.f, 0, 1.f);

                const char* title = "kochDLC";
                ImVec2 titleSz = ImGui::CalcTextSize(title);
                dl->AddText(ImVec2(pos.x + (boxW - titleSz.x) * 0.5f, pos.y + 6.f), accentCol, title);
                dl->AddLine(ImVec2(pos.x + 8.f, pos.y + headerH), ImVec2(pos.x + boxW - 8.f, pos.y + headerH), borderCol, 1.f);

                float y = pos.y + headerH + 6.f;
                for (const auto& r : rows) {
                    dl->AddText(ImVec2(pos.x + 10.f, y), textCol, r.name.c_str());
                    ImVec2 stSz = ImGui::CalcTextSize(r.state.c_str());
                    dl->AddText(ImVec2(pos.x + boxW - stSz.x - 10.f, y), r.activeNow ? activeCol : dimCol, r.state.c_str());
                    y += rowH;
                }
            }
        }
    }

    void RenderMenuOptions() {
        ImGui::Separator();
        ImGui::Checkbox("Watermark HUD", &cfg::hud::watermark);
        ImGui::Checkbox("Keybinds List", &cfg::hud::keybinds);
    }

}   