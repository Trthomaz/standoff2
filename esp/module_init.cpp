#include <windows.h>
#include <cstdarg>
#include <cstdio>

#include "recorder.hpp"
#include "frame_hook.hpp"

namespace {

HMODULE g_self = nullptr;
HANDLE g_thread = nullptr;
volatile LONG g_stop = 0;
volatile LONG g_done = 0;
FILE* g_log = nullptr;

void logf(const char* fmt, ...) {
    if (!g_log) {
        wchar_t p[MAX_PATH]{};
        GetModuleFileNameW(g_self, p, MAX_PATH);
        if (wchar_t* s = wcsrchr(p, L'\\')) *s = L'\0';
        lstrcatW(p, L"\\hdplayer-esp.log");
        g_log = _wfopen(p, L"a");
        if (!g_log) return;
    }
    va_list ap; va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

DWORD WINAPI worker(LPVOID) {
    demo::Config cfg{};
    demo::init(cfg);
    logf("worker: start");

    bool last = false;
    int backoff = 250;

    while (!InterlockedCompareExchange(&g_stop, 0, 0)) {
        if (!hook::installed()) {
            if (hook::install()) {
                logf("hook: instalado elf=0x%llx asm=%llu", hook::module_base(), hook::assemblies());
                if (hook::assemblies() == 0) logf("hook: AVISO zero assemblies, ambiente suspeito");
                backoff = 250;
            } else {
                Sleep(backoff);
                backoff = (backoff < 4000) ? backoff * 2 : 4000;
                continue;
            }
        }

        const bool f9 = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
        if (f9 && !last) {
            demo::toggle();
            logf("record: %s", demo::active() ? "ON" : "OFF");
        }
        last = f9;

        static uint32_t beat = 0;
        if (++beat % 32 == 0) {
            logf("hook_calls=%llu frames=%llu drop=%llu",
                 hook::calls(), demo::frames(), demo::dropped());
        }
        Sleep(31);
    }

    hook::remove();
    demo::shutdown();
    logf("worker: stop");
    InterlockedExchange(&g_done, 1);
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = mod;
        DisableThreadLibraryCalls(mod);
        logf("attach pid=%lu", GetCurrentProcessId());
        g_thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        InterlockedExchange(&g_stop, 1);
        if (g_thread) {
            const DWORD r = WaitForSingleObject(g_thread, 2000);
            if (r != WAIT_OBJECT_0) logf("detach: worker nao saiu em 2s, seguindo");
            CloseHandle(g_thread);
            g_thread = nullptr;
        }
        if (g_log) { fclose(g_log); g_log = nullptr; }
    }
    return TRUE;
}