
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../../ImGui/imgui.h"

namespace cfg::recoil {
    inline bool enabled = false;
    inline float pull_y = 6.0f;       // сила тяги вниз за тик (под сенсу BS5)
    inline float pull_x = 0.0f;       // коррекция влево/вправо (- влево, + вправо)
    inline int tick_ms = 18;          // интервал сдвига в мс
    inline int start_delay_ms = 60;   // задержка перед стартом (чтобы не мешало 1-тапам)
}

namespace recoil {
    void Update(bool menuOpen, HWND rootTarget);
    void RenderMenuTab();
}