
// ================================================================================
// ==================================================
//  Bot:     t.me/imguisource_bot
//  Channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
//  Channel: t.me/il2cpp_src (shit src 🧨)
// ==================================================
// ================================================================================

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <stdexcept>
#include <string_view>

void printConsole(std::wstring_view text) {
    std::wcout.flush();std::cout.flush();
    HANDLE output=GetStdHandle(STD_OUTPUT_HANDLE);DWORD mode{},written{};
    if(GetConsoleMode(output,&mode)) {
        WriteConsoleW(output,text.data(),DWORD(text.size()),&written,nullptr);
        return;
    }
    int length=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
    if(length<=0)return;
    std::string utf8(length,'\0');
    WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),utf8.data(),length,nullptr,nullptr);
    for(DWORD offset=0;offset<DWORD(utf8.size());) {
        if(!WriteFile(output,utf8.data()+offset,DWORD(utf8.size())-offset,&written,nullptr)||!written)break;
        offset+=written;
    }
}

bool debugPrivilege() {
    HANDLE token{};if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&token))return false;
    TOKEN_PRIVILEGES p{};p.PrivilegeCount=1;p.Privileges[0].Attributes=SE_PRIVILEGE_ENABLED;
    bool ok=LookupPrivilegeValueW(nullptr,L"SeDebugPrivilege",&p.Privileges[0].Luid)&&AdjustTokenPrivileges(token,FALSE,&p,0,nullptr,nullptr);
    DWORD error=GetLastError();CloseHandle(token);return ok&&error==ERROR_SUCCESS;
}
DWORD findPlayer() {
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snapshot==INVALID_HANDLE_VALUE)return 0;
    PROCESSENTRY32W p{sizeof(p)};DWORD result=0;
    if(Process32FirstW(snapshot,&p))do{if(!_wcsicmp(p.szExeFile,L"HD-Player.exe")){result=p.th32ProcessID;break;}}while(Process32NextW(snapshot,&p));
    CloseHandle(snapshot);return result;
}
uintptr_t remoteModule(DWORD pid,const wchar_t* name,const wchar_t* expectedPath=nullptr) {
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(snapshot==INVALID_HANDLE_VALUE)return 0;
    MODULEENTRY32W m{sizeof(m)};uintptr_t result=0;
    if(Module32FirstW(snapshot,&m))do{if(!_wcsicmp(m.szModule,name)&&(!expectedPath||!_wcsicmp(m.szExePath,expectedPath))){result=reinterpret_cast<uintptr_t>(m.modBaseAddr);break;}}while(Module32NextW(snapshot,&m));
    CloseHandle(snapshot);return result;
}
bool stopOtherWorkers(HANDLE process,DWORD pid,const std::filesystem::path& requested) {
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(snapshot==INVALID_HANDLE_VALUE)return false;
    MODULEENTRY32W module{sizeof(module)};bool ok=true;
    if(Module32FirstW(snapshot,&module))do {
        std::wstring name=module.szModule;
        if(name.rfind(L"hdplayer-esp",0)!=0||!_wcsicmp(module.szExePath,requested.c_str()))continue;
        std::filesystem::path path(module.szExePath);
        if(_wcsicmp(path.parent_path().parent_path().c_str(),requested.parent_path().parent_path().c_str()))continue;
        HMODULE local=LoadLibraryExW(path.c_str(),nullptr,DONT_RESOLVE_DLL_REFERENCES);
        if(!local){ok=false;break;}
        auto stop=GetProcAddress(local,"StopEsp"),stopped=GetProcAddress(local,"EspStopped");
        uintptr_t stopAt=stop?reinterpret_cast<uintptr_t>(module.modBaseAddr)+(reinterpret_cast<uintptr_t>(stop)-reinterpret_cast<uintptr_t>(local)):0;
        uintptr_t statusAt=stopped?reinterpret_cast<uintptr_t>(module.modBaseAddr)+(reinterpret_cast<uintptr_t>(stopped)-reinterpret_cast<uintptr_t>(local)):0;
        FreeLibrary(local);if(!stopAt||!statusAt){ok=false;break;}
        auto invoke=[&](uintptr_t address,DWORD& result) {
            HANDLE thread=CreateRemoteThread(process,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(address),nullptr,0,nullptr);
            if(!thread)return false;
            DWORD wait=WaitForSingleObject(thread,15000);bool done=wait==WAIT_OBJECT_0&&GetExitCodeThread(thread,&result);
            CloseHandle(thread);return done;
        };
        DWORD result{};if(!invoke(stopAt,result)){ok=false;break;}
        bool finished=false;
        for(unsigned i=0;i<100;++i){if(!invoke(statusAt,result))break;if(result==1){finished=true;break;}Sleep(50);}
        if(!finished){ok=false;break;}
    }while(Module32NextW(snapshot,&module));
    CloseHandle(snapshot);return ok;
}
int inject(const std::filesystem::path& dll) {
    if(!std::filesystem::is_regular_file(dll)){std::wcerr<<L"DLL does not exist\n";return 1;}
    debugPrivilege();DWORD pid=findPlayer();if(!pid){std::wcerr<<L"HD-Player.exe is not running\n";return 1;}
    std::wcout<<L"Found HD-Player PID "<<pid<<L". Starting DLL loader...\n";
    HMODULE kernel=GetModuleHandleW(L"kernel32.dll");FARPROC load=GetProcAddress(kernel,"LoadLibraryW");
    HMODULE owner{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(load),&owner))return 1;
    wchar_t modulePath[32768]{};GetModuleFileNameW(owner,modulePath,32768);
    auto ownerName=std::filesystem::path(modulePath).filename().wstring();
    HANDLE process=OpenProcess(PROCESS_CREATE_THREAD|PROCESS_QUERY_INFORMATION|PROCESS_VM_OPERATION|PROCESS_VM_WRITE|PROCESS_VM_READ,FALSE,pid);
    if(!process){std::wcerr<<L"OpenProcess failed: "<<GetLastError()<<L"\n";return 1;}
    if(!stopOtherWorkers(process,pid,dll)){std::wcerr<<L"Could not stop a previous ESP worker; no new worker was loaded\n";CloseHandle(process);return 1;}
    if(uintptr_t existing=remoteModule(pid,dll.filename().c_str(),dll.c_str())) {
        HMODULE image=LoadLibraryExW(dll.c_str(),nullptr,DONT_RESOLVE_DLL_REFERENCES);
        FARPROC start=image?GetProcAddress(image,"StartEsp"):nullptr;
        uintptr_t entry=start?existing+(reinterpret_cast<uintptr_t>(start)-reinterpret_cast<uintptr_t>(image)):0;
        if(image)FreeLibrary(image);
        if(!entry){std::wcerr<<L"DLL is already loaded but has no StartEsp export\n";CloseHandle(process);return 1;}
        HANDLE restart=CreateRemoteThread(process,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(entry),nullptr,0,nullptr);
        if(!restart){std::wcerr<<L"Starting loaded DLL failed: "<<GetLastError()<<L"\n";CloseHandle(process);return 1;}
        DWORD waited=WaitForSingleObject(restart,15000),result{};
        bool received=GetExitCodeThread(restart,&result)!=FALSE;
        CloseHandle(restart);CloseHandle(process);
        if(waited!=WAIT_OBJECT_0||!received){std::wcerr<<L"DLL restart result unavailable\n";return 2;}
        if(result>1){std::wcerr<<L"DLL start failed with unexpected result "<<result<<L"\n";return 1;}
        std::wcout<<(result?L"Started worker in already loaded DLL, PID ":L"DLL worker is already running, PID ")<<pid<<L"\n";
        return 0;
    }
    uintptr_t remote=remoteModule(pid,ownerName.c_str());
    if(!remote) {
        MEMORY_BASIC_INFORMATION mapping{};wchar_t mappedFile[32768]{};
        if(VirtualQueryEx(process,reinterpret_cast<void*>(load),&mapping,sizeof(mapping))&&mapping.Type==MEM_IMAGE&&mapping.AllocationBase==owner&&GetMappedFileNameW(process,reinterpret_cast<void*>(load),mappedFile,32768)) {
            auto mappedName=std::filesystem::path(mappedFile).filename().wstring();
            if(!_wcsicmp(mappedName.c_str(),ownerName.c_str()))remote=reinterpret_cast<uintptr_t>(owner);
        }
    }
    if(!remote){std::wcerr<<L"Cannot validate the target's Windows loader address: "<<GetLastError()<<L"\n";CloseHandle(process);return 1;}
    uintptr_t remoteLoad=remote+(reinterpret_cast<uintptr_t>(load)-reinterpret_cast<uintptr_t>(owner));
    std::wstring full=dll.wstring();size_t bytes=(full.size()+1)*sizeof(wchar_t);
    void* argument=VirtualAllocEx(process,nullptr,bytes,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    SIZE_T written{};
    if(!argument||!WriteProcessMemory(process,argument,full.c_str(),bytes,&written)||written!=bytes) {
        std::wcerr<<L"Writing the DLL path failed: "<<GetLastError()<<L"\n";
        if(argument)VirtualFreeEx(process,argument,0,MEM_RELEASE);CloseHandle(process);return 1;
    }
    HANDLE thread=CreateRemoteThread(process,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(remoteLoad),argument,0,nullptr);
    if(!thread){std::wcerr<<L"CreateRemoteThread failed: "<<GetLastError()<<L"\n";VirtualFreeEx(process,argument,0,MEM_RELEASE);CloseHandle(process);return 1;}
    DWORD wait=WaitForSingleObject(thread,15000),code{};GetExitCodeThread(thread,&code);CloseHandle(thread);
    if(wait!=WAIT_OBJECT_0) {std::wcerr<<L"Loader has not completed; its argument buffer was retained to avoid a use-after-free\n";CloseHandle(process);return 2;}
    VirtualFreeEx(process,argument,0,MEM_RELEASE);CloseHandle(process);
    if(!remoteModule(pid,dll.filename().c_str(),dll.c_str())) {std::wcerr<<L"Could not confirm DLL presence in target modules; loader result="<<code<<L". Check hdplayer-esp.log for worker startup.\n";return 2;}
    std::wcout<<L"Loaded DLL into HD-Player PID "<<pid<<L"\n";return 0;
}
int wmain(int argc,wchar_t** argv) {
    const bool standalone=argc==1;
    const bool checkOnly=argc==2&&!_wcsicmp(argv[1],L"--check");
    SetConsoleTitleW(L"ESP Loader");
    int result=1;
    try {
        if(argc==2 && (!_wcsicmp(argv[1],L"--help")||!_wcsicmp(argv[1],L"/?"))) {
            std::wcout<<L"ESP Loader\nDouble-click this EXE to load hdplayer-esp-current.dll from the same folder.\nOptional: hdplayer-inject.exe <DLL path>\n--check: verify adjacent DLL path without injection\n";
            return 0;
        }
        if(argc>2)std::wcerr<<L"Usage: hdplayer-inject.exe [DLL path]\n";
        else {
            wchar_t executable[32768]{};
            DWORD length=GetModuleFileNameW(nullptr,executable,32768);
            if(!length||length>=32768)throw std::runtime_error("Cannot resolve loader directory");
            auto dll=(standalone||checkOnly)?std::filesystem::path(executable).parent_path()/L"hdplayer-esp-current.dll":std::filesystem::absolute(argv[1]);
            printConsole(L"ESP Loader\nDLL: "+dll.wstring()+L"\n");
            if(checkOnly) {
                if(!std::filesystem::is_regular_file(dll)){printConsole(L"[ERROR] Adjacent DLL not found.\n");return 1;}
                printConsole(L"[OK] Adjacent DLL found. No injection requested.\n");return 0;
            }
            printConsole(L"Loading...\n");
            result=inject(dll);
            if(result==0)printConsole(L"\n[OK] DLL loaded. Game discovery may take a few seconds.\n\nF8 - hide/show ESP\nEND - unload ESP overlay\n");
            else printConsole(L"\n[ERROR] Injection failed. See the error above.\n");
        }
    } catch(const std::exception& e){std::cerr<<"Loader error: "<<e.what()<<"\n";}
    if(standalone) {
        DWORD mode{};
        if(GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE),&mode)) {
            printConsole(L"\nPress Enter to close the loader window. ESP runs independently.\n");
            std::wcin.get();
        }
    }
    return result;
}
