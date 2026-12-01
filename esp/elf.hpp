#pragma once
// Acha a base de um ELF ja mapeado validando pelo proprio dynsym:
// so aceita o modulo que exporta o simbolo pedido.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace elf {

struct Ehdr {
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version;
    uint64_t entry, phoff, shoff;
    uint32_t flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};

struct Shdr {
    uint32_t name, type;
    uint64_t flags, addr, offset, size;
    uint32_t link, info;
    uint64_t addralign, entsize;
};

struct Sym {
    uint32_t name;
    uint8_t info, other;
    uint16_t shndx;
    uint64_t value, size;
};

struct Module {
    uint8_t* base = nullptr;
    const Shdr* dynsym = nullptr;
    const char* dynstr = nullptr;
    size_t count = 0;
};

inline bool parse(uint8_t* base, Module& out) {
    __try {
        auto* eh = reinterpret_cast<Ehdr*>(base);
        if (eh->ident[0] != 0x7F || eh->ident[1] != 'E' || eh->ident[2] != 'L' || eh->ident[3] != 'F') return false;
        if (eh->machine != 62) return false; // EM_X86_64
        if (eh->shentsize != sizeof(Shdr) || !eh->shoff || !eh->shnum) return false;

        auto* sh = reinterpret_cast<Shdr*>(base + eh->shoff);
        for (uint16_t i = 0; i < eh->shnum; ++i) {
            if (sh[i].type != 11 /*SHT_DYNSYM*/) continue;
            if (sh[i].link >= eh->shnum) continue;
            out.base = base;
            out.dynsym = &sh[i];
            out.dynstr = reinterpret_cast<const char*>(base + sh[sh[i].link].offset);
            out.count = static_cast<size_t>(sh[i].size / sizeof(Sym));
            return out.count > 0;
        }
        return false;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline void* symbol(const Module& m, const char* name) {
    if (!m.dynsym || !m.dynstr) return nullptr;
    auto* syms = reinterpret_cast<const Sym*>(m.base + m.dynsym->offset);
    for (size_t i = 0; i < m.count; ++i) {
        if (!syms[i].name || !syms[i].value) continue;
        const char* s = m.dynstr + syms[i].name;
        if (s[0] != name[0]) continue;
        if (std::strcmp(s, name) != 0) continue;
        return m.base + syms[i].value;
    }
    return nullptr;
}

inline std::vector<std::pair<uint8_t*, size_t>> regions() {
    std::vector<std::pair<uint8_t*, size_t>> out;
    MEMORY_BASIC_INFORMATION mbi{};
    uint8_t* p = reinterpret_cast<uint8_t*>(0x10000);
    while (VirtualQuery(p, &mbi, sizeof(mbi))) {
        const bool ok = mbi.State == MEM_COMMIT
                     && (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_WRITECOPY | PAGE_EXECUTE_READWRITE))
                     && !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS));
        if (ok) out.emplace_back(static_cast<uint8_t*>(mbi.BaseAddress), mbi.RegionSize);
        uint8_t* next = static_cast<uint8_t*>(mbi.BaseAddress) + mbi.RegionSize;
        if (next <= p) break;
        p = next;
    }
    return out;
}

} // namespace elf