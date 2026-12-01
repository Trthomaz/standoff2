#pragma once
// Thunk SysV x86_64. MSVC x64 nao tem inline asm, entao os bytes sao emitidos
// uma vez em memoria executavel. Preserva RDI/RSI (nao-volateis no ABI MS).
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace abi {

using fn_t = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

inline fn_t g_call = nullptr;

inline bool init() {
    if (g_call) return true;

    // mov r11,rcx | push rbp | push rdi | push rsi | mov r10,[rsp+0x38]
    // mov rdi,rdx | mov rsi,r8 | mov rdx,r9 | mov rcx,r10 | call r11
    // pop rsi | pop rdi | pop rbp | ret
    static const uint8_t code[] = {
        0x4C, 0x8B, 0xD9,
        0x55, 0x57, 0x56,
        0x4C, 0x8B, 0x54, 0x24, 0x38,
        0x48, 0x8B, 0xFA,
        0x49, 0x8B, 0xF0,
        0x49, 0x8B, 0xD1,
        0x49, 0x8B, 0xCA,
        0x41, 0xFF, 0xD3,
        0x5E, 0x5F, 0x5D, 0xC3
    };

    void* mem = VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!mem) return false;
    std::memcpy(mem, code, sizeof(code));
    FlushInstructionCache(GetCurrentProcess(), mem, sizeof(code));

    g_call = reinterpret_cast<fn_t>(mem);
    return true;
}

inline uint64_t call(uint64_t fn, uint64_t a1 = 0, uint64_t a2 = 0, uint64_t a3 = 0, uint64_t a4 = 0) {
    return g_call ? g_call(fn, a1, a2, a3, a4) : 0;
}

} // namespace abi