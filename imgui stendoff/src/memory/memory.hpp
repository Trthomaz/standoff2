
// ================================================================================
// Community links:
// - @imguisource_bot
// - @ImGui_Source_FIXNEY (ImGui Source)
// - @il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <vector>
#include <string>

namespace proc {
    inline DWORD pid = 0;
    inline HANDLE handle = nullptr;
    inline uint64_t lib = 0;
    inline bool attached = false;
}

struct MemRegion {
    uint64_t base;
    uint64_t size;
};

inline bool addr_valid(uint64_t a) {
    return a >= 0x10000 && a < 0x00007FFFFFFFFFFFULL;
}

inline bool mem_read(uint64_t addr, void* buf, size_t len) {
    if (!proc::handle || !addr_valid(addr) || !buf || len == 0) return false;
    SIZE_T bytesRead = 0;
    if (!ReadProcessMemory(proc::handle, reinterpret_cast<LPCVOID>(addr), buf, len, &bytesRead) || bytesRead != len) {
        std::memset(buf, 0, len);
        return false;
    }
    return true;
}

inline bool mem_write(uint64_t addr, const void* buf, size_t len) {
    if (!proc::handle || !addr_valid(addr) || !buf || len == 0) return false;
    SIZE_T bytesWritten = 0;
    return WriteProcessMemory(proc::handle, reinterpret_cast<LPVOID>(addr), buf, len, &bytesWritten) && bytesWritten == len;
}

template<typename T>
inline T rpm(uint64_t addr) {
    T v{};
    mem_read(addr, &v, sizeof(T));
    return v;
}

template<typename T>
inline bool wpm(uint64_t addr, const T& data) {
    return mem_write(addr, &data, sizeof(T));
}

inline DWORD find_hd_player_pid() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD foundPid = 0;

    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"HD-Player.exe") == 0) {
                foundPid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return foundPid;
}

inline std::vector<MemRegion> get_readable_regions() {
    std::vector<MemRegion> regions;
    if (!proc::handle) return regions;

    MEMORY_BASIC_INFORMATION mbi{};
    uint64_t addr = 0x10000;

    while (VirtualQueryEx(proc::handle, reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi))) {
        bool committed = (mbi.State == MEM_COMMIT);
        bool readable = (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)) != 0;
        bool notGuard = (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;

        if (committed && readable && notGuard && mbi.RegionSize >= 0x1000) {
            regions.push_back({ reinterpret_cast<uint64_t>(mbi.BaseAddress), static_cast<uint64_t>(mbi.RegionSize) });
        }

        uint64_t next = reinterpret_cast<uint64_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (next <= addr) break;
        addr = next;
    }
    return regions;
}

// Áûñòðûé ïîèñê áàçû libunity.so (÷èòàåò êóñêàìè ïî 1 ÌÁ)
inline uint64_t find_libunity_base() {
    if (!proc::handle) return 0;

    constexpr uint32_t kElfMagic = 0x464c457f; // "\x7FELF"
    constexpr uint64_t kSignatureA = 0x6327AD0;
    constexpr uint64_t kSignatureB = 0x6327C50;
    constexpr uint32_t kExpectedA = 0x4ea36f18;
    constexpr uint32_t kExpectedB = 0x6e2adfca;

    auto regions = get_readable_regions();
    const size_t chunkSize = 1024 * 1024;
    std::vector<uint8_t> buf(chunkSize);

    for (const auto& reg : regions) {
        for (uint64_t offset = 0; offset < reg.size; offset += chunkSize) {
            size_t toRead = static_cast<size_t>((std::min<uint64_t>)(chunkSize, reg.size - offset));
            if (!mem_read(reg.base + offset, buf.data(), toRead)) continue;

            for (size_t i = 0; i + 4 <= toRead; i += 0x1000) {
                uint32_t magic = *reinterpret_cast<uint32_t*>(buf.data() + i);
                if (magic != kElfMagic) continue;

                uint64_t candidate = reg.base + offset + i;
                uint32_t sigA = 0, sigB = 0;
                if (mem_read(candidate + kSignatureA, &sigA, sizeof(sigA)) &&
                    mem_read(candidate + kSignatureB, &sigB, sizeof(sigB)) &&
                    sigA == kExpectedA && sigB == kExpectedB) {
                    return candidate;
                }
            }
        }
    }
    return 0;
}

namespace game {
    inline bool init() {
        if (proc::handle) {
            CloseHandle(proc::handle);
            proc::handle = nullptr;
        }

        proc::pid = find_hd_player_pid();
        if (!proc::pid) {
            proc::attached = false;
            return false;
        }

        proc::handle = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, proc::pid);
        if (!proc::handle) {
            proc::attached = false;
            return false;
        }

        proc::attached = true;
        return true;
    }

    inline bool valid() {
        if (!proc::attached || !proc::handle) return init();
        DWORD exitCode = 0;
        if (!GetExitCodeProcess(proc::handle, &exitCode) || exitCode != STILL_ACTIVE) {
            proc::attached = false;
            proc::lib = 0;
            return false;
        }
        return proc::lib != 0;
    }
}