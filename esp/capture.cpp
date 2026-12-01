
// ================================================================================
// Источник: @imguisource_bot | ImGui Source: @ImGui_Source_FIXNEY | shit src 🧨: @il2cpp_src
// ================================================================================

#include "capture.hpp"
#include "third_party/minhook/include/MinHook.h"
#include <atomic>
#include <mutex>

namespace hd {
namespace {
std::atomic<void*> instance{};
std::atomic<EngineRead> original{};
std::atomic<const char*> reason{"capture not initialized"};
std::mutex lifecycle;
void* target{};
bool created{},enabled{};
int __cdecl engine_read(void* vm,std::uint64_t address,void* buffer,size_t bytes,std::uintptr_t origin) {
    void* empty=nullptr;
    if(vm)instance.compare_exchange_strong(empty,vm,std::memory_order_release,std::memory_order_relaxed);
    EngineRead next=original.load(std::memory_order_acquire);
    return next?next(vm,address,buffer,bytes,origin):-1;
}
}
bool enable_vm_capture(void* readTarget) {
    std::lock_guard<std::mutex> lock(lifecycle);
    if(instance.load(std::memory_order_acquire))return true;
    if(enabled)return true;
    if(!readTarget){reason="PGMPhysRead export missing";return false;}
    if(!created) {
        MH_STATUS status=MH_Initialize();
        if(status!=MH_OK&&status!=MH_ERROR_ALREADY_INITIALIZED){reason="MinHook initialization failed";return false;}
        void* trampoline{};
        status=MH_CreateHook(readTarget,reinterpret_cast<void*>(engine_read),&trampoline);
        if(status!=MH_OK){reason="PGMPhysRead capture hook creation failed";return false;}
        original.store(reinterpret_cast<EngineRead>(trampoline),std::memory_order_release);
        // Callback/trampoline storage remains valid until process exit. Pinning
        // avoids unloading code underneath a preempted emulator callback.
        HMODULE pinned{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(engine_read),&pinned)) {
            MH_RemoveHook(readTarget);original=nullptr;reason="DLL must be loaded by the Windows loader";return false;
        }
        target=readTarget;created=true;
    }
    MH_STATUS status=MH_EnableHook(target);
    if(status!=MH_OK&&status!=MH_ERROR_ENABLED){reason="PGMPhysRead capture hook enable failed";return false;}
    enabled=true;reason="capture hook enabled; waiting for an emulator read";return true;
}
bool disable_vm_capture() {
    std::lock_guard<std::mutex> lock(lifecycle);
    if(!enabled)return true;
    MH_STATUS status=MH_DisableHook(target);
    if(status!=MH_OK&&status!=MH_ERROR_DISABLED){reason="capture hook disable failed";return false;}
    enabled=false;reason="VM captured; capture hook disabled";
    // Do not remove/uninitialize: an already-entered callback can still need
    // its original-function trampoline. Storage is retained until process exit.
    return true;
}
void* captured_vm() {return instance.load(std::memory_order_acquire);}
const char* capture_reason() {return reason.load(std::memory_order_acquire);}
}
