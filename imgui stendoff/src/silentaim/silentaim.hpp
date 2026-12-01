
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once

#include "../aimbot/aimbot.hpp"

namespace cfg::silent {
    inline bool enabled = false;
    inline bool draw_fov = true;
    inline bool auto_shoot = true;    // автоматически кликать ЛКМ после флика
    inline bool return_back = true;   // возвращать прицел обратно после выстрела
    inline float fov = 130.f;
    inline float sens_scale = 1.0f;   // множитель под сенсу в BlueStacks 5
    inline float max_distance = 150.f;
    inline int bone = 0;              // 0 = Head, 1 = Neck, 2 = Chest
    inline int key_idx = 4;           // 0=RMB, 1=LMB, 2=SHIFT, 3=ALT, 4=M4, 5=M5
    inline int flick_delay_ms = 12;   // пауза между фликом и выстрелом (чтобы BS5 успел довернуть)
    inline int cooldown_ms = 160;     // задержка между срабатываниями
    inline ImVec4 fov_col = ImVec4(75 / 255.f, 155 / 255.f, 255 / 255.f, 0.70f);
}

namespace silentaim {
    void RenderFov(int screenW, int screenH);
    void Update(const EspFramePacket& pkt, int screenW, int screenH, bool menuOpen, HWND rootTarget);
    void RenderMenuTab();
}