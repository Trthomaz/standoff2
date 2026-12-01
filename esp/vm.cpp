
// ================================================================================
// Telegram Hub: @imguisource_bot / ImGui Source @ImGui_Source_FIXNEY / shit src 🧨 @il2cpp_src
// ================================================================================

#include "vm.hpp"

namespace hd {
bool local_copy(void* dst,const void* src,size_t bytes) {
    __try { std::memcpy(dst,src,bytes);return true; } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
int invoke_read(void* fn,void* vm,u64 address,void* dst,size_t bytes) {
    __try { return reinterpret_cast<int(*)(void*,u64,void*,size_t,std::uintptr_t)>(fn)(vm,address,dst,bytes,4); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
void* invoke_cpu(void* fn,void* vm,unsigned cpu) {
    __try { return reinterpret_cast<void*(*)(void*,unsigned)>(fn)(vm,cpu); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
}
u64 invoke_cr3(void* fn,void* cpu) {
    __try { return reinterpret_cast<u64(*)(void*)>(fn)(cpu); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool invoke_normal(void* fn,void* vm,u64 address) {
    __try { return reinterpret_cast<bool(*)(void*,u64)>(fn)(vm,address); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Vm::connect() {
    if(vm_)return true;
    HMODULE mod=GetModuleHandleW(L"BstkVMM.dll");if(!mod)return false;
    read_=reinterpret_cast<void*>(GetProcAddress(mod,"PGMR3PhysReadExternal"));
    normal_=reinterpret_cast<void*>(GetProcAddress(mod,"PGMPhysIsGCPhysNormal"));
    cpu_=reinterpret_cast<void*>(GetProcAddress(mod,"VMMGetCpuById"));
    cr3_=reinterpret_cast<void*>(GetProcAddress(mod,"CPUMGetGuestCR3"));
    cr4_=reinterpret_cast<void*>(GetProcAddress(mod,"CPUMGetGuestCR4"));
    efer_=reinterpret_cast<void*>(GetProcAddress(mod,"CPUMGetGuestEFER"));
    auto engineRead=GetProcAddress(mod,"PGMPhysRead");
    if(!read_||!normal_||!cpu_||!cr3_||!cr4_||!efer_||!engineRead)return false;
    // Installed BS4 and MSI accessors compare idCpu to pVM->cCpus.
    unsigned char code[4]{};
    if(!local_copy(code,cpu_,sizeof(code))||code[0]!=0x3b||code[1]!=0x51||code[3]!=0x73||(code[2]!=0x38&&code[2]!=0x3c))return false;
    if(!enable_vm_capture(reinterpret_cast<void*>(engineRead)))return false;
    void* observed=captured_vm();if(!observed)return false;
    unsigned count{};
    if(!local_copy(&count,static_cast<unsigned char*>(observed)+code[2],sizeof(count))||count<1||count>64)return false;
    vm_=observed;cpus_=count;
    auto r=roots();
    if(!r.empty()) {unsigned char page[32];if(physical(r.front().first,page,sizeof(page))) {disable_vm_capture();return true;} }
    vm_=nullptr;cpus_=0;
    return false;
}
}
