#include "frame_hook.hpp"
#include "abi.hpp"
#include "il2cpp_api.hpp"
#include "entity_reader.hpp"
#include "recorder.hpp"

#include <atomic>
#include <vector>
#include <windows.h>
#include <MinHook.h>

namespace hook {
namespace {

using t_0 = float (*)();

std::atomic<bool> g_on{ false };
std::atomic<uint64_t> g_calls{ 0 };
void* g_target = nullptr;
t_0 g_orig = nullptr;

dyn::Context g_ctx;
std::vector<dyn::Player> g_buf;
uint32_t g_tick = 0;
uint64_t g_last_ms = 0;
bool g_busy = false;
bool g_ready = false;
uint64_t g_assemblies = 0;

constexpr uint64_t kPeriodMs = 31; // ~32 Hz

float detour() {
    const float r = g_orig ? g_orig() : 0.f;

    if (g_busy) return r;
    g_busy = true;
    g_calls.fetch_add(1);

    const uint64_t now = GetTickCount64();
    if (now - g_last_ms >= kPeriodMs) {
        g_last_ms = now;
        if (!g_ready) g_ready = dyn::init(g_ctx);

        dyn::poll(g_ctx, g_buf);                 // limpa g_buf mesmo sem estar pronto
        if (demo::active()) demo::frame(g_tick, g_buf, g_ctx.local_id);
        ++g_tick;
    }
    g_busy = false;
    return r;
}

void* find_target() {
    struct Cand { const char* ns; const char* cls; const char* m; };
    static const Cand cands[] = {
        { "UnityEngine", "Time", "get_frameCount" },
        { "UnityEngine", "Time", "get_deltaTime" },
        { "UnityEngine", "Screen", "get_width" },
    };

    if (!il2::domain) return nullptr;
    size_t n = 0;
    const uint64_t* asms = reinterpret_cast<const uint64_t*>(
        abi::call(il2::fn_domain_assemblies, il2::domain, reinterpret_cast<uint64_t>(&n)));
    if (!asms) return nullptr;
    g_assemblies = n;

    for (size_t i = 0; i < n; ++i) {
        const uint64_t img = abi::call(il2::fn_assembly_image, asms[i]);
        if (!img) continue;
        for (const auto& c : cands) {
            const uint64_t k = il2::class_from_name(img, c.ns, c.cls);
            if (!k) continue;
            const uint64_t m = abi::call(il2::fn_class_method, k,
                                         reinterpret_cast<uint64_t>(c.m), 0);
            if (!m) continue;
            const uint64_t ptr = *reinterpret_cast<uint64_t*>(m); // MethodInfo::methodPointer
            if (ptr) return reinterpret_cast<void*>(ptr);
        }
    }
    return nullptr;
}

} // namespace

bool install() {
    if (g_on.load()) return true;
    if (!il2::init()) return false;

    g_target = find_target();
    if (!g_target) return false;

    if (MH_Initialize() != MH_OK) return false;
    if (MH_CreateHook(g_target, reinterpret_cast<void*>(&detour),
                      reinterpret_cast<void**>(&g_orig)) != MH_OK) return false;
    if (MH_EnableHook(g_target) != MH_OK) return false;

    g_on.store(true);
    return true;
}

void remove() {
    if (!g_on.exchange(false)) return;
    MH_DisableHook(g_target);
    MH_RemoveHook(g_target);
    MH_Uninitialize();
    g_ready = false;
    dyn::reset(g_ctx);
}

bool installed() { return g_on.load(); }
uint64_t calls() { return g_calls.load(); }
uint64_t assemblies() { return g_assemblies; }
uint64_t module_base() { return il2::module_base; }

} // namespace hook