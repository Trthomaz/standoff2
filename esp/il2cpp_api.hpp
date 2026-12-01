#pragma once
// Resolve il2cpp. Todas as chamadas passam pelo thunk SysV.
// init() so retorna true com o conjunto completo que o coletor usa.
#include <windows.h>
#include <cstdint>

#include "abi.hpp"
#include "elf.hpp"

namespace il2 {

inline uint64_t domain = 0;

inline uint64_t fn_domain_get        = 0;
inline uint64_t fn_domain_assemblies = 0;
inline uint64_t fn_assembly_image    = 0;
inline uint64_t fn_class_from_name   = 0;
inline uint64_t fn_class_get_type    = 0;
inline uint64_t fn_type_get_object   = 0;
inline uint64_t fn_class_field       = 0;
inline uint64_t fn_field_offset      = 0;
inline uint64_t fn_class_method      = 0;
inline uint64_t fn_runtime_invoke    = 0;
inline uint64_t fn_object_class      = 0;
inline uint64_t fn_array_length      = 0;
inline uint64_t fn_string_chars      = 0;
inline uint64_t fn_string_length     = 0;

inline bool init() {
    if (domain) return true;
    if (!abi::init()) return false;

    elf::Module mod;
    bool found = false;
    for (auto& [base, size] : elf::regions()) {
        for (size_t off = 0; off + sizeof(elf::Ehdr) < size; off += 0x1000) {
            if (*(base + off) != 0x7F) continue;
            if (!elf::parse(base + off, mod)) continue;
            if (!elf::symbol(mod, "il2cpp_domain_get")) continue;
            found = true;
            break;
        }
        if (found) break;
    }
    if (!found) return false;

    auto bind = [&](uint64_t& slot, const char* n) { slot = reinterpret_cast<uint64_t>(elf::symbol(mod, n)); };

    bind(fn_domain_get,        "il2cpp_domain_get");
    bind(fn_domain_assemblies, "il2cpp_domain_get_assemblies");
    bind(fn_assembly_image,    "il2cpp_assembly_get_image");
    bind(fn_class_from_name,   "il2cpp_class_from_name");
    bind(fn_class_get_type,    "il2cpp_class_get_type");
    bind(fn_type_get_object,   "il2cpp_type_get_object");
    bind(fn_class_field,       "il2cpp_class_get_field_from_name");
    bind(fn_field_offset,      "il2cpp_field_get_offset");
    bind(fn_class_method,      "il2cpp_class_get_method_from_name");
    bind(fn_runtime_invoke,    "il2cpp_runtime_invoke");
    bind(fn_object_class,      "il2cpp_object_get_class");
    bind(fn_array_length,      "il2cpp_array_length");
    bind(fn_string_chars,      "il2cpp_string_chars");
    bind(fn_string_length,     "il2cpp_string_length");

    const bool complete = fn_domain_get && fn_domain_assemblies && fn_assembly_image
        && fn_class_from_name && fn_class_get_type && fn_type_get_object
        && fn_class_field && fn_field_offset && fn_class_method && fn_runtime_invoke
        && fn_object_class && fn_array_length && fn_string_chars && fn_string_length;
    if (!complete) return false;

    domain = abi::call(fn_domain_get);
    return domain != 0;
}

inline uint64_t class_from_name(uint64_t image, const char* ns, const char* name) {
    return abi::call(fn_class_from_name, image, reinterpret_cast<uint64_t>(ns), reinterpret_cast<uint64_t>(name));
}

inline uint64_t object_class(uint64_t obj) { return obj ? abi::call(fn_object_class, obj) : 0; }

inline size_t field_offset(uint64_t klass, const char* name) {
    const uint64_t f = abi::call(fn_class_field, klass, reinterpret_cast<uint64_t>(name));
    return f ? static_cast<size_t>(abi::call(fn_field_offset, f)) : 0;
}

} // namespace il2