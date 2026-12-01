
// ================================================================================
// Uploaded to @imguisource_bot
// Sub: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Sub: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <dwmapi.h>
#include <d3d11.h>
#include <objbase.h>
#include <wincodec.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "ImGui/imgui.h"
#include "ImGui/imgui_impl_win32.h"
#include "ImGui/imgui_impl_dx11.h"
#include "src/aimbot/aimbot.hpp"
#include "src/norecoil/norecoil.hpp"
#include "src/silentaim/silentaim.hpp"
#include "bridge_bin.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// --- Пакет команды для Memory Aim (уходит в koch_bridge) ---
#pragma pack(push, 1)
struct AimCmdPacket {
    uint32_t magic;       // 0x4D454D41 ('MEMA')
    uint8_t  active;
    uint8_t  bone;
    float    fov;
    float    smooth;
    float    max_dist;
};
#pragma pack(pop)

// --- Настройки ESP ---
namespace cfg::esp {
    inline bool enabled = true;
    inline bool box = true;
    inline bool skeleton = true;
    inline bool name = true;
    inline bool health = true;
    inline bool distance = true;
    inline bool snaplines = false;
    inline bool arrows = true;
    inline bool floating_damage = true;
    inline int box_type = 1; // 0 = Full, 1 = Corner
    inline float box_rounding = 2.f;
    inline float box_thickness = 1.4f;
    inline float skeleton_thickness = 1.4f;
    inline float max_distance = 150.f;
    inline float arrow_radius = 120.f;
    inline float arrow_size = 13.f;
    inline ImVec4 box_col = ImVec4(75 / 255.f, 155 / 255.f, 255 / 255.f, 1.f);
    inline ImVec4 skeleton_col = ImVec4(1.f, 1.f, 1.f, 0.95f);
    inline ImVec4 name_col = ImVec4(1.f, 1.f, 1.f, 1.f);
    inline ImVec4 health_col = ImVec4(110 / 255.f, 235 / 255.f, 145 / 255.f, 1.f);
    inline ImVec4 distance_col = ImVec4(185 / 255.f, 215 / 255.f, 255 / 255.f, 1.f);
    inline ImVec4 snapline_col = ImVec4(75 / 255.f, 155 / 255.f, 255 / 255.f, 0.7f);
    inline ImVec4 arrow_col = ImVec4(1.f, 0.32f, 0.32f, 0.92f);
    inline ImVec4 damage_col = ImVec4(1.f, 0.28f, 0.28f, 1.f);
}

// --- Настройки Memory Aim ---
namespace cfg::memaim {
    inline bool enabled = false;
    inline bool draw_fov = true;
    inline int key_idx = 0;        // 0=RMB, 1=LMB, 2=SHIFT, 3=ALT, 4=M4, 5=Always
    inline int bone = 0;           // 0=Head, 1=Chest, 2=Legs
    inline float fov = 8.0f;       // градусы
    inline float smooth = 4.0f;    // 1.0 = мгновенно
    inline float max_dist = 150.f;
    inline ImVec4 fov_col = ImVec4(75 / 255.f, 155 / 255.f, 255 / 255.f, 0.75f);
}

// --- Настройки HUD и эффектов ---
namespace cfg::hud {
    inline bool watermark = true;
    inline bool arraylist = true;
    inline bool crosshair = false;
    inline bool menu_particles = true;
    inline float crosshair_size = 6.f;
    inline float crosshair_gap = 3.f;
    inline ImVec4 accent_col = ImVec4(0.24f, 0.56f, 1.00f, 1.00f);
}

// --- Глобальные переменные ---
static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
static ID3D11ShaderResourceView* g_logoSRV = nullptr;
static ImFont* g_uiFont = nullptr;
static ImFont* g_espFont = nullptr;
static ImFont* g_titleFont = nullptr;

static bool   g_menuOpen = true;
static bool   g_menuCentered = false;
static float  g_menuAnim = 1.f;
static float  g_menuAlpha = 1.f;
static ImVec2 g_menuRestPos(0.f, 0.f);
static int    g_activeTab = 0;        // 0 = Combat, 1 = Visuals, 2 = Settings
static int    g_combatSubTab = 0;     // 0 = Memory Aim, 1 = Aimbot, 2 = Silent, 3 = No Recoil
static int    g_visualsSubTab = 0;    // 0 = ESP, 1 = HUD
static int    g_settingsSubTab = 0;   // 0 = Colors, 1 = General
static int    g_width = 800;
static int    g_height = 600;

static std::mutex        g_pktMutex;
static EspFramePacket    g_latestPkt{};
static AimCmdPacket      g_aimCmd{ 0x4D454D41, 0, 0, 8.f, 4.f, 150.f };
static std::atomic<bool> g_bridgeConnected{ false };
static std::atomic<bool> g_running{ true };
static HANDLE            g_adbProc = nullptr;

static int GetMemAimVK() {
    switch (cfg::memaim::key_idx) {
    case 0: return VK_RBUTTON;
    case 1: return VK_LBUTTON;
    case 2: return VK_SHIFT;
    case 3: return VK_MENU;
    case 4: return VK_XBUTTON1;
    default: return 0; // Always
    }
}

// --- Загрузка фотки из папки src\fotki через Windows WIC ---
static bool LoadLogoTextureFromFile(ID3D11Device* device, const wchar_t* path, ID3D11ShaderResourceView** outSRV) {
    if (!device || !path || !outSRV) return false;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;
    bool ok = false;

    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) &&
        SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {

        UINT w = 0, h = 0;
        converter->GetSize(&w, &h);
        if (w > 0 && h > 0) {
            std::vector<uint8_t> pixels(w * h * 4);
            if (SUCCEEDED(converter->CopyPixels(nullptr, w * 4, static_cast<UINT>(pixels.size()), pixels.data()))) {
                D3D11_TEXTURE2D_DESC desc{};
                desc.Width = w;
                desc.Height = h;
                desc.MipLevels = 1;
                desc.ArraySize = 1;
                desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                desc.SampleDesc.Count = 1;
                desc.Usage = D3D11_USAGE_DEFAULT;
                desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

                D3D11_SUBRESOURCE_DATA sub{};
                sub.pSysMem = pixels.data();
                sub.SysMemPitch = w * 4;

                ID3D11Texture2D* tex = nullptr;
                if (SUCCEEDED(device->CreateTexture2D(&desc, &sub, &tex))) {
                    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
                    srvDesc.Format = desc.Format;
                    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                    srvDesc.Texture2D.MipLevels = 1;
                    ok = SUCCEEDED(device->CreateShaderResourceView(tex, &srvDesc, outSRV));
                    tex->Release();
                }
            }
        }
    }

    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (factory) factory->Release();
    return ok;
}

static void InitLogoTexture() {
    const wchar_t* exactPaths[] = {
        L"C:\\Users\\User\\Desktop\\source\\imgui stendoff\\imgui stendoff\\src\\fotki\\kochDLC.jpg",
        L"C:\\Users\\User\\Desktop\\source\\imgui stendoff\\imgui stendoff\\src\\fotki\\kochDLC.png",
        L"src\\fotki\\kochDLC.jpg",
        L"src\\fotki\\kochDLC.png"
    };
    for (const wchar_t* p : exactPaths) {
        if (LoadLogoTextureFromFile(g_pd3dDevice, p, &g_logoSRV)) return;
    }

    const wchar_t* folders[] = {
        L"C:\\Users\\User\\Desktop\\source\\imgui stendoff\\imgui stendoff\\src\\fotki\\",
        L"src\\fotki\\"
    };
    const wchar_t* masks[] = { L"*.png", L"*.jpg", L"*.jpeg" };
    for (const wchar_t* folder : folders) {
        for (const wchar_t* mask : masks) {
            std::wstring search = std::wstring(folder) + mask;
            WIN32_FIND_DATAW fd{};
            HANDLE hFind = FindFirstFileW(search.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                std::wstring fullPath = std::wstring(folder) + fd.cFileName;
                FindClose(hFind);
                if (LoadLogoTextureFromFile(g_pd3dDevice, fullPath.c_str(), &g_logoSRV)) return;
            }
        }
    }
}

// --- Утилиты цвета и кастомные виджеты ---
static ImU32 ToCol32(const ImVec4& v, float alphaMul = 1.f) {
    return IM_COL32(
        (int)(std::clamp(v.x, 0.f, 1.f) * 255.f),
        (int)(std::clamp(v.y, 0.f, 1.f) * 255.f),
        (int)(std::clamp(v.z, 0.f, 1.f) * 255.f),
        (int)(std::clamp(v.w * alphaMul, 0.f, 1.f) * 255.f)
    );
}

static ImVec4 LerpVec4(const ImVec4& a, const ImVec4& b, float t) {
    return ImVec4(
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t,
        a.w + (b.w - a.w) * t
    );
}

static float EaseOutCubic(float x) {
    x = std::clamp(x, 0.f, 1.f);
    float inv = 1.f - x;
    return 1.f - inv * inv * inv;
}

static bool KochToggle(const char* label, bool* v) {
    ImGui::PushID(label);
    ImGuiID id = ImGui::GetID("##toggle");
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    float height = 21.f;
    float width = 38.f;
    float radius = height * 0.5f;
    float availW = ImGui::GetContentRegionAvail().x;

    ImGui::InvisibleButton("##toggle", ImVec2(availW, height + 6.f));
    bool clicked = ImGui::IsItemClicked();
    if (clicked) *v = !(*v);
    bool hovered = ImGui::IsItemHovered();

    static std::unordered_map<ImGuiID, float> s_anim;
    float& t = s_anim[id];
    float target = *v ? 1.f : 0.f;
    t += (target - t) * std::clamp(ImGui::GetIO().DeltaTime * 14.f, 0.f, 1.f);
    if (std::fabs(target - t) < 0.005f) t = target;

    ImVec2 textPos(p.x, p.y + (height + 6.f - ImGui::GetTextLineHeight()) * 0.5f);
    ImVec4 textCol = LerpVec4(ImVec4(0.60f, 0.67f, 0.78f, 1.f), ImVec4(0.96f, 0.98f, 1.f, 1.f), t);
    dl->AddText(textPos, ToCol32(textCol, g_menuAlpha), label);

    float sx = p.x + availW - width - 2.f;
    float sy = p.y + 3.f;

    ImVec4 offBg = hovered ? ImVec4(0.18f, 0.23f, 0.33f, 1.f) : ImVec4(0.12f, 0.16f, 0.23f, 1.f);
    ImVec4 onBg = cfg::hud::accent_col;
    onBg.w = hovered ? 1.0f : 0.90f;
    ImVec4 bgCol = LerpVec4(offBg, onBg, t);

    dl->AddRectFilled(ImVec2(sx, sy), ImVec2(sx + width, sy + height), ToCol32(bgCol, g_menuAlpha), radius);
    float knobX = sx + radius + t * (width - height);
    dl->AddCircleFilled(ImVec2(knobX, sy + radius), radius - 3.f, IM_COL32(246, 250, 255, (int)(255 * g_menuAlpha)));

    ImGui::PopID();
    return clicked;
}

static void KochSectionTitle(const char* title) {
    ImGui::TextColored(cfg::hud::accent_col, "%s", title);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddRectFilledMultiColor(
        ImVec2(p.x, p.y + 1.f),
        ImVec2(p.x + w, p.y + 2.5f),
        ToCol32(cfg::hud::accent_col, 0.65f * g_menuAlpha),
        ToCol32(cfg::hud::accent_col, 0.0f),
        ToCol32(cfg::hud::accent_col, 0.0f),
        ToCol32(cfg::hud::accent_col, 0.65f * g_menuAlpha)
    );
    ImGui::Dummy(ImVec2(0, 8));
}

static void KochSubTabs(const char** labels, int count, int& current) {
    for (int i = 0; i < count; ++i) {
        if (i > 0) ImGui::SameLine(0.f, 8.f);
        bool active = (current == i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushStyleColor(ImGuiCol_Button, active ? ImVec4(cfg::hud::accent_col.x, cfg::hud::accent_col.y, cfg::hud::accent_col.z, 0.24f) : ImVec4(0.09f, 0.12f, 0.18f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(cfg::hud::accent_col.x, cfg::hud::accent_col.y, cfg::hud::accent_col.z, 0.18f));
        ImGui::PushStyleColor(ImGuiCol_Text, active ? ImVec4(1.f, 1.f, 1.f, 1.f) : ImVec4(0.62f, 0.70f, 0.82f, 1.f));
        if (ImGui::Button(labels[i], ImVec2(115.f, 32.f))) current = i;
        ImGui::PopStyleColor(3);
        if (active) {
            ImGui::GetWindowDrawList()->AddRectFilled(
                ImVec2(p.x + 10.f, p.y + 30.f),
                ImVec2(p.x + 105.f, p.y + 32.5f),
                ToCol32(cfg::hud::accent_col, g_menuAlpha), 1.5f
            );
        }
    }
    ImGui::Spacing();
}

// --- Анимированные частицы на фоне меню ---
struct MenuParticle {
    float x, y, vx, vy, r;
};

static void RenderMenuParticles(const ImVec2& wPos, const ImVec2& wSize, float dt) {
    if (!cfg::hud::menu_particles) return;

    static std::vector<MenuParticle> parts;
    if (parts.empty()) {
        uint32_t seed = 13370;
        auto rnd = [&]() {
            seed = seed * 1664525u + 1013904223u;
            return (seed & 0xFFFF) / 65535.f;
            };
        for (int i = 0; i < 32; ++i) {
            parts.push_back({
                rnd() * 920.f,
                rnd() * 620.f,
                (rnd() - 0.5f) * 28.f,
                (rnd() - 0.5f) * 28.f,
                1.4f + rnd() * 1.4f
                });
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(wPos, ImVec2(wPos.x + wSize.x, wPos.y + wSize.y), true);

    for (auto& pt : parts) {
        pt.x += pt.vx * dt;
        pt.y += pt.vy * dt;
        if (pt.x < 0.f) { pt.x = 0.f; pt.vx = -pt.vx; }
        if (pt.y < 0.f) { pt.y = 0.f; pt.vy = -pt.vy; }
        if (pt.x > wSize.x) { pt.x = wSize.x; pt.vx = -pt.vx; }
        if (pt.y > wSize.y) { pt.y = wSize.y; pt.vy = -pt.vy; }
    }

    for (size_t i = 0; i < parts.size(); ++i) {
        ImVec2 a(wPos.x + parts[i].x, wPos.y + parts[i].y);
        for (size_t j = i + 1; j < parts.size(); ++j) {
            ImVec2 b(wPos.x + parts[j].x, wPos.y + parts[j].y);
            float dx = a.x - b.x, dy = a.y - b.y;
            float d2 = dx * dx + dy * dy;
            if (d2 < 115.f * 115.f) {
                float alpha = (1.f - std::sqrt(d2) / 115.f) * 0.22f * g_menuAlpha;
                dl->AddLine(a, b, ToCol32(cfg::hud::accent_col, alpha), 1.f);
            }
        }
        dl->AddCircleFilled(a, parts[i].r, ToCol32(cfg::hud::accent_col, 0.35f * g_menuAlpha));
    }

    dl->PopClipRect();
}

// --- Стиль меню kochDLC ---
static void ApplyKochStyle() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(16, 16);
    s.FramePadding = ImVec2(10, 7);
    s.ItemSpacing = ImVec2(10, 9);
    s.ItemInnerSpacing = ImVec2(8, 6);
    s.WindowRounding = 13.f;
    s.ChildRounding = 10.f;
    s.FrameRounding = 6.f;
    s.PopupRounding = 8.f;
    s.GrabRounding = 6.f;
    s.ScrollbarRounding = 6.f;
    s.WindowBorderSize = 1.f;
    s.ChildBorderSize = 1.f;
    s.FrameBorderSize = 0.f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = ImVec4(0.94f, 0.96f, 0.99f, 1.00f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.48f, 0.55f, 0.68f, 1.00f);
    c[ImGuiCol_WindowBg] = ImVec4(0.05f, 0.07f, 0.10f, 0.95f);
    c[ImGuiCol_ChildBg] = ImVec4(0.07f, 0.10f, 0.15f, 0.88f);
    c[ImGuiCol_PopupBg] = ImVec4(0.06f, 0.09f, 0.13f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(0.18f, 0.34f, 0.58f, 0.55f);
    c[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.14f, 0.21f, 1.00f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.14f, 0.21f, 0.32f, 1.00f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.18f, 0.28f, 0.44f, 1.00f);
    c[ImGuiCol_CheckMark] = ImVec4(0.28f, 0.60f, 1.00f, 1.00f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.28f, 0.60f, 1.00f, 1.00f);
    c[ImGuiCol_SliderGrabActive] = ImVec4(0.45f, 0.72f, 1.00f, 1.00f);
    c[ImGuiCol_Button] = ImVec4(0.11f, 0.16f, 0.24f, 1.00f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.16f, 0.24f, 0.38f, 1.00f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.24f, 0.56f, 1.00f, 0.90f);
    c[ImGuiCol_Header] = ImVec4(0.24f, 0.56f, 1.00f, 0.30f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.24f, 0.56f, 1.00f, 0.50f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.24f, 0.56f, 1.00f, 0.70f);
    c[ImGuiCol_Separator] = ImVec4(0.16f, 0.25f, 0.40f, 0.60f);
}

// --- Математика WorldToScreen ---
struct Vec3 { float x, y, z; };
struct Vec4 { float x, y, z, w; };

static Vec4 matrix_multiply(const float* a, const Vec4& v) {
    return {
        a[0] * v.x + a[4] * v.y + a[8] * v.z + a[12] * v.w,
        a[1] * v.x + a[5] * v.y + a[9] * v.z + a[13] * v.w,
        a[2] * v.x + a[6] * v.y + a[10] * v.z + a[14] * v.w,
        a[3] * v.x + a[7] * v.y + a[11] * v.z + a[15] * v.w
    };
}

static bool world_to_screen(const Vec3& pos, const float* view, const float* proj, ImVec2& out) {
    Vec4 camera = matrix_multiply(view, { pos.x, pos.y, pos.z, 1.f });
    Vec4 clip = matrix_multiply(proj, camera);
    if (-camera.z <= 0.05f || !std::isfinite(clip.w) || std::fabs(clip.w) <= 0.0001f) {
        out = ImVec2(-10000.f, -10000.f);
        return false;
    }
    float nx = clip.x / clip.w;
    float ny = clip.y / clip.w;
    float sw = static_cast<float>(g_width);
    float sh = static_cast<float>(g_height);

    out.x = (nx + 1.f) * 0.5f * sw;
    out.y = (1.f - ny) * 0.5f * sh;
    return out.x > -sw && out.x < sw * 2.f && out.y > -sh && out.y < sh * 2.f;
}

static void draw_text_outlined(ImDrawList* dl, ImFont* font, float size, const ImVec2& pos, ImU32 color, const char* text) {
    if (!font || !dl) return;
    int a = (color >> IM_COL32_A_SHIFT) & 0xFF;
    dl->AddText(font, size, ImVec2(pos.x + 1.f, pos.y + 1.f), IM_COL32(0, 0, 0, (int)(a * 0.85f)), text);
    dl->AddText(font, size, pos, color, text);
}

// --- Всплывающий урон (Floating Damage) ---
struct FloatingDmg {
    Vec3  worldPos;
    int   dmg;
    float timer;
    float maxTime;
    float offsetX;
};

static std::vector<FloatingDmg>             g_floatingDmgs;
static std::unordered_map<std::string, int> g_prevEnemyHp;

static void UpdateAndRenderFloatingDamage(ImDrawList* dl, const float* view, const float* proj, float dt) {
    if (!cfg::esp::floating_damage || !g_espFont) {
        g_floatingDmgs.clear();
        return;
    }

    for (auto it = g_floatingDmgs.begin(); it != g_floatingDmgs.end(); ) {
        it->timer -= dt;
        if (it->timer <= 0.f) {
            it = g_floatingDmgs.erase(it);
            continue;
        }

        it->worldPos.y += 0.65f * dt;

        ImVec2 scr;
        if (world_to_screen(it->worldPos, view, proj, scr)) {
            float alpha = std::clamp(it->timer / it->maxTime, 0.f, 1.f);
            float popScale = 1.f + (1.f - alpha) * 0.15f;
            float fontSz = 15.f * popScale;

            char txt[16];
            snprintf(txt, sizeof(txt), "-%d", it->dmg);
            ImVec2 ts = g_espFont->CalcTextSizeA(fontSz, FLT_MAX, 0.f, txt);
            ImVec2 pos(roundf(scr.x + it->offsetX - ts.x * 0.5f), roundf(scr.y - ts.y * 0.5f));
            draw_text_outlined(dl, g_espFont, fontSz, pos, ToCol32(cfg::esp::damage_col, alpha), txt);
        }
        ++it;
    }
}

// --- Отрисовка скелета ---
static void dskeleton_impl(ImDrawList* dl, const ImVec2& boxMin, const ImVec2& boxMax, ImU32 col, float th, float alphaMul = 1.f) {
    float cx = (boxMin.x + boxMax.x) * 0.5f;
    float w = boxMax.x - boxMin.x;
    float h = boxMax.y - boxMin.y;
    if (h < 12.f || w < 4.f) return;

    ImU32 outline = IM_COL32(0, 0, 0, (int)(180 * alphaMul));
    auto bone = [&](const ImVec2& a, const ImVec2& b) {
        dl->AddLine(a, b, outline, th + 1.4f);
        dl->AddLine(a, b, col, th);
        };

    float headR = std::clamp(h * 0.075f, 2.f, 16.f);
    ImVec2 head(cx, boxMin.y + headR + h * 0.02f);
    ImVec2 neck(cx, boxMin.y + h * 0.19f);
    ImVec2 pelvis(cx, boxMin.y + h * 0.54f);

    ImVec2 lShoulder(cx - w * 0.36f, boxMin.y + h * 0.22f);
    ImVec2 rShoulder(cx + w * 0.36f, boxMin.y + h * 0.22f);
    ImVec2 lElbow(cx - w * 0.44f, boxMin.y + h * 0.37f);
    ImVec2 rElbow(cx + w * 0.44f, boxMin.y + h * 0.37f);
    ImVec2 lHand(cx - w * 0.36f, boxMin.y + h * 0.50f);
    ImVec2 rHand(cx + w * 0.36f, boxMin.y + h * 0.50f);

    ImVec2 lHip(cx - w * 0.18f, pelvis.y);
    ImVec2 rHip(cx + w * 0.18f, pelvis.y);
    ImVec2 lKnee(cx - w * 0.22f, boxMin.y + h * 0.76f);
    ImVec2 rKnee(cx + w * 0.22f, boxMin.y + h * 0.76f);
    ImVec2 lFoot(cx - w * 0.20f, boxMax.y);
    ImVec2 rFoot(cx + w * 0.20f, boxMax.y);

    dl->AddCircle(head, headR, outline, 16, th + 1.4f);
    dl->AddCircle(head, headR, col, 16, th);

    bone(ImVec2(head.x, head.y + headR), neck);
    bone(neck, pelvis);
    bone(lShoulder, rShoulder);

    bone(lShoulder, lElbow); bone(lElbow, lHand);
    bone(rShoulder, rElbow); bone(rElbow, rHand);

    bone(lHip, rHip);
    bone(lHip, lKnee); bone(lKnee, lFoot);
    bone(rHip, rKnee); bone(rKnee, rFoot);
}

// --- Live ESP Preview внутри меню ---
static void RenderEspPreview() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 sz = ImGui::GetContentRegionAvail();
    if (sz.x < 60.f || sz.y < 100.f) return;

    float cx = p.x + sz.x * 0.5f;
    float cy = p.y + sz.y * 0.48f;
    float boxH = std::min(sz.y * 0.62f, 230.f);
    float boxW = boxH * 0.48f;

    ImVec2 bMin(cx - boxW * 0.5f, cy - boxH * 0.5f);
    ImVec2 bMax(cx + boxW * 0.5f, cy + boxH * 0.5f);

    ImU32 silCol = IM_COL32(55, 72, 102, (int)(170 * g_menuAlpha));
    float headR = boxW * 0.17f;
    dl->AddCircleFilled(ImVec2(cx, bMin.y + headR + 6.f), headR, silCol);
    dl->AddRectFilled(
        ImVec2(cx - boxW * 0.24f, bMin.y + headR * 2.f + 10.f),
        ImVec2(cx + boxW * 0.24f, cy + boxH * 0.10f),
        silCol, 6.f
    );
    dl->AddRectFilled(
        ImVec2(cx - boxW * 0.22f, cy + boxH * 0.12f),
        ImVec2(cx - boxW * 0.04f, bMax.y - 6.f),
        silCol, 4.f
    );
    dl->AddRectFilled(
        ImVec2(cx + boxW * 0.04f, cy + boxH * 0.12f),
        ImVec2(cx + boxW * 0.22f, bMax.y - 6.f),
        silCol, 4.f
    );

    if (!cfg::esp::enabled) {
        if (g_espFont) {
            const char* offTxt = "ESP DISABLED";
            ImVec2 ts = g_espFont->CalcTextSizeA(13.f, FLT_MAX, 0.f, offTxt);
            dl->AddText(g_espFont, 13.f, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), IM_COL32(180, 195, 220, (int)(180 * g_menuAlpha)), offTxt);
        }
        return;
    }

    if (cfg::esp::snaplines) {
        dl->AddLine(ImVec2(cx, p.y + sz.y - 6.f), ImVec2(cx, bMax.y), ToCol32(cfg::esp::snapline_col, g_menuAlpha), 1.2f);
    }

    if (cfg::esp::box) {
        ImU32 col = ToCol32(cfg::esp::box_col, g_menuAlpha);
        float th = cfg::esp::box_thickness;
        if (cfg::esp::box_type == 0) {
            dl->AddRect(ImVec2(bMin.x - 1.f, bMin.y - 1.f), ImVec2(bMax.x + 1.f, bMax.y + 1.f), IM_COL32(0, 0, 0, (int)(180 * g_menuAlpha)), cfg::esp::box_rounding, 0, th + 1.f);
            dl->AddRect(bMin, bMax, col, cfg::esp::box_rounding, 0, th);
        }
        else {
            float csz = std::min(boxW, boxH) * 0.25f;
            auto corner = [&](float x, float y, float dx, float dy) {
                dl->AddLine(ImVec2(x, y), ImVec2(x + dx * csz, y), IM_COL32(0, 0, 0, (int)(180 * g_menuAlpha)), th + 1.5f);
                dl->AddLine(ImVec2(x, y), ImVec2(x, y + dy * csz), IM_COL32(0, 0, 0, (int)(180 * g_menuAlpha)), th + 1.5f);
                dl->AddLine(ImVec2(x, y), ImVec2(x + dx * csz, y), col, th);
                dl->AddLine(ImVec2(x, y), ImVec2(x, y + dy * csz), col, th);
                };
            corner(bMin.x, bMin.y, 1, 1); corner(bMax.x, bMin.y, -1, 1);
            corner(bMin.x, bMax.y, 1, -1); corner(bMax.x, bMax.y, -1, -1);
        }
    }

    if (cfg::esp::skeleton) {
        dskeleton_impl(dl, bMin, bMax, ToCol32(cfg::esp::skeleton_col, g_menuAlpha), cfg::esp::skeleton_thickness, g_menuAlpha);
    }

    if (cfg::esp::health) {
        float pct = 0.84f;
        float bx = bMin.x - 7.f;
        float fh = boxH * pct;
        dl->AddRectFilled(ImVec2(bx - 1.f, bMin.y - 1.f), ImVec2(bx + 4.f, bMax.y + 1.f), IM_COL32(0, 0, 0, (int)(200 * g_menuAlpha)));
        dl->AddRectFilled(ImVec2(bx, bMax.y - fh), ImVec2(bx + 3.f, bMax.y), ToCol32(cfg::esp::health_col, g_menuAlpha));
        if (g_espFont) {
            dl->AddText(g_espFont, 11.f, ImVec2(bx - 18.f, bMax.y - fh - 5.f), IM_COL32(255, 255, 255, (int)(240 * g_menuAlpha)), "84");
        }
    }

    if (cfg::esp::floating_damage && g_espFont) {
        const char* dmgTxt = "-27";
        ImVec2 ts = g_espFont->CalcTextSizeA(14.f, FLT_MAX, 0.f, dmgTxt);
        draw_text_outlined(dl, g_espFont, 14.f, ImVec2(cx - ts.x * 0.5f, bMin.y - 20.f), ToCol32(cfg::esp::damage_col, g_menuAlpha), dmgTxt);
    }

    if (cfg::esp::name && g_espFont) {
        const char* nm = "Enemy";
        ImVec2 ts = g_espFont->CalcTextSizeA(13.f, FLT_MAX, 0.f, nm);
        dl->AddText(g_espFont, 13.f, ImVec2(cx - ts.x * 0.5f, bMax.y + 5.f), ToCol32(cfg::esp::name_col, g_menuAlpha), nm);
    }

    if (cfg::esp::distance && g_espFont) {
        dl->AddText(g_espFont, 12.f, ImVec2(bMax.x + 6.f, bMin.y), ToCol32(cfg::esp::distance_col, g_menuAlpha), "24m");
    }
}

// --- Отрисовка HUD (ватермарка с фоткой рядом с kochDLC, ArrayList, Crosshair) ---
static void RenderKochHUD(float fps) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (!dl || !g_espFont || g_width <= 0 || g_height <= 0) return;

    ImU32 accent = ToCol32(cfg::hud::accent_col);
    ImU32 accentGlow = IM_COL32(
        std::min(255, (int)(cfg::hud::accent_col.x * 255.f) + 60),
        std::min(255, (int)(cfg::hud::accent_col.y * 255.f) + 70),
        255, 255
    );
    ImU32 bgCol = IM_COL32(12, 16, 24, 218);
    ImU32 border = ToCol32(cfg::hud::accent_col, 0.45f);

    if (cfg::hud::watermark) {
        bool conn = g_bridgeConnected.load();
        uint32_t pCnt = 0;
        {
            std::lock_guard<std::mutex> lock(g_pktMutex);
            pCnt = g_latestPkt.count;
        }
        char wm[128];
        snprintf(wm, sizeof(wm), "kochDLC  |  Standoff 2  |  %d FPS  |  %s (P:%u)",
            (int)fps, conn ? "CONNECTED" : "WAITING", pCnt);

        ImVec2 ts = g_espFont->CalcTextSizeA(14.f, FLT_MAX, 0.f, wm);
        float padX = 12.f, padY = 7.f;
        float iconSz = g_logoSRV ? 20.f : 0.f;
        float iconGap = g_logoSRV ? 8.f : 0.f;

        ImVec2 pMin(14.f, 14.f);
        ImVec2 pMax(pMin.x + padX + iconSz + iconGap + ts.x + 18.f + padX, pMin.y + std::max(ts.y, iconSz) + padY * 2.f);
        float midY = (pMin.y + pMax.y) * 0.5f;

        dl->AddRectFilled(pMin, pMax, bgCol, 7.f);
        dl->AddRect(pMin, pMax, border, 7.f, 0, 1.f);
        dl->AddRectFilledMultiColor(
            ImVec2(pMin.x + 6.f, pMin.y),
            ImVec2(pMax.x - 6.f, pMin.y + 2.5f),
            accent, accentGlow, accentGlow, accent
        );

        float curX = pMin.x + padX;
        if (g_logoSRV) {
            ImVec2 iMin(curX, midY - iconSz * 0.5f);
            ImVec2 iMax(curX + iconSz, midY + iconSz * 0.5f);
            dl->AddImageRounded((ImTextureID)g_logoSRV, iMin, iMax, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), 5.f);
            curX += iconSz + iconGap;
        }

        draw_text_outlined(dl, g_espFont, 14.f, ImVec2(curX, midY - ts.y * 0.5f), IM_COL32(238, 244, 255, 255), wm);

        ImU32 dotCol = conn ? IM_COL32(85, 235, 135, 255) : IM_COL32(245, 165, 65, 255);
        dl->AddCircleFilled(ImVec2(pMax.x - padX - 4.f, midY), 3.5f, dotCol);
    }

    if (cfg::hud::arraylist) {
        std::vector<std::string> mods;
        if (cfg::esp::enabled) {
            mods.push_back("ESP");
            if (cfg::esp::box) mods.push_back(cfg::esp::box_type == 1 ? "Corner Box" : "Full Box");
            if (cfg::esp::skeleton) mods.push_back("Skeleton");
            if (cfg::esp::health) mods.push_back("Health Bar");
            if (cfg::esp::snaplines) mods.push_back("Snaplines");
            if (cfg::esp::arrows) mods.push_back("Arrows");
            if (cfg::esp::floating_damage) mods.push_back("Damage");
        }
        if (cfg::memaim::enabled) mods.push_back("Memory Aim");
        if (cfg::hud::crosshair) mods.push_back("Crosshair");

        std::sort(mods.begin(), mods.end(), [&](const std::string& a, const std::string& b) {
            return g_espFont->CalcTextSizeA(13.5f, FLT_MAX, 0.f, a.c_str()).x >
                g_espFont->CalcTextSizeA(13.5f, FLT_MAX, 0.f, b.c_str()).x;
            });

        float y = 14.f;
        for (const auto& m : mods) {
            ImVec2 ts = g_espFont->CalcTextSizeA(13.5f, FLT_MAX, 0.f, m.c_str());
            float w = ts.x + 18.f;
            float h = ts.y + 8.f;
            float x = (float)g_width - 14.f - w;

            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), bgCol, 4.f);
            dl->AddRectFilled(ImVec2(x + w - 3.f, y + 2.f), ImVec2(x + w, y + h - 2.f), accent, 1.5f);
            draw_text_outlined(dl, g_espFont, 13.5f, ImVec2(x + 8.f, y + 4.f), IM_COL32(235, 243, 255, 255), m.c_str());
            y += h + 3.f;
        }
    }

    if (cfg::hud::crosshair) {
        float cx = g_width * 0.5f;
        float cy = g_height * 0.5f;
        float sz = cfg::hud::crosshair_size;
        float gap = cfg::hud::crosshair_gap;

        auto line = [&](float x1, float y1, float x2, float y2) {
            dl->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), IM_COL32(0, 0, 0, 200), 3.f);
            dl->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), accent, 1.5f);
            };
        line(cx - gap - sz, cy, cx - gap, cy);
        line(cx + gap, cy, cx + gap + sz, cy);
        line(cx, cy - gap - sz, cx, cy - gap);
        line(cx, cy + gap, cx, cy + gap + sz);
    }
}

static void dbox(const ImVec2& t, const ImVec2& b) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float x1 = t.x, y1 = t.y, x2 = b.x, y2 = b.y;
    float r = cfg::esp::box_rounding;
    float th = cfg::esp::box_thickness;
    ImU32 col = ToCol32(cfg::esp::box_col);

    if (cfg::esp::box_type == 0) {
        dl->AddRect(ImVec2(x1 - 1.f, y1 - 1.f), ImVec2(x2 + 1.f, y2 + 1.f), IM_COL32(0, 0, 0, 180), r, 0, th + 1.f);
        dl->AddRect(ImVec2(x1, y1), ImVec2(x2, y2), col, r, 0, th);
    }
    else {
        float sz = std::min(x2 - x1, y2 - y1) * 0.25f;
        auto corner = [&](float cx, float cy, float dx, float dy) {
            dl->AddLine(ImVec2(cx, cy), ImVec2(cx + dx * sz, cy), IM_COL32(0, 0, 0, 180), th + 1.5f);
            dl->AddLine(ImVec2(cx, cy), ImVec2(cx, cy + dy * sz), IM_COL32(0, 0, 0, 180), th + 1.5f);
            dl->AddLine(ImVec2(cx, cy), ImVec2(cx + dx * sz, cy), col, th);
            dl->AddLine(ImVec2(cx, cy), ImVec2(cx, cy + dy * sz), col, th);
            };
        corner(x1, y1, 1, 1); corner(x2, y1, -1, 1);
        corner(x1, y2, 1, -1); corner(x2, y2, -1, -1);
    }
}

static void dhp(int hp, const ImVec2& t, const ImVec2& b) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    hp = std::clamp(hp, 0, 100);
    float pct = hp / 100.f;
    float bx = roundf(t.x - 6.f), bw = 3.f, bh = roundf(b.y - t.y);
    float fh = bh * pct;
    float fill_top = roundf(b.y - fh);

    dl->AddRectFilled(ImVec2(bx - 1.f, t.y - 1.f), ImVec2(bx + bw + 1.f, b.y + 1.f), IM_COL32(0, 0, 0, 200));
    ImU32 c1 = ToCol32(cfg::esp::health_col);
    ImU32 c2 = IM_COL32((int)(cfg::esp::health_col.x * 160), (int)(cfg::esp::health_col.y * 160), (int)(cfg::esp::health_col.z * 160), 255);
    if (fh > 1.f) dl->AddRectFilledMultiColor(ImVec2(bx, fill_top), ImVec2(bx + bw, b.y), c1, c1, c2, c2);

    if (hp < 100 && g_espFont && bh > 22.f) {
        char txt[8]; snprintf(txt, sizeof(txt), "%d", hp);
        ImVec2 ts = g_espFont->CalcTextSizeA(11.f, FLT_MAX, 0.f, txt);
        float ty = std::clamp(roundf(fill_top - ts.y * 0.5f), t.y, b.y - ts.y);
        draw_text_outlined(dl, g_espFont, 11.f, ImVec2(roundf(bx - ts.x - 3.f), ty), IM_COL32(255, 255, 255, 255), txt);
    }
}

// --- Стрелка к врагу вне поля зрения + дистанция в метрах ---
static void DrawOffscreenArrow(ImDrawList* dl, float angle, float radius, float size, ImU32 col, float dist) {
    float cx = g_width * 0.5f;
    float cy = g_height * 0.5f;

    float cosA = std::cos(angle);
    float sinA = std::sin(angle);

    ImVec2 tip(cx + cosA * (radius + size), cy + sinA * (radius + size));
    ImVec2 base(cx + cosA * radius, cy + sinA * radius);
    float px = -sinA * (size * 0.58f);
    float py = cosA * (size * 0.58f);

    ImVec2 left(base.x + px, base.y + py);
    ImVec2 right(base.x - px, base.y - py);

    dl->AddTriangle(tip, left, right, IM_COL32(0, 0, 0, 210), 2.5f);
    dl->AddTriangleFilled(tip, left, right, col);

    if (g_espFont && dist > 0.f) {
        char txt[16];
        snprintf(txt, sizeof(txt), "%dm", (int)std::round(dist));
        float fontSz = 12.f;
        ImVec2 ts = g_espFont->CalcTextSizeA(fontSz, FLT_MAX, 0.f, txt);
        float textRadius = radius + size + 13.f;
        ImVec2 textPos(cx + cosA * textRadius - ts.x * 0.5f, cy + sinA * textRadius - ts.y * 0.5f);
        draw_text_outlined(dl, g_espFont, fontSz, textPos, ToCol32(cfg::esp::distance_col), txt);
    }
}

static void RenderStandoffESPAndAim(HWND rootTarget, float dt) {
    aimbot::RenderFov(g_width, g_height);
    silentaim::RenderFov(g_width, g_height);
    recoil::Update(g_menuOpen, rootTarget);

    // Обновляем пакет команды для Memory Aim
    bool memActive = false;
    if (cfg::memaim::enabled && !g_menuOpen && rootTarget && GetForegroundWindow() == rootTarget) {
        int vk = GetMemAimVK();
        memActive = (vk == 0) || ((GetAsyncKeyState(vk) & 0x8000) != 0);
    }
    {
        std::lock_guard<std::mutex> lock(g_pktMutex);
        g_aimCmd.magic = 0x4D454D41;
        g_aimCmd.active = memActive ? 1 : 0;
        g_aimCmd.bone = static_cast<uint8_t>(cfg::memaim::bone);
        g_aimCmd.fov = cfg::memaim::fov;
        g_aimCmd.smooth = cfg::memaim::smooth;
        g_aimCmd.max_dist = cfg::memaim::max_dist;
    }

    // Круг FOV для Memory Aim
    if (cfg::memaim::enabled && cfg::memaim::draw_fov && g_width > 0 && g_height > 0) {
        constexpr float kDegToRad = 0.0174532925f;
        float r = (std::tan(cfg::memaim::fov * kDegToRad) / std::tan(30.f * kDegToRad)) * (g_height * 0.5f);
        r = std::clamp(r, 6.f, g_height * 0.6f);
        ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(g_width * 0.5f, g_height * 0.5f), r, ToCol32(cfg::memaim::fov_col), 64, 1.2f);
    }

    if (!g_bridgeConnected.load()) {
        g_prevEnemyHp.clear();
        g_floatingDmgs.clear();
        return;
    }

    EspFramePacket pkt{};
    {
        std::lock_guard<std::mutex> lock(g_pktMutex);
        pkt = g_latestPkt;
    }
    if (pkt.magic != 0x4B4F4348 || pkt.count == 0) {
        g_prevEnemyHp.clear();
        return;
    }

    aimbot::Update(pkt, g_width, g_height, g_menuOpen, rootTarget);
    silentaim::Update(pkt, g_width, g_height, g_menuOpen, rootTarget);

    if (!cfg::esp::enabled) return;

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float centerX = g_width * 0.5f;
    uint32_t count = std::min<uint32_t>(pkt.count, 16);

    static uint32_t dmgRng = 4219u;

    for (uint32_t i = 0; i < count; ++i) {
        const NetEnemy& e = pkt.enemies[i];

        // Отслеживаем падение HP для Floating Damage
        std::string key = (e.name[0] != '\0') ? std::string(e.name) : ("slot_" + std::to_string(i));
        auto prevIt = g_prevEnemyHp.find(key);
        if (prevIt != g_prevEnemyHp.end()) {
            int prevHp = prevIt->second;
            int currHp = std::max(0, e.hp);
            if (prevHp > currHp && (prevHp - currHp) <= 100 && cfg::esp::floating_damage && e.dist <= cfg::esp::max_distance) {
                dmgRng = dmgRng * 1664525u + 1013904223u;
                float rndX = (((dmgRng & 0xFF) / 255.f) - 0.5f) * 26.f;
                g_floatingDmgs.push_back({
                    { e.x, e.y + 1.85f, e.z },
                    prevHp - currHp,
                    1.0f,
                    1.0f,
                    rndX
                    });
            }
            prevIt->second = currHp;
        }
        else {
            g_prevEnemyHp[key] = std::max(0, e.hp);
        }

        if (e.hp <= 0 || e.dist > cfg::esp::max_distance) continue;

        ImVec2 sHead, sFoot;
        bool headOk = world_to_screen({ e.x, e.y + 1.67f, e.z }, pkt.view, pkt.proj, sHead);
        bool footOk = world_to_screen({ e.x, e.y, e.z }, pkt.view, pkt.proj, sFoot);

        bool onScreen = headOk && footOk &&
            sHead.x >= 0.f && sHead.x <= (float)g_width &&
            sFoot.y >= 0.f && sHead.y <= (float)g_height;

        if (!onScreen) {
            if (cfg::esp::arrows) {
                Vec4 cam = matrix_multiply(pkt.view, { e.x, e.y + 1.0f, e.z, 1.f });
                float angle = std::atan2(cam.z, cam.x);
                DrawOffscreenArrow(dl, angle, cfg::esp::arrow_radius, cfg::esp::arrow_size, ToCol32(cfg::esp::arrow_col), e.dist);
            }
            continue;
        }

        float x1 = roundf(sHead.x), x2 = roundf(sFoot.x);
        float y1 = roundf(std::min(sHead.y, sFoot.y));
        float y2 = roundf(std::max(sHead.y, sFoot.y));
        float bh = std::fabs(y2 - y1);
        float bw = roundf(bh * 0.25f);
        float cx = roundf((x1 + x2) * 0.5f);

        ImVec2 boxMin(cx - bw, y1), boxMax(cx + bw, y2);
        float fontSz = std::clamp(360.f / (e.dist + 0.1f), 11.f, 16.f);

        if (cfg::esp::snaplines) {
            dl->AddLine(ImVec2(centerX, (float)g_height), ImVec2(cx, y2), ToCol32(cfg::esp::snapline_col), 1.0f);
        }
        if (cfg::esp::box) dbox(boxMin, boxMax);
        if (cfg::esp::skeleton) dskeleton_impl(dl, boxMin, boxMax, ToCol32(cfg::esp::skeleton_col), cfg::esp::skeleton_thickness);
        if (cfg::esp::health) dhp(e.hp, boxMin, boxMax);
        if (cfg::esp::name && g_espFont) {
            ImVec2 ts = g_espFont->CalcTextSizeA(fontSz, FLT_MAX, 0.f, e.name);
            draw_text_outlined(dl, g_espFont, fontSz, ImVec2(roundf(cx - ts.x * 0.5f), roundf(boxMax.y + 3.f)), ToCol32(cfg::esp::name_col), e.name);
        }
        if (cfg::esp::distance && g_espFont) {
            char txt[16]; snprintf(txt, sizeof(txt), "%dm", (int)e.dist);
            draw_text_outlined(dl, g_espFont, fontSz, ImVec2(roundf(boxMax.x + 5.f), roundf(boxMin.y)), ToCol32(cfg::esp::distance_col), txt);
        }
    }

    UpdateAndRenderFloatingDamage(dl, pkt.view, pkt.proj, dt);
}

// --- Запуск ADB команд без окна консоли ---
static void RunHiddenCmd(const std::string& cmd, bool wait) {
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::string mutableCmd = cmd;

    if (CreateProcessA(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        if (wait) {
            WaitForSingleObject(pi.hProcess, 4000);
            CloseHandle(pi.hProcess);
        }
        else {
            if (g_adbProc) {
                TerminateProcess(g_adbProc, 0);
                CloseHandle(g_adbProc);
            }
            g_adbProc = pi.hProcess;
        }
        CloseHandle(pi.hThread);
    }
}

static void StartBS5Bridge() {
    std::string adb = "\"C:\\Program Files\\BlueStacks_nxt\\HD-Adb.exe\"";
    if (GetFileAttributesA("C:\\Program Files\\BlueStacks_nxt\\HD-Adb.exe") == INVALID_FILE_ATTRIBUTES) {
        adb = "adb";
    }

    char tempPath[MAX_PATH]{};
    GetTempPathA(MAX_PATH, tempPath);
    std::string localBridge = std::string(tempPath) + "koch_bridge";
    {
        std::ofstream out(localBridge, std::ios::binary);
        out.write(reinterpret_cast<const char*>(kBridgeBin), sizeof(kBridgeBin));
    }

    RunHiddenCmd(adb + " connect 127.0.0.1:5555", true);
    RunHiddenCmd(adb + " -s 127.0.0.1:5555 forward tcp:13370 tcp:13370", true);
    RunHiddenCmd(adb + " -s 127.0.0.1:5555 push \"" + localBridge + "\" /data/local/tmp/koch_bridge", true);
    RunHiddenCmd(adb + " -s 127.0.0.1:5555 shell \"echo 'killall -9 koch_bridge 2>/dev/null; chmod 755 /data/local/tmp/koch_bridge; /data/local/tmp/koch_bridge' | su -s /system/bin/sh\"", false);

    DeleteFileA(localBridge.c_str());
}

// --- Поток приёма ESP и отправки Memory Aim ---
static bool recv_all(SOCKET s, void* buf, int len) {
    char* ptr = static_cast<char*>(buf);
    while (len > 0) {
        int r = recv(s, ptr, len, 0);
        if (r <= 0) return false;
        ptr += r;
        len -= r;
    }
    return true;
}

static void NetworkThread() {
    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);

    while (g_running.load()) {
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(13370);
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

        if (connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
            g_bridgeConnected = true;
            EspFramePacket pkt{};
            while (g_running.load() && recv_all(s, &pkt, sizeof(pkt))) {
                AimCmdPacket cmd{};
                {
                    std::lock_guard<std::mutex> lock(g_pktMutex);
                    if (pkt.magic == 0x4B4F4348) g_latestPkt = pkt;
                    cmd = g_aimCmd;
                }
                send(s, reinterpret_cast<const char*>(&cmd), sizeof(cmd), 0);
            }
            g_bridgeConnected = false;
        }
        closesocket(s);
        Sleep(500);
    }
    WSACleanup();
}

// --- DirectX 11 и окно ---
void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = g_width;
    sd.BufferDesc.Height = g_height;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    if (D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
        D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext) != S_OK)
        return false;
    CreateRenderTarget();
    InitLogoTexture();
    return true;
}

void CleanupDeviceD3D() {
    if (g_logoSRV) { g_logoSRV->Release(); g_logoSRV = nullptr; }
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

HWND FindHDPlayerWindow() {
    HWND mainHwnd = FindWindowA(nullptr, "BlueStacks App Player");
    if (!mainHwnd) return FindWindowA(nullptr, "HD-Player");
    HWND renderHwnd = FindWindowExA(mainHwnd, nullptr, nullptr, "HD-Player");
    if (!renderHwnd) renderHwnd = FindWindowExA(mainHwnd, nullptr, nullptr, "BlueStacks Android PluginAndroid");
    return renderHwnd ? renderHwnd : mainHwnd;
}

void SetClickThrough(HWND hwnd, bool clickThrough) {
    LONG_PTR ex = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
    ex = clickThrough ? (ex | WS_EX_TRANSPARENT) : (ex & ~WS_EX_TRANSPARENT);
    SetWindowLongPtr(hwnd, GWL_EXSTYLE, ex);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
}

void ClampImGuiWindow() {
    ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize(), disp = ImGui::GetIO().DisplaySize;
    bool changed = false;
    if (pos.x < 0.f) { pos.x = 0.f; changed = true; }
    if (pos.y < 0.f) { pos.y = 0.f; changed = true; }
    if (pos.x + size.x > disp.x) { pos.x = std::max(0.f, disp.x - size.x); changed = true; }
    if (pos.y + size.y > disp.y) { pos.y = std::max(0.f, disp.y - size.y); changed = true; }
    if (changed) ImGui::SetWindowPos(pos);
}

// --- Отрисовка меню (920x620, плавный ease-out + зум + выезд, фотка в шапке и сайдбаре, tg: koch_client) ---
static void RenderKochMenu(HWND overlayHwnd, float fps, float dt) {
    float ease = EaseOutCubic(g_menuAnim);
    g_menuAlpha = ease;

    ImGui::GetBackgroundDrawList()->AddRectFilled(
        ImVec2(0, 0),
        ImVec2((float)g_width, (float)g_height),
        IM_COL32(4, 7, 13, (int)(105.f * ease))
    );

    float baseW = std::min(920.f, std::max(640.f, g_width - 30.f));
    float baseH = std::min(620.f, std::max(460.f, g_height - 30.f));

    float scale = 0.94f + 0.06f * ease;
    float menuW = baseW * scale;
    float menuH = baseH * scale;
    float slideY = (1.f - ease) * 18.f;

    if (!g_menuCentered && g_width > 200 && g_height > 200) {
        g_menuRestPos = ImVec2((g_width - baseW) * 0.5f, (g_height - baseH) * 0.5f);
        g_menuCentered = true;
    }

    if (g_menuAnim < 0.999f) {
        float cx = g_menuRestPos.x + baseW * 0.5f;
        float cy = g_menuRestPos.y + baseH * 0.5f + slideY;
        ImGui::SetNextWindowPos(ImVec2(cx - menuW * 0.5f, cy - menuH * 0.5f), ImGuiCond_Always);
    }
    else {
        ImGui::SetNextWindowPos(g_menuRestPos, ImGuiCond_FirstUseEver);
    }
    ImGui::SetNextWindowSize(ImVec2(menuW, menuH), ImGuiCond_Always);

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_menuAlpha);
    ImGui::Begin("##kochDLC_Main", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    ClampImGuiWindow();

    if (g_menuAnim >= 0.999f) {
        g_menuRestPos = ImGui::GetWindowPos();
    }

    ImVec2 wPos = ImGui::GetWindowPos();
    ImVec2 wSize = ImGui::GetWindowSize();

    RenderMenuParticles(wPos, wSize, dt);

    ImU32 acc1 = ToCol32(cfg::hud::accent_col, g_menuAlpha);
    ImU32 acc2 = IM_COL32(
        std::min(255, (int)(cfg::hud::accent_col.x * 255.f) + 75),
        std::min(255, (int)(cfg::hud::accent_col.y * 255.f) + 85),
        255, (int)(255.f * g_menuAlpha)
    );
    ImGui::GetWindowDrawList()->AddRectFilledMultiColor(
        ImVec2(wPos.x + 16.f, wPos.y),
        ImVec2(wPos.x + wSize.x - 16.f, wPos.y + 3.f),
        acc1, acc2, acc2, acc1
    );

    // Левая боковая панель
    ImGui::BeginChild("##Sidebar", ImVec2(185, 0), true);
    {
        if (g_logoSRV) {
            ImVec2 ip = ImGui::GetCursorScreenPos();
            float smallSz = 24.f;
            ImGui::GetWindowDrawList()->AddImageRounded(
                (ImTextureID)g_logoSRV,
                ip, ImVec2(ip.x + smallSz, ip.y + smallSz),
                ImVec2(0, 0), ImVec2(1, 1),
                IM_COL32(255, 255, 255, (int)(255.f * g_menuAlpha)),
                6.f
            );
            ImGui::Dummy(ImVec2(smallSz, smallSz));
            ImGui::SameLine(0.f, 8.f);
        }
        if (g_titleFont) ImGui::PushFont(g_titleFont);
        ImGui::TextColored(cfg::hud::accent_col, "kochDLC");
        if (g_titleFont) ImGui::PopFont();
        ImGui::TextDisabled("Standoff 2 • BS5");

        if (g_logoSRV) {
            ImGui::Spacing();
            float imgSize = 132.f;
            float offsetX = (ImGui::GetContentRegionAvail().x - imgSize) * 0.5f;
            if (offsetX > 0.f) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offsetX);
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddImageRounded(
                (ImTextureID)g_logoSRV,
                p, ImVec2(p.x + imgSize, p.y + imgSize),
                ImVec2(0, 0), ImVec2(1, 1),
                IM_COL32(255, 255, 255, (int)(255.f * g_menuAlpha)),
                16.f
            );
            ImGui::GetWindowDrawList()->AddRect(
                p, ImVec2(p.x + imgSize, p.y + imgSize),
                ToCol32(cfg::hud::accent_col, 0.45f * g_menuAlpha),
                16.f, 0, 1.5f
            );
            ImGui::Dummy(ImVec2(imgSize, imgSize));
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        auto TabBtn = [](const char* label, int idx) {
            bool active = (g_activeTab == idx);
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::PushStyleColor(ImGuiCol_Button, active ? ImVec4(cfg::hud::accent_col.x, cfg::hud::accent_col.y, cfg::hud::accent_col.z, 0.24f) : ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(cfg::hud::accent_col.x, cfg::hud::accent_col.y, cfg::hud::accent_col.z, 0.14f));
            ImGui::PushStyleColor(ImGuiCol_Text, active ? ImVec4(1.f, 1.f, 1.f, 1.f) : ImVec4(0.65f, 0.72f, 0.84f, 1.f));
            if (ImGui::Button(label, ImVec2(-1, 38))) g_activeTab = idx;
            ImGui::PopStyleColor(3);
            if (active) {
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(p.x, p.y + 7.f),
                    ImVec2(p.x + 3.5f, p.y + 31.f),
                    ToCol32(cfg::hud::accent_col, g_menuAlpha), 2.f
                );
            }
            };

        TabBtn("Combat", 0);
        TabBtn("Visuals", 1);
        TabBtn("Settings", 2);

        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 80.f);
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextColored(cfg::hud::accent_col, "tg: koch_client");
        bool connected = g_bridgeConnected.load();
        ImGui::TextColored(connected ? ImVec4(0.35f, 0.92f, 0.55f, 1.f) : ImVec4(0.95f, 0.65f, 0.25f, 1.f),
            connected ? "● CONNECTED" : "● WAITING");
        ImGui::TextDisabled("FPS: %.0f  |  INS", fps);
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // Правая область контента
    ImGui::BeginChild("##ContentWrap", ImVec2(0, 0), false);
    {
        const char* tabNames[] = { "Combat", "Visuals", "Settings" };
        if (g_titleFont) ImGui::PushFont(g_titleFont);
        ImGui::TextColored(ImVec4(0.96f, 0.98f, 1.f, 1.f), "%s", tabNames[g_activeTab]);
        if (g_titleFont) ImGui::PopFont();

        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 26.f);
        if (ImGui::SmallButton("X")) {
            g_menuOpen = false;
            SetClickThrough(overlayHwnd, true);
        }
        ImGui::Spacing();

        if (g_activeTab == 0) {
            const char* subs[] = { "Memory Aim", "Aimbot", "Silent", "No Recoil" };
            KochSubTabs(subs, 4, g_combatSubTab);

            ImGui::BeginChild("##CombatCard", ImVec2(0, 0), true);
            if (g_combatSubTab == 0) {
                KochSectionTitle("Memory Aim Settings");
                KochToggle("Enable Memory Aim", &cfg::memaim::enabled);
                KochToggle("Draw FOV", &cfg::memaim::draw_fov);
                ImGui::Spacing();

                const char* keys[] = { "RMB", "LMB", "SHIFT", "ALT", "Mouse 4", "Always" };
                ImGui::Combo("Aim Key", &cfg::memaim::key_idx, keys, 6);

                const char* bones[] = { "Head", "Chest", "Legs" };
                ImGui::Combo("Target Bone", &cfg::memaim::bone, bones, 3);

                ImGui::SliderFloat("FOV (deg)", &cfg::memaim::fov, 1.5f, 25.0f, "%.1f");
                ImGui::SliderFloat("Smooth", &cfg::memaim::smooth, 1.0f, 20.0f, "%.1f");
                ImGui::SliderFloat("Max Distance", &cfg::memaim::max_dist, 20.f, 250.f, "%.0f m");
            }
            else if (g_combatSubTab == 1) {
                KochSectionTitle("Aimbot Settings");
                aimbot::RenderMenuTab();
            }
            else if (g_combatSubTab == 2) {
                KochSectionTitle("Silent Aim Settings");
                silentaim::RenderMenuTab();
            }
            else if (g_combatSubTab == 3) {
                KochSectionTitle("No Recoil Settings");
                recoil::RenderMenuTab();
            }
            ImGui::EndChild();
        }
        else if (g_activeTab == 1) {
            const char* subs[] = { "ESP", "HUD" };
            KochSubTabs(subs, 2, g_visualsSubTab);

            if (g_visualsSubTab == 0) {
                float previewW = 250.f;
                float leftW = std::max(240.f, ImGui::GetContentRegionAvail().x - previewW - 10.f);

                ImGui::BeginChild("##EspSettings", ImVec2(leftW, 0), true);
                KochSectionTitle("ESP Elements");
                KochToggle("Enable ESP", &cfg::esp::enabled);
                KochToggle("Boxes", &cfg::esp::box);
                KochToggle("Skeleton", &cfg::esp::skeleton);
                KochToggle("Health Bar", &cfg::esp::health);
                KochToggle("Nickname", &cfg::esp::name);
                KochToggle("Distance", &cfg::esp::distance);
                KochToggle("Snaplines", &cfg::esp::snaplines);
                KochToggle("Offscreen Arrows", &cfg::esp::arrows);
                KochToggle("Floating Damage", &cfg::esp::floating_damage);

                ImGui::Spacing();
                KochSectionTitle("Box & Range");
                const char* types[] = { "Full", "Corner" };
                ImGui::Combo("Box Style", &cfg::esp::box_type, types, 2);
                ImGui::SliderFloat("Box Thickness", &cfg::esp::box_thickness, 1.0f, 3.0f, "%.1f");
                if (cfg::esp::skeleton) {
                    ImGui::SliderFloat("Skeleton Width", &cfg::esp::skeleton_thickness, 1.0f, 3.0f, "%.1f");
                }
                if (cfg::esp::box_type == 0) {
                    ImGui::SliderFloat("Rounding", &cfg::esp::box_rounding, 0.0f, 8.0f, "%.0f px");
                }
                ImGui::SliderFloat("Max Distance", &cfg::esp::max_distance, 20.f, 250.f, "%.0f m");
                if (cfg::esp::arrows) {
                    ImGui::SliderFloat("Arrow Radius", &cfg::esp::arrow_radius, 60.f, 260.f, "%.0f px");
                    ImGui::SliderFloat("Arrow Size", &cfg::esp::arrow_size, 8.f, 24.f, "%.0f px");
                }
                ImGui::EndChild();

                ImGui::SameLine();

                ImGui::BeginChild("##EspPreviewCard", ImVec2(0, 0), true);
                KochSectionTitle("Live Preview");
                RenderEspPreview();
                ImGui::EndChild();
            }
            else {
                ImGui::BeginChild("##HudCard", ImVec2(0, 0), true);
                KochSectionTitle("Overlay HUD");
                KochToggle("Watermark (Top-Left)", &cfg::hud::watermark);
                KochToggle("ArrayList (Top-Right)", &cfg::hud::arraylist);
                KochToggle("Menu Particles", &cfg::hud::menu_particles);
                KochToggle("Custom Crosshair", &cfg::hud::crosshair);
                if (cfg::hud::crosshair) {
                    ImGui::Spacing();
                    ImGui::SliderFloat("Crosshair Size", &cfg::hud::crosshair_size, 2.f, 16.f, "%.0f px");
                    ImGui::SliderFloat("Crosshair Gap", &cfg::hud::crosshair_gap, 0.f, 10.f, "%.0f px");
                }
                ImGui::EndChild();
            }
        }
        else if (g_activeTab == 2) {
            const char* subs[] = { "Colors", "General" };
            KochSubTabs(subs, 2, g_settingsSubTab);

            if (g_settingsSubTab == 0) {
                ImGui::BeginChild("##ColorsCard", ImVec2(0, 0), true);
                KochSectionTitle("Theme & ESP Colors");
                ImGui::ColorEdit4("Menu / HUD Accent", &cfg::hud::accent_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::Separator();
                ImGui::ColorEdit4("Box Color", &cfg::esp::box_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Skeleton Color", &cfg::esp::skeleton_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Health Color", &cfg::esp::health_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Nickname Color", &cfg::esp::name_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Distance Color", &cfg::esp::distance_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Snaplines Color", &cfg::esp::snapline_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Arrows Color", &cfg::esp::arrow_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Damage Color", &cfg::esp::damage_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Memory Aim FOV", &cfg::memaim::fov_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Aimbot FOV Color", &cfg::aim::fov_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit4("Silent FOV Color", &cfg::silent::fov_col.x, ImGuiColorEditFlags_NoInputs);
                ImGui::EndChild();
            }
            else {
                ImGui::BeginChild("##GeneralCard", ImVec2(0, 0), true);
                KochSectionTitle("Controls & Bridge");
                ImGui::BulletText("INSERT — Hide / Show Menu");
                ImGui::BulletText("END — Unload Overlay");
                ImGui::Spacing();
                if (ImGui::Button("Center Menu", ImVec2(-1, 34))) {
                    g_menuCentered = false;
                }
                ImGui::Spacing();
                if (ImGui::Button("Reconnect ADB Bridge", ImVec2(-1, 34))) {
                    StartBS5Bridge();
                }
                ImGui::Spacing();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.62f, 0.16f, 0.22f, 0.85f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.78f, 0.22f, 0.28f, 1.00f));
                if (ImGui::Button("Unload / Exit", ImVec2(-1, 34))) {
                    g_running = false;
                }
                ImGui::PopStyleColor(2);
                ImGui::EndChild();
            }
        }
    }
    ImGui::EndChild();

    ImGui::End();
    ImGui::PopStyleVar();
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    setlocale(LC_ALL, "Russian");
    SetConsoleTitleA("kochDLC");

    while (true) {
        system("cls");
        std::cout << "==============================\n";
        std::cout << "           kochDLC            \n";
        std::cout << "==============================\n\n";
        std::cout << " [1] Запустить клиент\n";
        std::cout << " [0] Выход\n\n";
        std::cout << " Выбор > ";
        std::string choice;
        std::cin >> choice;
        if (choice == "0") return 0;
        if (choice == "1") break;
    }

    std::cout << "[+] Запуск моста BlueStacks 5...\n";
    StartBS5Bridge();

    std::cout << "[+] Поиск BlueStacks 5 (HD-Player)...\n";
    HWND targetHwnd = FindHDPlayerWindow();
    while (!targetHwnd) { Sleep(500); targetHwnd = FindHDPlayerWindow(); }

    HWND rootTarget = GetAncestor(targetHwnd, GA_ROOT);
    if (IsIconic(rootTarget)) ShowWindow(rootTarget, SW_RESTORE);
    SetForegroundWindow(rootTarget);
    ShowWindow(GetConsoleWindow(), SW_HIDE);

    std::thread netThread(NetworkThread);

    HINSTANCE hInstance = GetModuleHandleA(nullptr);
    WNDCLASSEXA wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, hInstance, nullptr, nullptr, nullptr, nullptr, "kochDLCOverlay", nullptr };
    RegisterClassExA(&wc);

    HWND overlayHwnd = CreateWindowExA(
        WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        wc.lpszClassName,
        "kochDLC",
        WS_POPUP,
        0, 0, g_width, g_height,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    SetLayeredWindowAttributes(overlayHwnd, RGB(0, 0, 0), 255, LWA_ALPHA);
    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(overlayHwnd, &margins);

    if (!CreateDeviceD3D(overlayHwnd)) {
        g_running = false;
        netThread.join();
        CleanupDeviceD3D();
        UnregisterClassA(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ShowWindow(overlayHwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(overlayHwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

    g_uiFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.0f, nullptr, io.Fonts->GetGlyphRangesCyrillic());
    g_espFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 14.0f, nullptr, io.Fonts->GetGlyphRangesCyrillic());
    g_titleFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 21.0f, nullptr, io.Fonts->GetGlyphRangesCyrillic());
    if (!g_uiFont) g_uiFont = io.Fonts->AddFontDefault();
    if (!g_espFont) g_espFont = g_uiFont;
    if (!g_titleFont) g_titleFont = g_espFont;

    ApplyKochStyle();

    ImGui_ImplWin32_Init(overlayHwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    bool prevInsertDown = false;
    bool prevEndDown = false;

    while (g_running.load()) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT) g_running = false;
        }
        if (!g_running.load()) break;

        bool endDown = (GetAsyncKeyState(VK_END) & 0x8000) != 0;
        if (endDown && !prevEndDown) break;
        prevEndDown = endDown;

        bool insertDown = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        if (insertDown && !prevInsertDown) {
            g_menuOpen = !g_menuOpen;
            SetClickThrough(overlayHwnd, !g_menuOpen);
        }
        prevInsertDown = insertDown;

        targetHwnd = FindHDPlayerWindow();
        rootTarget = targetHwnd ? GetAncestor(targetHwnd, GA_ROOT) : nullptr;
        if (!targetHwnd || !IsWindow(targetHwnd) || IsIconic(rootTarget)) {
            ShowWindow(overlayHwnd, SW_HIDE);
            Sleep(50);
            continue;
        }

        RECT rect;
        GetClientRect(targetHwnd, &rect);
        POINT topLeft = { rect.left, rect.top };
        ClientToScreen(targetHwnd, &topLeft);
        int newW = rect.right - rect.left, newH = rect.bottom - rect.top;

        if (newW <= 0 || newH <= 0) { ShowWindow(overlayHwnd, SW_HIDE); Sleep(50); continue; }

        if (newW != g_width || newH != g_height) {
            g_width = newW; g_height = newH;
            g_menuCentered = false;
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_width, g_height, DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }

        ShowWindow(overlayHwnd, SW_SHOWNOACTIVATE);
        HWND insertAfter = GetWindow(rootTarget, GW_HWNDPREV);
        if (!insertAfter) insertAfter = HWND_TOP;
        if (insertAfter != overlayHwnd)
            SetWindowPos(overlayHwnd, insertAfter, topLeft.x, topLeft.y, g_width, g_height, SWP_NOACTIVATE);
        else
            SetWindowPos(overlayHwnd, nullptr, topLeft.x, topLeft.y, g_width, g_height, SWP_NOZORDER | SWP_NOACTIVATE);

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        float animSpeed = g_menuOpen ? 5.2f : 6.5f;
        float dtClamped = std::min(io.DeltaTime, 0.05f);
        if (g_menuOpen)
            g_menuAnim = std::min(1.f, g_menuAnim + dtClamped * animSpeed);
        else
            g_menuAnim = std::max(0.f, g_menuAnim - dtClamped * animSpeed);

        RenderKochHUD(io.Framerate);
        RenderStandoffESPAndAim(rootTarget, dtClamped);
        if (g_menuAnim > 0.005f) RenderKochMenu(overlayHwnd, io.Framerate, io.DeltaTime);

        ImGui::Render();
        const float clearColor[4] = { 0.f, 0.f, 0.f, 0.f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clearColor);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);
    }

    g_running = false;
    if (g_adbProc) {
        TerminateProcess(g_adbProc, 0);
        CloseHandle(g_adbProc);
    }
    netThread.join();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(overlayHwnd);
    UnregisterClassA(wc.lpszClassName, wc.hInstance);
    return 0;
}