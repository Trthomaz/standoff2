
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../../ImGui/imgui.h"

namespace cfg::hud {
    inline bool watermark = true;
    inline bool keybinds = true;
}

namespace hud {
    void Render(float fps, int enemyCount, bool bridgeConnected, bool espEnabled);
    void RenderMenuOptions();
}