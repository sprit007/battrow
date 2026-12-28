// SPDX-License-Identifier: GPL-3.0-only
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "horizontal_widget.h"
#include <dbt.h>
#include <shellapi.h>
#include <setupapi.h>
extern "C" {
#include <hidsdi.h>
}
#include <hidpi.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include "protocol.h"
#include "presence.h"
#include "theme_preferences.h"
#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace {
constexpr UINT WM_TRAY=WM_APP+1, WM_LEVEL=WM_APP+2, WM_WIDGET_CHECK=WM_APP+3, WM_THEME=WM_APP+4;
constexpr DWORD interval=2500;
HANDLE stop_event=nullptr, refresh_events[2]={nullptr,nullptr};
HWND window=nullptr;
UINT taskbar_created=0;
int levels[2]={-1,-1};
horizontal_art::Theme appearance=horizontal_art::Theme::White;
horizontal::Widget widget;
bool menu_active=false;
constexpr UINT_PTR widget_timer=27;
constexpr UINT theme_menu_base=100;
std::thread workers[2];
void signal_refresh(){for(HANDLE event:refresh_events)if(event)SetEvent(event);}
struct Handle {
    HANDLE v=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h=INVALID_HANDLE_VALUE):v(h){}
    ~Handle(){if(v && v!=INVALID_HANDLE_VALUE) CloseHandle(v);}
    explicit operator bool()const{return v && v!=INVALID_HANDLE_VALUE;}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
};
struct Receiver {
    std::wstring path, product, maker;
    USHORT vid=0,pid=0,version=0;
    HIDP_CAPS caps{};
    int kind=-1;
};
std::wstring lower(std::wstring s){for(auto& c:s)c=static_cast<wchar_t>(towlower(c)); return s;}
bool contains(const std::wstring& s,const wchar_t* needle){return s.find(needle)!=std::wstring::npos;}
std::wstring hid_string(HANDLE h, BOOLEAN (__stdcall *func)(HANDLE,PVOID,ULONG)){
    wchar_t buf[256]{};
    if(!func(h,buf,sizeof(buf)))return {};
    buf[255]=0; return buf;
}
std::vector<Receiver> enumerate(int kind=-1){
    std::vector<Receiver> out;
    GUID guid{}; HidD_GetHidGuid(&guid);
    HDEVINFO set=SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(set==INVALID_HANDLE_VALUE)return out;
    for(DWORD i=0;;++i){
        SP_DEVICE_INTERFACE_DATA iface{}; iface.cbSize=sizeof(iface);
        if(!SetupDiEnumDeviceInterfaces(set,nullptr,&guid,i,&iface))break;
        DWORD length=0; SetupDiGetDeviceInterfaceDetailW(set,&iface,nullptr,0,&length,nullptr);
        if(length<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) || length>65536)continue;
        std::vector<BYTE> buf(length);
        auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
        detail->cbSize=sizeof(*detail);
        if(!SetupDiGetDeviceInterfaceDetailW(set,&iface,detail,length,nullptr,nullptr))continue;
        Receiver r; r.path=detail->DevicePath;
        const auto lp=lower(r.path);
        // Only these USB receiver families are enumerated; never open other HID devices.
        if(!contains(lp,L"vid_248a&pid_fa02") && !contains(lp,L"vid_3554&pid_fa09") &&
           !contains(lp,L"vid_3554&pid_fa08"))continue;
        // For normal polling, inspect only the one previously validated vendor
        // collection shape. Diagnostic enumeration still lists all family metadata.
        if(kind==0 && !(contains(lp,L"vid_248a&pid_fa02") && contains(lp,L"&mi_00") && contains(lp,L"&col04#")))continue;
        if(kind==1 && !(contains(lp,L"vid_3554&pid_fa09") && contains(lp,L"&mi_") && contains(lp,L"&col01#")))continue;
        Handle h(CreateFileW(r.path.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
        if(!h)continue;
        HIDD_ATTRIBUTES a{}; a.Size=sizeof(a);
        PHIDP_PREPARSED_DATA pp=nullptr;
        if(!HidD_GetAttributes(h.v,&a) || !HidD_GetPreparsedData(h.v,&pp))continue;
        NTSTATUS st=HidP_GetCaps(pp,&r.caps); HidD_FreePreparsedData(pp);
        if(st!=HIDP_STATUS_SUCCESS)continue;
        r.vid=a.VendorID; r.pid=a.ProductID; r.version=a.VersionNumber;
        r.product=hid_string(h.v,HidD_GetProductString);
        r.maker=hid_string(h.v,HidD_GetManufacturerString);
        const auto& c=r.caps;
        if(r.vid==0x248a && r.pid==0xfa02 && r.version==0x0123 &&
           lower(r.product)==L"wireless receiver" && lower(r.maker)==L"telink" &&
           contains(lp,L"&mi_00") && contains(lp,L"&col04#") &&
           c.UsagePage==1 && c.Usage==0 && c.InputReportByteLength==33 &&
           c.OutputReportByteLength==33)r.kind=0;
        if(r.vid==0x3554 && r.pid==0xfa09 &&
           lower(r.product)==L"2.4g wireless receiver" && contains(lp,L"&mi_") &&
           contains(lp,L"&col01#") && (c.UsagePage==0xff02 || c.UsagePage==0xff04) &&
           c.Usage==2 && c.InputReportByteLength==20 && c.OutputReportByteLength==20)r.kind=1;
        out.push_back(std::move(r));
    }
    SetupDiDestroyDeviceInfoList(set);
    return out;
}
bool io(HANDLE h,bool writing,void* p,DWORD cap,DWORD timeout,DWORD& count){
    Handle done(CreateEventW(nullptr,TRUE,FALSE,nullptr));
    if(!done)return false;
    OVERLAPPED ov{}; ov.hEvent=done.v; count=0;
    BOOL ok=writing?WriteFile(h,p,cap,&count,&ov):ReadFile(h,p,cap,&count,&ov);
    if(ok)return true;
    if(GetLastError()!=ERROR_IO_PENDING)return false;
    HANDLE waits[]={done.v,stop_event};
    const DWORD status=stop_event?WaitForMultipleObjects(2,waits,FALSE,timeout):WaitForSingleObject(done.v,timeout);
    if(status==WAIT_OBJECT_0)return GetOverlappedResult(h,&ov,&count,FALSE)!=FALSE;
    // Complete cancellation before releasing the OVERLAPPED buffer.
    CancelIoEx(h,&ov);
    GetOverlappedResult(h,&ov,&count,TRUE);
    return false;
}
int read_battery(const Receiver& r,int attempt_limit=0){
    Handle h(CreateFileW(r.path.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                        nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr));
    if(!h)return -1;
    HidD_FlushQueue(h.v);
    const int attempts=attempt_limit>0?attempt_limit:(r.kind==0?1:3);
    for(int attempt=0;attempt<attempts;++attempt){
        if(stop_event && WaitForSingleObject(stop_event,0)==WAIT_OBJECT_0)return -1;
        DWORD n=0;
        if(r.kind==0){
            auto req=battery::mouse_request();
            if(!io(h.v,true,req.data(),DWORD(req.size()),500,n) || n!=req.size())return -1;
        }else{
            auto req=battery::keyboard_request(attempt%2!=0);
            if(!io(h.v,true,req.data(),DWORD(req.size()),500,n) || n!=req.size())return -1;
        }
        const ULONGLONG end=GetTickCount64()+(r.kind==0?1000:1300);
        std::array<BYTE,33> data{};
        while(GetTickCount64()<end){
            auto left=end-GetTickCount64();
            if(left>2000)break;
            if(!io(h.v,false,data.data(),r.caps.InputReportByteLength,DWORD(left),n))break;
            auto level=r.kind==0?battery::mouse_reply(data.data(),n):battery::keyboard_reply(data.data(),n);
            if(level)return *level;
        }
    }
    return -1;
}
std::array<int,2> poll(const std::vector<Receiver>& all){
    std::array<int,2> result{-1,-1};
    // Refuse ambiguous receiver matches rather than polling multiple devices.
    for(int kind=0;kind<2;++kind){
        auto count=std::count_if(all.begin(),all.end(),[&](const Receiver& r){return r.kind==kind;});
        if(count==1){
            auto it=std::find_if(all.begin(),all.end(),[&](const Receiver& r){return r.kind==kind;});
            result[kind]=read_battery(*it);
        }
    }
    return result;
}
void worker_loop(HWND target,int kind){
    battery::PresenceTracker presence;
    for(;;){
        if(WaitForSingleObject(stop_event,0)==WAIT_OBJECT_0)break;
        const ULONGLONG started=GetTickCount64();
        auto all=enumerate(kind);
        const auto count=std::count_if(all.begin(),all.end(),[&](const Receiver& r){return r.kind==kind;});
        int reading=battery::absent;
        if(count==1){
            auto it=std::find_if(all.begin(),all.end(),[&](const Receiver& r){return r.kind==kind;});
            reading=read_battery(*it,kind==0?1:2);
        }
        PostMessageW(target,WM_LEVEL,WPARAM(kind),LPARAM(presence.observe(reading)));
        // Each receiver has its own sleeping worker and deadline: a keyboard
        // timeout cannot delay a mouse update, or vice versa. No busy-loop.
        const auto elapsed=GetTickCount64()-started;
        const DWORD delay=elapsed>=interval?250u:std::max<DWORD>(250u,interval-DWORD(elapsed));
        HANDLE events[]={stop_event,refresh_events[kind]};
        if(WaitForMultipleObjects(2,events,FALSE,delay)==WAIT_OBJECT_0)break;
    }
}
// The setting is per user and independent of the executable location, so
// the same choice survives new extracted versions and Windows restarts.
std::filesystem::path theme_path(bool legacy=false){
    DWORD required=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);
    if(!required || required>32768)return {};
    std::wstring dir(required,L'\0');
    DWORD got=GetEnvironmentVariableW(L"LOCALAPPDATA",dir.data(),required);
    if(!got || got>=required)return {};
    dir.resize(got);
    return std::filesystem::path(dir)/(legacy?L"DualBatteryTray":L"BattRow")/L"theme.txt";
}
bool save_theme(horizontal_art::Theme theme);
horizontal_art::Theme load_theme(){
    try{
        const auto path=theme_path();
        if(!path.empty()){std::ifstream input(path,std::ios::binary);if(input)return theme_preferences::read(input);}
        // Import the selected theme from the previous project name once.
        const auto legacy=theme_path(true);
        if(!legacy.empty()){
            std::ifstream input(legacy,std::ios::binary);
            if(input){
                const auto theme=theme_preferences::read(input);
                save_theme(theme);
                return theme;
            }
        }
    }catch(...){}
    return horizontal_art::Theme::White;
}
bool save_theme(horizontal_art::Theme theme){
    try{
        const auto path=theme_path();
        if(path.empty())return false;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(),ec);
        if(ec)return false;
        auto temporary=path;temporary+=L".tmp";
        {
            std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
            if(!output||!theme_preferences::write(output,theme)){
                output.close();std::filesystem::remove(temporary,ec);return false;
            }
            output.close();
            if(!output){std::filesystem::remove(temporary,ec);return false;}
        }
        if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            std::filesystem::remove(temporary,ec);return false;
        }
        return true;
    }catch(...){return false;}
}
void select_theme(horizontal_art::Theme theme){
    appearance=theme;
    if(!save_theme(theme)){
        // Don't stop monitoring just because the preferences directory is unavailable.
        MessageBoxW(window,L"Theme applied for this session, but its preference could not be saved.",
                    L"BattRow",MB_OK|MB_ICONWARNING);
    }
}
std::optional<horizontal_art::Theme> command_theme(const std::wstring& arg){
    if(arg==L"--white")return horizontal_art::Theme::White;
    if(arg==L"--mint")return horizontal_art::Theme::Mint;
    constexpr std::wstring_view prefix=L"--theme=";
    if(std::wstring_view(arg).substr(0,prefix.size())!=prefix)return std::nullopt;
    std::string key;
    for(size_t i=prefix.size();i<arg.size();++i){
        if(arg[i]>127)return std::nullopt;
        key.push_back(static_cast<char>(arg[i]));
    }
    return horizontal_art::parse_theme(key);
}
void update_display(){
    if(menu_active)return;
    widget.update(window,WM_TRAY,WM_WIDGET_CHECK,levels,appearance);
}
void menu(HWND controller,HWND source){
    if(menu_active)return;
    menu_active=true;
    POINT p{};GetCursorPos(&p);
    HMENU m=CreatePopupMenu();if(!m){menu_active=false;return;}
    AppendMenuW(m,MF_STRING,1,L"Refresh now");
    HMENU styles=CreatePopupMenu();
    if(styles){
        for(const auto& palette:horizontal_art::palettes)
            AppendMenuW(styles,MF_STRING|(appearance==palette.theme?MF_CHECKED:0),
                         theme_menu_base+static_cast<UINT>(palette.theme),palette.name);
        if(!AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(styles),L"Appearance"))DestroyMenu(styles);
    }
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,2,L"Exit");
    // A child of Explorer cannot be the foreground top-level menu owner.
    // Use an activatable, invisible one-pixel tool window for the duration
    // of this user-initiated right click. No taskbar or tray entry is created.
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=DefWindowProcW;
    wc.lpszClassName=L"BattRowMenuOwner";
    RegisterClassW(&wc);
    HWND menuOwner=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TOPMOST,
        wc.lpszClassName,L"",WS_POPUP,p.x,p.y,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    bool temporary=menuOwner!=nullptr;
    if(temporary){
        SetLayeredWindowAttributes(menuOwner,0,0,LWA_ALPHA);
        ShowWindow(menuOwner,SW_SHOW);
        SetForegroundWindow(menuOwner);
    }else{
        menuOwner=source&&IsWindow(source)?source:controller;
        SetForegroundWindow(menuOwner);
    }
    UINT cmd=TrackPopupMenuEx(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,menuOwner,nullptr);
    DestroyMenu(m);PostMessageW(menuOwner,WM_NULL,0,0);
    if(temporary)DestroyWindow(menuOwner);
    menu_active=false;
    if(!IsWindow(controller))return;
    if(cmd==1)signal_refresh();
    else if(cmd==2){DestroyWindow(controller);return;}
    else if(cmd>=theme_menu_base){
        if(const auto theme=horizontal_art::theme_id(cmd-theme_menu_base))select_theme(*theme);
    }
    update_display();
}
LRESULT CALLBACK wndproc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp){
    if(taskbar_created && message==taskbar_created){widget.close();update_display();return 0;}
    switch(message){
      case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:update_display();return 0;
      case WM_TIMER:if(wp==widget_timer)update_display();return 0;
      case WM_WIDGET_CHECK:update_display();return 0;
      case WM_THEME:if(const auto theme=horizontal_art::theme_id(static_cast<unsigned>(wp))){select_theme(*theme);update_display();}return 0;
      case WM_DEVICECHANGE:if(wp==DBT_DEVNODES_CHANGED || wp==DBT_DEVICEARRIVAL || wp==DBT_DEVICEREMOVECOMPLETE)signal_refresh();return TRUE;
      case WM_LEVEL:if(wp<2){int i=int(wp),value=int(lp);if(levels[i]!=value){levels[i]=value;update_display();}}return 0;
      case WM_TRAY:if(lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU)menu(hwnd,reinterpret_cast<HWND>(wp));return 0;
      case WM_CLOSE:DestroyWindow(hwnd);return 0;
      case WM_DESTROY:KillTimer(hwnd,widget_timer);widget.close();SetEvent(stop_event);PostQuitMessage(0);return 0;
      default:return DefWindowProcW(hwnd,message,wp,lp);
    }
}
int diagnostics(bool query){
    auto all=enumerate();
    std::wofstream log(query?L"battery-check.txt":L"receiver-probe.txt");
    if(!log){MessageBoxW(nullptr,L"Cannot create diagnostic report in the current folder.",L"BattRow",MB_ICONERROR);return 1;}
    log<<L"Receiver metadata only; no serial numbers or full paths.\n";
    for(const auto& r:all){
        log<<std::hex<<std::uppercase<<std::setfill(L'0')<<std::setw(4)<<r.vid<<L":"<<std::setw(4)<<r.pid
           <<L" Version="<<std::setw(4)<<r.version<<L" Page="<<std::setw(4)<<r.caps.UsagePage<<L" Usage="<<std::setw(4)<<r.caps.Usage
           <<std::dec<<L" Input="<<r.caps.InputReportByteLength<<L" Output="<<r.caps.OutputReportByteLength
           <<L" Name="<<r.product<<L" Manufacturer="<<r.maker;
        const auto path=lower(r.path);
        auto mi=path.find(L"&mi_"),col=path.find(L"&col");
        if(mi!=std::wstring::npos)log<<L" "<<path.substr(mi,6);
        if(col!=std::wstring::npos)log<<L" "<<path.substr(col,6);
        log<<L" Selected="<<(r.kind==0?L"mouse":r.kind==1?L"keyboard":L"no")<<L"\n";
    }
    if(all.empty())log<<L"No matching receiver IDs found.\n";
    for(int i=0;i<2;++i)log<<(i==0?L"Mouse":L"Keyboard")<<L" candidates: "
      <<std::count_if(all.begin(),all.end(),[&](const Receiver& r){return r.kind==i;})<<L"\n";
    if(query){
        auto values=poll(all);
        for(int i=0;i<2;++i){
            log<<(i==0?L"Mouse battery: ":L"Keyboard reported battery: ");
            if(values[i]<0)log<<L"unavailable";else log<<values[i]<<L"%";
            log<<L"\n";
        }
    }
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
    int argc=0; LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    std::wstring arg=argc>1?argv[1]:L"";if(argv)LocalFree(argv);
    // Keep the original mutex identity so an old build cannot run alongside BattRow.
    Handle single(CreateMutexW(nullptr,FALSE,L"Local\\DualBatteryTray.Pegasus.F75.v1"));
    if(!single)return 1;
    const bool already_running=GetLastError()==ERROR_ALREADY_EXISTS;
    if(arg==L"--exit"){
        HWND target=FindWindowW(L"BattRowHiddenWindow",L"BattRow");
        if(!target)target=FindWindowW(L"DualBatteryTrayHiddenWindow",L"Dual Battery Tray");
        if(target)PostMessageW(target,WM_CLOSE,0,0);
        return 0;
    }
    const auto requestedTheme=command_theme(arg);
    if(already_running){
        if(requestedTheme){
            HWND target=FindWindowW(L"BattRowHiddenWindow",L"BattRow");
            if(target)PostMessageW(target,WM_THEME,static_cast<WPARAM>(*requestedTheme),0);
        }
        return 0;
    }
    if(arg==L"--probe")return diagnostics(false);
    if(arg==L"--once")return diagnostics(true);
    if(!arg.empty() && !requestedTheme && arg!=L"--horizontal")return 2;
    appearance=load_theme();
    Handle stop(CreateEventW(nullptr,TRUE,FALSE,nullptr));
    Handle mouse_refresh(CreateEventW(nullptr,FALSE,FALSE,nullptr));
    Handle keyboard_refresh(CreateEventW(nullptr,FALSE,FALSE,nullptr));
    if(!stop || !mouse_refresh || !keyboard_refresh)return 1;
    stop_event=stop.v;refresh_events[0]=mouse_refresh.v;refresh_events[1]=keyboard_refresh.v;
    taskbar_created=RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=wndproc;wc.lpszClassName=L"BattRowHiddenWindow";
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));
    if(!RegisterClassW(&wc))return 1;
    window=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"BattRow",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if(!window)return 1;
    if(requestedTheme)select_theme(*requestedTheme);
    SetTimer(window,widget_timer,250,nullptr);
    try{for(int i=0;i<2;++i)workers[i]=std::thread(worker_loop,window,i);}
    catch(...){DestroyWindow(window);SetEvent(stop_event);for(auto& thread:workers)if(thread.joinable())thread.join();return 1;}
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    SetEvent(stop_event);for(auto& thread:workers)if(thread.joinable())thread.join();
    return 0;
}
