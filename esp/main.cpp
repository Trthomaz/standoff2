
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#include "collector.hpp"
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <chrono>
#include <cmath>

namespace {
HMODULE module{};
std::atomic<bool> stop{false},started{false};
std::mutex frameMutex,logMutex;
hd::Frame frame;
std::atomic<int> screenWidth{1280},screenHeight{720};
HWND overlay{};
bool visible=true;
constexpr UINT frameReady=WM_APP+1;
class FramePacer {
    HANDLE timer_=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
    std::chrono::steady_clock::time_point next_=std::chrono::steady_clock::now();
public:
    FramePacer(){if(!timer_)timer_=CreateWaitableTimerW(nullptr,FALSE,nullptr);}
    ~FramePacer(){if(timer_)CloseHandle(timer_);}
    void wait() {
        using namespace std::chrono;
        next_+=nanoseconds(16666667);
        auto now=steady_clock::now();
        if(now>=next_){next_=now;return;}
        auto delay=duration_cast<nanoseconds>(next_-now).count();
        if(timer_) {
            LARGE_INTEGER due{};due.QuadPart=-std::max<long long>(1,delay/100);
            if(SetWaitableTimer(timer_,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer_,50);
        } else Sleep(DWORD(std::max<long long>(1,delay/1000000)));
    }
};
HDC paintBuffer{};HBITMAP paintBitmap{};HGDIOBJ paintOriginal{};
int paintWidth{},paintHeight{};
HFONT paintFont{};HPEN paintPen{},skeletonPen{};HBRUSH healthBrush{};
std::vector<RECT> previousDamage;
void invalidateBoxes(HWND window) {
    for(const auto& r:previousDamage)InvalidateRect(window,&r,FALSE);
    previousDamage.clear();
    std::lock_guard<std::mutex> lock(frameMutex);
    if(!visible||GetTickCount64()-frame.produced>=250)return;
    for(const auto& b:frame.boxes) {
        RECT r{LONG(b.left)-9,LONG(b.top)-3,LONG(std::max(b.right,b.left+300))+4,LONG(b.bottom)+24};
        for(const auto& line:b.skeleton)for(auto point:{line.a,line.b}) {
            r.left=std::min(r.left,LONG(point.x)-3);r.top=std::min(r.top,LONG(point.y)-3);
            r.right=std::max(r.right,LONG(point.x)+4);r.bottom=std::max(r.bottom,LONG(point.y)+4);
        }
        RECT client{},clipped{};GetClientRect(window,&client);
        if(IntersectRect(&clipped,&r,&client)){previousDamage.push_back(clipped);InvalidateRect(window,&clipped,FALSE);}
    }
}
void releasePaintBuffer() {
    if(paintBuffer){SelectObject(paintBuffer,paintOriginal);DeleteObject(paintBitmap);DeleteDC(paintBuffer);}
    paintBuffer=nullptr;paintBitmap=nullptr;paintOriginal=nullptr;
}
std::filesystem::path outputDirectory() {
    wchar_t filename[32768]{};
    if(GetModuleFileNameW(module,filename,32768))return std::filesystem::path(filename).parent_path();
    GetTempPathW(32768,filename);return filename;
}
void log(const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex);
    std::ofstream out(outputDirectory()/L"hdplayer-esp.log",std::ios::app);
    out<<GetTickCount64()<<" "<<message<<"\n";
}
BOOL CALLBACK findEmbedded(HWND window,LPARAM context) {
    DWORD pid{};GetWindowThreadProcessId(window,&pid);
    if(pid!=GetCurrentProcessId()||window==overlay||!IsWindowVisible(window))return TRUE;
    RECT r{};GetClientRect(window,&r);
    auto* best=reinterpret_cast<std::pair<HWND,LONG64>*>(context);
    LONG64 area=LONG64(r.right)*r.bottom;
    if(area>best->second)*best={window,area};return TRUE;
}
BOOL CALLBACK findMain(HWND window,LPARAM context) {
    if(window==overlay||!IsWindowVisible(window))return TRUE;
    DWORD pid{};GetWindowThreadProcessId(window,&pid);
    if(pid==GetCurrentProcessId())findEmbedded(window,context);
    else EnumChildWindows(window,findEmbedded,context);
    return TRUE;
}
BOOL CALLBACK findChild(HWND window,LPARAM context) {
    if(!IsWindowVisible(window))return TRUE;
    RECT r{};GetClientRect(window,&r);
    auto* best=reinterpret_cast<std::pair<HWND,LONG64>*>(context);
    LONG64 area=LONG64(r.right)*r.bottom;
    if(area>best->second)*best={window,area};return TRUE;
}
HWND renderTarget() {
    std::pair<HWND,LONG64> best{};EnumWindows(findMain,reinterpret_cast<LPARAM>(&best));
    if(!best.first)return nullptr;
    HWND top=best.first;std::pair<HWND,LONG64> child{};
    EnumChildWindows(top,findChild,reinterpret_cast<LPARAM>(&child));
    return child.first&&child.second>best.second/2?child.first:top;
}
void paint(HWND hwnd) {
    PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);RECT area{};GetClientRect(hwnd,&area);
    if(!paintBuffer||paintWidth!=area.right||paintHeight!=area.bottom) {
        releasePaintBuffer();paintWidth=std::max<LONG>(1,area.right);paintHeight=std::max<LONG>(1,area.bottom);
        paintBuffer=CreateCompatibleDC(dc);paintBitmap=CreateCompatibleBitmap(dc,paintWidth,paintHeight);
        if(!paintBuffer||!paintBitmap){if(paintBitmap)DeleteObject(paintBitmap);if(paintBuffer)DeleteDC(paintBuffer);paintBuffer=nullptr;EndPaint(hwnd,&ps);return;}
        paintOriginal=SelectObject(paintBuffer,paintBitmap);
    }
    HDC back=paintBuffer;FillRect(back,&ps.rcPaint,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    SetBkMode(back,TRANSPARENT);SetTextColor(back,RGB(230,230,230));
    if(!paintFont)paintFont=CreateFontW(-16,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,NONANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if(!paintPen)paintPen=CreatePen(PS_SOLID,2,RGB(255,85,75));
    if(!skeletonPen)skeletonPen=CreatePen(PS_SOLID,1,RGB(235,240,250));
    if(!healthBrush)healthBrush=CreateSolidBrush(RGB(75,230,95));
    HGDIOBJ oldFont=SelectObject(back,paintFont);HGDIOBJ oldBrush=SelectObject(back,GetStockObject(HOLLOW_BRUSH));
    hd::Frame snapshot;{std::lock_guard<std::mutex> lock(frameMutex);snapshot=frame;}
    if(visible) {
        if(GetTickCount64()-snapshot.produced<250) {
            HGDIOBJ oldPen=SelectObject(back,paintPen);
            for(const auto& b:snapshot.boxes) {
                int l=int(b.left),t=int(b.top),r=int(b.right),bottom=int(b.bottom);
                Rectangle(back,l,t,r,bottom);
                SelectObject(back,skeletonPen);
                for(const auto& line:b.skeleton) {
                    MoveToEx(back,int(std::lround(line.a.x)),int(std::lround(line.a.y)),nullptr);
                    LineTo(back,int(std::lround(line.b.x)),int(std::lround(line.b.y)));
                }
                if(b.headRadius>=1&&b.headRadius<200)
                    Ellipse(back,int(b.head.x-b.headRadius),int(b.head.y-b.headRadius),int(b.head.x+b.headRadius),int(b.head.y+b.headRadius));
                SelectObject(back,paintPen);
                RECT hp{l-6,bottom-int((bottom-t)*float(b.hp)/std::max(1U,b.maxHp)),l-3,bottom};
                FillRect(back,&hp,healthBrush);
                char label[96]{};
                if(b.distance>=0)snprintf(label,sizeof(label),"%u HP | %.0fm",b.hp,b.distance);
                else snprintf(label,sizeof(label),"%u HP",b.hp);
                TextOutA(back,l,bottom+2,label,int(strlen(label)));
            }
            SelectObject(back,oldPen);
        }
    }
    SelectObject(back,oldBrush);SelectObject(back,oldFont);
    BitBlt(dc,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,back,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY);
    EndPaint(hwnd,&ps);
}
LRESULT CALLBACK windowProc(HWND window,UINT message,WPARAM w,LPARAM l) {
    if(message==frameReady){invalidateBoxes(window);return 0;}
    if(message==WM_PAINT){paint(window);return 0;}
    if(message==WM_DESTROY){releasePaintBuffer();DeleteObject(paintFont);DeleteObject(paintPen);DeleteObject(skeletonPen);DeleteObject(healthBrush);paintFont=nullptr;paintPen=nullptr;skeletonPen=nullptr;healthBrush=nullptr;previousDamage.clear();return 0;}
    if(message==WM_ERASEBKGND)return 1;
    if(message==WM_NCHITTEST)return HTTRANSPARENT;
    return DefWindowProcW(window,message,w,l);
}
DWORD WINAPI run(void*) {
    try {
        log("DLL worker started; Android root is not used");
        WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=module;wc.lpszClassName=L"HDPlayerEspOverlay";
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){log("RegisterClass failed");started=false;return 1;}
        overlay=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
            wc.lpszClassName,L"HD Player ESP",WS_POPUP,0,0,1,1,nullptr,nullptr,module,nullptr);
        if(!overlay){log("CreateWindow failed");started=false;return 1;}
        SetLayeredWindowAttributes(overlay,RGB(0,0,0),255,LWA_COLORKEY);
        std::thread reader([] {
            try {
                hd::Collector collector(log);std::string previous;ULONGLONG lastDiagnostics=0;
                FramePacer pacer;
                while(!stop) {
                    auto next=collector.tick(screenWidth,screenHeight,stop);
                    if(next.status!=previous) { previous=next.status;log(previous); }
                    if(GetTickCount64()-lastDiagnostics>2000) {
                        unsigned skeletons=0;for(const auto& box:next.boxes)if(box.skeleton.size()>=10)++skeletons;
                        log("Frame: tracked="+std::to_string(next.tracked)+" boxes="+std::to_string(next.boxes.size())+" skeletons="+std::to_string(skeletons)+" size="+std::to_string(screenWidth.load())+"x"+std::to_string(screenHeight.load()));
                        lastDiagnostics=GetTickCount64();
                    }
                    next.produced=GetTickCount64();
                    {std::lock_guard<std::mutex> lock(frameMutex);frame=std::move(next);}
                    PostMessageW(overlay,frameReady,0,0);
                    pacer.wait();
                }
            } catch(const std::exception& e) {log(std::string("Reader exception: ")+e.what());stop=true;}
        });
        HWND target{};ULONGLONG targetChecked=0;RECT previousBounds{};bool wasActive=false;
        while(!stop) {
            MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
            if(GetAsyncKeyState(VK_F8)&1)visible=!visible;
            if(GetAsyncKeyState(VK_END)&1)stop=true;
            if(!IsWindow(target)||GetTickCount64()-targetChecked>=1000){target=renderTarget();targetChecked=GetTickCount64();}
            HWND foreground=GetForegroundWindow();DWORD foregroundPid{};GetWindowThreadProcessId(foreground,&foregroundPid);
            HWND root=target?GetAncestor(target,GA_ROOT):nullptr;
            bool targetActive=target&&(foregroundPid==GetCurrentProcessId()||foreground==root||GetAncestor(foreground,GA_ROOT)==root);
            if(targetActive) {
                RECT r{};GetClientRect(target,&r);POINT p{};ClientToScreen(target,&p);
                screenWidth=std::max<LONG>(1,r.right);screenHeight=std::max<LONG>(1,r.bottom);
                RECT bounds{p.x,p.y,p.x+screenWidth,p.y+screenHeight};
                if(!wasActive||!EqualRect(&bounds,&previousBounds)) {
                    SetWindowPos(overlay,HWND_TOPMOST,p.x,p.y,screenWidth,screenHeight,SWP_NOACTIVATE|SWP_SHOWWINDOW);
                    previousBounds=bounds;
                }
                wasActive=true;
            } else if(wasActive){ShowWindow(overlay,SW_HIDE);wasActive=false;}
            MsgWaitForMultipleObjectsEx(0,nullptr,16,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
        reader.join();
        if(!hd::disable_vm_capture())log("Capture hook could not be disabled; DLL remains resident");
        DestroyWindow(overlay);overlay=nullptr;UnregisterClassW(wc.lpszClassName,module);
        log("DLL worker stopped; pinned module and trampoline remain resident until process exit");
    } catch(const std::exception& e) { log(std::string("Worker exception: ")+e.what()); }
    started=false;return 0;
}
}
extern "C" __declspec(dllexport) BOOL StartEsp() {
    bool expected=false;if(!started.compare_exchange_strong(expected,true))return FALSE;
    stop=false;HANDLE thread=CreateThread(nullptr,0,run,nullptr,0,nullptr);
    if(!thread){started=false;return FALSE;}CloseHandle(thread);return TRUE;
}
extern "C" __declspec(dllexport) void StopEsp() { stop=true; }
extern "C" __declspec(dllexport) BOOL EspStopped() { return !started.load(); }
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,void*) {
    if(reason==DLL_PROCESS_ATTACH){module=instance;DisableThreadLibraryCalls(instance);StartEsp();}
    if(reason==DLL_PROCESS_DETACH)stop=true;
    return TRUE;
}
