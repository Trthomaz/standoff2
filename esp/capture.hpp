
// ================================================================================
// Все обновления тут:
// Бот: https://t.me/imguisource_bot
// Канал: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй: https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include <windows.h>
#include <cstdint>
#include <cstddef>
namespace hd {
// PGMPhysRead has an access-origin argument in addition to the four arguments
// declared by skeed. Both capture and forwarding preserve the complete ABI.
using EngineRead=int(__cdecl*)(void*,std::uint64_t,void*,size_t,std::uintptr_t);
bool enable_vm_capture(void* readTarget);
bool disable_vm_capture();
void* captured_vm();
const char* capture_reason();
}
