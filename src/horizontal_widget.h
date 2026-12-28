// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <windows.h>
// Include COM before HID or C++ library headers which may undefine its
// historical MIDL "interface" macro. WIN32_LEAN_AND_MEAN omits COM by default.
#include <objbase.h>
#include <oleauto.h>
#include <dwmapi.h>
#ifndef interface
#define interface struct
#define DUALBATTERY_RESTORE_INTERFACE
#endif
#include <UIAutomation.h>
#ifdef DUALBATTERY_RESTORE_INTERFACE
#undef interface
#undef DUALBATTERY_RESTORE_INTERFACE
#endif
#include <algorithm>
#include <atomic>
#include <thread>
#include <array>
#include <string>
#include <fstream>
#include <vector>
#include <cwctype>
#include "horizontal_art.h"
#include "placement_policy.h"
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
#pragma comment(lib,"uiautomationcore.lib")

namespace horizontal {
template<typename T> struct ComPtr {
    T* p=nullptr;
    ~ComPtr(){if(p)p->Release();}
    ComPtr()=default;
    ComPtr(const ComPtr&)=delete;
    ComPtr& operator=(const ComPtr&)=delete;
    T** out(){return &p;}
    T* operator->()const{return p;}
    explicit operator bool()const{return p!=nullptr;}
};
inline bool intersects(const RECT& a,const RECT& b){
    RECT result{};return IntersectRect(&result,&a,&b)!=FALSE;
}
// Inspect actual interactive taskbar controls rather than move or resize Explorer.
// No notification-area icons are registered, even if layout is unavailable.
inline bool configure_timeouts(IUIAutomation* automation){
    ComPtr<IUIAutomation2> settings;
    if(FAILED(automation->QueryInterface(__uuidof(IUIAutomation2),
              reinterpret_cast<void**>(settings.out()))) || !settings)return false;
    return SUCCEEDED(settings->put_ConnectionTimeout(1500)) &&
           SUCCEEDED(settings->put_TransactionTimeout(2500));
}
struct Placement {int status=3;RECT area{};int controls=0;};
// 1 = accessible gap; 2 = occupied; 3 = geometry fallback; 4 = no anchor.
inline Placement find_gap(HWND tray,const RECT& wanted,const RECT& bounds,bool knownAnchor){
    Placement out;out.area=wanted;
    if(!knownAnchor)out.status=4;
    const LONG width=wanted.right-wanted.left;
    const LONG height=bounds.bottom-bounds.top;
    HRESULT initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(initialized))return out;
    std::vector<RECT> occupied;
    LONG trayLeft=bounds.right;
    {
        ComPtr<IUIAutomation> uia;
        ComPtr<IUIAutomationElement> root;
        ComPtr<IUIAutomationCondition> condition;
        ComPtr<IUIAutomationCacheRequest> cache;
        ComPtr<IUIAutomationElementArray> list;
        VARIANT val{};val.vt=VT_BOOL;val.boolVal=VARIANT_TRUE;
        if(SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,
                   __uuidof(IUIAutomation),reinterpret_cast<void**>(uia.out()))) && uia &&
           configure_timeouts(uia.p) &&
           SUCCEEDED(uia->ElementFromHandle(tray,root.out())) && root &&
           SUCCEEDED(uia->CreatePropertyCondition(UIA_IsControlElementPropertyId,val,condition.out())) &&
           SUCCEEDED(uia->CreateCacheRequest(cache.out())) &&
           SUCCEEDED(cache->AddProperty(UIA_BoundingRectanglePropertyId)) &&
           SUCCEEDED(cache->AddProperty(UIA_ControlTypePropertyId)) &&
           SUCCEEDED(cache->AddProperty(UIA_IsOffscreenPropertyId)) &&
           SUCCEEDED(cache->AddProperty(UIA_ProcessIdPropertyId)) &&
           SUCCEEDED(cache->AddProperty(UIA_AutomationIdPropertyId)) &&
           SUCCEEDED(cache->AddProperty(UIA_ClassNamePropertyId)) &&
           SUCCEEDED(root->FindAllBuildCache(TreeScope_Descendants,condition.p,cache.p,list.out())) && list){
            int count=0;
            if(SUCCEEDED(list->get_Length(&count))){
                for(int i=0;i<count;++i){
                    ComPtr<IUIAutomationElement> e;
                    if(FAILED(list->GetElement(i,e.out()))||!e)continue;
                    CONTROLTYPEID type=0;int pid=0;BOOL off=FALSE;RECT r{};
                    if(FAILED(e->get_CachedControlType(&type)) || FAILED(e->get_CachedProcessId(&pid)) ||
                       FAILED(e->get_CachedIsOffscreen(&off)) || off || DWORD(pid)==GetCurrentProcessId() ||
                       FAILED(e->get_CachedBoundingRectangle(&r)))continue;
                    // Exclude flyouts/overflow items ABOVE the taskbar. A menu
                    // opening is not a change in the taskbar's usable width.
                    if(r.right<=r.left || r.bottom<=r.top || r.bottom-r.top>height+4 ||
                       (r.top+r.bottom)/2<bounds.top || (r.top+r.bottom)/2>=bounds.bottom ||
                       r.right-r.left>=(bounds.right-bounds.left)*2/3 || !intersects(bounds,r))continue;
                    BSTR id=nullptr,cls=nullptr;
                    e->get_CachedAutomationId(&id);e->get_CachedClassName(&cls);
                    std::wstring meta=id?id:L"";if(cls)meta+=cls;
                    SysFreeString(id);SysFreeString(cls);
                    for(auto& c:meta)c=static_cast<wchar_t>(towlower(c));
                    if(r.left>bounds.left+(bounds.right-bounds.left)/2 &&
                       (meta.find(L"systemtray")!=std::wstring::npos ||
                        meta.find(L"traynotify")!=std::wstring::npos ||
                        meta.find(L"notifyicon")!=std::wstring::npos ||
                        meta.find(L"notificationarea")!=std::wstring::npos))
                        trayLeft=std::min(trayLeft,r.left);
                    switch(type){
                        case UIA_ButtonControlTypeId:case UIA_ListItemControlTypeId:
                        case UIA_MenuItemControlTypeId:case UIA_TabItemControlTypeId:
                        case UIA_EditControlTypeId:case UIA_SplitButtonControlTypeId:
                        case UIA_CheckBoxControlTypeId:case UIA_RadioButtonControlTypeId:
                        case UIA_HyperlinkControlTypeId:case UIA_TextControlTypeId:
                        case UIA_ComboBoxControlTypeId:occupied.push_back(r);break;
                    }
                }
            }
        }
    }
    CoUninitialize();out.controls=int(occupied.size());
    RECT target=wanted;
    if(!knownAnchor){
        // Windows 11 can omit a usable legacy TrayNotifyWnd. Use its actual
        // XAML system tray controls, or the contiguous cluster at the right.
        if(trayLeft==bounds.right && !occupied.empty()){
            std::sort(occupied.begin(),occupied.end(),[](const RECT& a,const RECT& b){return a.right>b.right;});
            if(occupied.front().right>=bounds.right-2*height){
                trayLeft=occupied.front().left;
                for(const auto& r:occupied){
                    if(r.right<trayLeft-height/2)break;
                    trayLeft=std::min(trayLeft,r.left);
                }
            }
        }
        if(trayLeft==bounds.right || trayLeft<=bounds.left+width)return out;
        target.right=trayLeft-std::max(4L,height/10);
        target.left=target.right-width;
        out.area=target;
        out.status=3;
    }
    if(occupied.empty())return out;
    out.status=2;
    int step=std::max(4,int(height/4));
    int maxShift=std::min(int((bounds.right-bounds.left)/3),step*32);
    for(int shift=0;shift<=maxShift;shift+=step){
        RECT r=target;OffsetRect(&r,-shift,0);
        if(r.left<bounds.left)break;
        bool free=true;
        for(const auto& control:occupied)if(intersects(r,control)){free=false;break;}
        if(free){out.status=1;out.area=r;break;}
    }
    return out;
}
inline void render_strip(std::uint32_t* pixels,int w,int h,int unit,int gap,int symbol,int font,
                         const int levels[2],horizontal_art::Theme theme,HDC dc){
    // Draw native text into a grayscale GDI mask; no ClearType color fringes.
    auto oldFont=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
    HFONT f=CreateFontW(-font,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
                        DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
    if(f)SelectObject(dc,f);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
    int x=gap;
    for(int k:{1,0}){
        if(levels[k]<0)continue;
        const auto text=std::to_wstring(levels[k])+L"%";
        RECT r{x+symbol+gap,0,x+unit-gap,h};
        DrawTextW(dc,text.c_str(),int(text.size()),&r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        x+=unit;
    }
    GdiFlush();
    for(int i=0;i<w*h;++i){
        const auto v=pixels[i];
        const unsigned a=std::max({v&255u,(v>>8)&255u,(v>>16)&255u});
        int column=(i%w-gap)/unit;
        int kind=levels[1]>=0?(column<=0?1:0):0;
        const auto color=horizontal_art::number_ink(kind,levels[kind],theme);
        pixels[i]=horizontal_art::premultiply(color,a);
    }
    x=gap;
    for(int k:{1,0}){
        if(levels[k]<0)continue;
        auto glyph=horizontal_art::device_art(k,symbol,levels[k],theme);
        const int y=(h-symbol)/2;
        for(int yy=0;yy<symbol;++yy)for(int xx=0;xx<symbol;++xx)
            pixels[(y+yy)*w+x+xx]=glyph[yy*symbol+xx];
        x+=unit;
    }
    // Cover the whole strip with an imperceptible alpha floor, including
    // the spaces between glyphs. This makes the complete rectangle clickable.
    for(int i=0;i<w*h;++i)pixels[i]=horizontal_art::clickable_pixel(pixels[i]);
    SelectObject(dc,oldFont);if(f)DeleteObject(f);
}
class Widget {
    HWND hwnd=nullptr,parent=nullptr,controller=nullptr;
    UINT callback=0;
    RECT last{},lastTray{},requested{},checked{};
    std::array<int,2> lastLevels{{-2,-2}};
    bool drawn=false,usingWidget=false;
    bool embedded=true,preferEmbedded=true;
    int coveredChecks=0;
    ULONGLONG lastRepair=0,lastSurfaceCheck=0;
    StableAnchor trayAnchor;
    StableGap gapCandidate;
    LONG lastAnchor=0, measuredAnchor=0;
    bool layoutFrozen=false;
    horizontal_art::Theme lastTheme=horizontal_art::Theme::White;
    std::thread checker;
    std::atomic<bool> complete{false};
    Placement workerPlacement{},cached{};
    HWND requestedTray=nullptr,checkedTray=nullptr;
    ULONGLONG checkedAt=0;
    std::uint64_t scanGeneration=0;
    RECT rememberedBounds{};
    HWND anchorTray=nullptr;
    std::string statusText;
    void log(const std::string& reason,const RECT& tr={},const RECT& area={}){
        std::string line=reason+" | taskbar="+std::to_string(tr.left)+","+std::to_string(tr.top)+","+
            std::to_string(tr.right)+","+std::to_string(tr.bottom)+" | strip="+
            std::to_string(area.left)+","+std::to_string(area.top)+","+
            std::to_string(area.right)+","+std::to_string(area.bottom)+
            " | anchor="+std::to_string(measuredAnchor)+"/"+std::to_string(trayAnchor.accepted)+
            " | frozen="+std::to_string(layoutFrozen?1:0);
        if(line==statusText)return;
        statusText=line;
        std::ofstream f("horizontal-status.txt",std::ios::trunc);
        if(f)f<<line<<"\n";
    }
    int placement(HWND tray,const RECT& area,const RECT& bounds,bool knownAnchor,HWND owner,UINT message,RECT& resolved){
        if(checker.joinable() && complete.load()){
            checker.join();cached=workerPlacement;checkedTray=requestedTray;
            checked=requested;checkedAt=GetTickCount64();++scanGeneration;
        }
        const bool same=checkedTray==tray && EqualRect(&checked,&area);
        if(!checker.joinable() && (!same || GetTickCount64()-checkedAt>=gap_scan_ms)){
            requestedTray=tray;requested=area;complete.store(false);
            try{
                checker=std::thread([this,tray,area,bounds,knownAnchor,owner,message]{
                    try{workerPlacement=find_gap(tray,area,bounds,knownAnchor);}
                    catch(...){workerPlacement=Placement{};workerPlacement.area=area;workerPlacement.status=knownAnchor?3:4;}
                    complete.store(true);PostMessageW(owner,message,0,0);
                });
            }catch(...){return knownAnchor?3:4;}
        }
        if(same && GetTickCount64()-checkedAt<12000){resolved=cached.area;return cached.status;}
        return 0;
    }
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto* self=reinterpret_cast<Widget*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(m==WM_NCCREATE){
            self=static_cast<Widget*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(self && m==WM_RBUTTONDOWN){SetCapture(h);return 0;}
        if(self && m==WM_RBUTTONUP){
            if(GetCapture()==h)ReleaseCapture();
            // Run the menu from the real click event, synchronously, instead
            // of posting an activation request to an invisible owner later.
            SendMessageW(self->controller,self->callback,reinterpret_cast<WPARAM>(h),WM_RBUTTONUP);
            return 0;
        }
        if(m==WM_CONTEXTMENU)return 0;
        if(self && m==WM_NCDESTROY){self->hwnd=nullptr;self->parent=nullptr;self->drawn=false;}
        return DefWindowProcW(h,m,w,l);
    }
    // Caret / Start / flyouts can promote Explorer above a popup without
    // hiding the taskbar. Do not use a point hit-test as a visibility gate.
    bool fullscreen_covers_taskbar(HWND tray,const RECT& tr,const RECT& monitor){
        HWND fg=GetForegroundWindow();
        if(!fg||fg==tray||fg==hwnd||fg==controller)return false;
        DWORD fgPid=0,trayPid=0;GetWindowThreadProcessId(fg,&fgPid);
        GetWindowThreadProcessId(tray,&trayPid);
        if(fgPid==trayPid||fgPid==GetCurrentProcessId())return false;
        RECT fr{};
        if(!GetWindowRect(fg,&fr) || fr.left>monitor.left+2 || fr.top>monitor.top+2 ||
           fr.right<monitor.right-2 || fr.bottom<monitor.bottom-2)return false;
        int covered=0;
        for(int i:{1,9}){
            POINT point{tr.left+(tr.right-tr.left)*i/10,(tr.top+tr.bottom)/2};
            HWND hit=WindowFromPoint(point);DWORD pid=0;
            if(hit)GetWindowThreadProcessId(hit,&pid);
            if(pid==fgPid)++covered;
        }
        return covered==2;
    }
    bool overflow_open(HWND tray){
        RECT tr{};if(!GetWindowRect(tray,&tr))return false;
        for(const wchar_t* cls:{L"NotifyIconOverflowWindow",L"TopLevelWindowForOverflowXamlIsland"}){
            HWND popup=FindWindowW(cls,nullptr);
            RECT r{};DWORD cloaked=0;
            if(popup && IsWindowVisible(popup) && GetWindowRect(popup,&r) &&
               r.right-r.left>=20 && r.bottom-r.top>=20 &&
               r.left<tr.right && r.right>tr.left &&
               r.top<tr.bottom && r.bottom>=tr.top-std::max(64L,tr.bottom-tr.top)*8 &&
               !(SUCCEEDED(DwmGetWindowAttribute(popup,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && cloaked)){
                // A stale XAML host can still report visible. Verify that
                // its live popup actually receives a hit or has focus.
                POINT center{r.left+(r.right-r.left)/2,r.top+(r.bottom-r.top)/2};
                HWND hit=WindowFromPoint(center),fg=GetForegroundWindow();
                if(hit==popup || (hit && IsChild(popup,hit)) || fg==popup ||
                   (fg && IsChild(popup,fg)))return true;
            }
        }
        return false;
    }
    bool shell_foreground(HWND tray){
        DWORD fgPid=0,barPid=0;
        HWND fg=GetForegroundWindow();
        if(fg)GetWindowThreadProcessId(fg,&fgPid);
        GetWindowThreadProcessId(tray,&barPid);
        return (fgPid && fgPid==barPid)||overflow_open(tray);
    }
    LONG anchor(HWND tray,const RECT& tr,bool frozen){
        if(anchorTray!=tray || !EqualRect(&rememberedBounds,&tr)){
            anchorTray=tray;trayAnchor=StableAnchor{};gapCandidate=StableGap{};rememberedBounds=tr;
        }
        HWND notify=FindWindowExW(tray,nullptr,L"TrayNotifyWnd",nullptr);
        RECT nr{};
        LONG measured=0;
        if(notify && GetWindowRect(notify,&nr) && nr.left>tr.left+(tr.right-tr.left)/2 &&
           nr.right<=tr.right && nr.right>nr.left && nr.bottom>tr.top && nr.top<tr.bottom)
            measured=nr.left;
        measuredAnchor=measured;
        // Retain the stable measurement during caret/flyout interaction.
        // Initial placement is allowed even if Explorer currently has focus.
        return static_cast<LONG>(trayAnchor.observe(measured,frozen && trayAnchor.accepted!=0,GetTickCount64()));
    }
    void detach_surface(){
        if(hwnd && IsWindow(hwnd))DestroyWindow(hwnd);
        hwnd=nullptr;parent=nullptr;drawn=false;
    }
    bool open_surface(HWND tray,const RECT& area,bool child){
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"BattRowHorizontalWidget";
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        POINT p{area.left,area.top};
        if(child && !ScreenToClient(tray,&p))return false;
        // A child participates in Explorer's taskbar z-order and remains
        // alongside its own XAML content when the caret is opened.
        const DWORD ex=WS_EX_LAYERED|WS_EX_NOACTIVATE|(child?0:WS_EX_TOOLWINDOW|WS_EX_TOPMOST);
        const DWORD style=child?WS_CHILD:WS_POPUP;
        hwnd=CreateWindowExW(ex,wc.lpszClassName,L"",style,p.x,p.y,
                              area.right-area.left,area.bottom-area.top,
                              child?tray:nullptr,nullptr,wc.hInstance,this);
        if(!hwnd)return false;
        parent=tray;embedded=child;coveredChecks=0;return true;
    }
    bool raise_surface(const RECT& area,bool move){
        if(!hwnd)return false;
        if(!move)return SetWindowPos(hwnd,embedded?HWND_TOP:HWND_TOPMOST,0,0,0,0,
                            SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW)!=FALSE;
        POINT position{area.left,area.top};
        if(embedded && !ScreenToClient(parent,&position))return false;
        return SetWindowPos(hwnd,embedded?HWND_TOP:HWND_TOPMOST,position.x,position.y,
                         area.right-area.left,area.bottom-area.top,
                         SWP_NOACTIVATE|SWP_SHOWWINDOW)!=FALSE;
    }
    // Confirm the surface is actually accessible, not merely logically visible.
    // This is a repair signal, NEVER a reason to hide a valid widget.
    int hit_count(HWND tray,const RECT& area,int& shellHits)const{
        int hits=0;shellHits=0;
        DWORD shellPid=0;GetWindowThreadProcessId(tray,&shellPid);
        for(int i:{1,3,5}){
            POINT pt{area.left+(area.right-area.left)*i/6,(area.top+area.bottom)/2};
            HWND h=WindowFromPoint(pt);
            if(h==hwnd||IsChild(hwnd,h)){++hits;continue;}
            DWORD pid=0;if(h)GetWindowThreadProcessId(h,&pid);
            if((pid && pid==shellPid) || h==tray || (h && IsChild(tray,h)))++shellHits;
        }
        return hits;
    }
public:
    ~Widget(){if(checker.joinable())checker.join();}
    void hide(){
        if(hwnd && IsWindow(hwnd))ShowWindow(hwnd,SW_HIDE);
        drawn=false;
    }
    void close(){
        detach_surface();usingWidget=false;coveredChecks=0;
    }

    bool update(HWND owner,UINT msg,UINT checkMessage,const int levels[2],horizontal_art::Theme theme){
        int count=(levels[0]>=0?1:0)+(levels[1]>=0?1:0);
        if(!count){close();log("No connected devices");return true;}
        HWND tray=FindWindowW(L"Shell_TrayWnd",nullptr);
        RECT tr{};
        if(!tray||!IsWindowVisible(tray)||!GetWindowRect(tray,&tr)){
            hide();log("Taskbar not visible");return usingWidget;
        }
        int height=tr.bottom-tr.top;
        if(height<20 || tr.right-tr.left<height*4){close();log("Unsupported taskbar geometry",tr);return false;}
        HMONITOR mon=MonitorFromWindow(tray,MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        if(!GetMonitorInfoW(mon,&mi) || tr.top<mi.rcMonitor.top || tr.bottom>mi.rcMonitor.bottom){
            hide();log("Taskbar auto-hidden or outside monitor",tr);return usingWidget;
        }
        if(!shell_foreground(tray) && fullscreen_covers_taskbar(tray,tr,mi.rcMonitor)){
            hide();log("Fullscreen covers taskbar; strip hidden",tr);return usingWidget;
        }
        using DpiFn=UINT(WINAPI*)(HWND);
        auto dpiFn=reinterpret_cast<DpiFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
        UINT dpi=dpiFn?dpiFn(tray):96;if(!dpi)dpi=96;
        auto scale=[dpi](int n){return std::max(1,MulDiv(n,int(dpi),96));};
        const int symbol=std::min(scale(22),height-4),font=std::min(scale(16),height-4);
        const int gap=scale(5),unit=symbol+scale(56),width=count*unit+gap;
        const bool frozen=overflow_open(tray);
        layoutFrozen=frozen;
        const LONG right=anchor(tray,tr,frozen);
        const bool known=right>tr.left+width+gap && right<=tr.right;
        const LONG end=known?right-gap:tr.right;
        RECT wanted{end-width,tr.top,end,tr.bottom},area=wanted;
        const bool previousFits=usingWidget && EqualRect(&lastTray,&tr) &&
            last.bottom==tr.bottom && last.right-last.left==width &&
            last.left>=tr.left && last.right<=tr.right && (!known||last.right<=right);
        int state=0;
        LONG acceptedAnchor=lastAnchor;
        if(frozen || known)gapCandidate.reset();
        if(keep_slot(previousFits,known,right,lastAnchor,frozen)){
            area=last;state=3;
        }else if(reclaim_tray_space(previousFits,known,frozen,right,lastAnchor,last.right,gap)){
            // The new range lies in the previous strip plus newly freed tray
            // space. Move immediately without waiting for a UIA round trip.
            state=3;acceptedAnchor=right;
        }else{
            state=placement(tray,wanted,tr,known,owner,checkMessage,area);
            if(previousFits && !known){
                // UIA-only taskbars: discover tray width changes in the
                // background, while retaining the existing strip until two
                // fresh successful scans agree on a new safe location.
                if(state!=1 || EqualRect(&area,&last)){
                    if(state!=0)gapCandidate.reset();
                    area=last;state=3;
                }else if(!gapCandidate.observe(area.right,scanGeneration,true)){
                    area=last;state=3;
                }else acceptedAnchor=right;
            }else if(previousFits && state==0){
                // When the tray shrinks the old slot remains safe. Keep it
                // visible during the async search, then move directly.
                area=last;state=3;
            }else if(state==1 || state==3){
                acceptedAnchor=known?right:0;
            }
        }
        if(state==0 || state==2 || state==4){
            hide();
            log(state==0?"Finding horizontal taskbar gap":state==2?
                "No free taskbar space":"Notification area not yet located",tr,wanted);
            return false;
        }
        if(area.left<tr.left||area.right>tr.right||area.top!=tr.top||area.bottom!=tr.bottom){
            hide();log("Invalid strip geometry",tr,area);return false;
        }
        controller=owner;callback=msg;
        if(!hwnd||!IsWindow(hwnd)||parent!=tray){
            detach_surface();
            if(!open_surface(tray,area,preferEmbedded) && !open_surface(tray,area,!preferEmbedded)){
                log("Create taskbar surface failed: "+std::to_string(GetLastError()),tr,area);return false;
            }
        }
        const std::array<int,2> current{{levels[0],levels[1]}};
        if(drawn && EqualRect(&last,&area) && current==lastLevels && theme==lastTheme){
            // Sample geometry quickly, but keep the previous 750 ms
            // promotion / layering-repair cadence when nothing has changed.
            auto now=GetTickCount64();
            lastAnchor=acceptedAnchor;
            if(now-lastSurfaceCheck<750)return true;
            lastSurfaceCheck=now;
            // Promote an attached child inside the taskbar; for the fallback,
            // use an ownerless topmost popup rather than the hidden controller.
            if(!raise_surface(area,false)){drawn=false;return false;}
            int shellHits=0;
            int hits=hit_count(tray,area,shellHits);
            if(!hits && (shellHits>=2 || shell_foreground(tray)))++coveredChecks;else coveredChecks=0;
            auto tick=GetTickCount64();
            if(coveredChecks>=2 && tick-lastRepair>=2500){
                const bool alternate=!embedded;
                lastRepair=tick;coveredChecks=0;
                detach_surface();preferEmbedded=alternate;
                if(!open_surface(tray,area,alternate) && !open_surface(tray,area,!alternate)){
                    log("Layering repair: window creation failed",tr,area);return false;
                }
                // Immediately recreate the same artwork in the alternate
                // composition path, at the same accepted coordinates.
            }else{
                lastAnchor=acceptedAnchor;
                log(std::string(embedded?"Taskbar child":"Topmost popup")+
                    " | hit="+std::to_string(hits)+"/3 | explorer-cover="+std::to_string(shellHits),tr,area);
                return true;
            }
        }
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;
        bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        void* bits=nullptr;HDC dc=CreateCompatibleDC(nullptr);
        HBITMAP bmp=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dc||!bmp||!bits){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);close();log("Bitmap creation failed",tr,area);return false;}
        auto before=SelectObject(dc,bmp);
        auto* pixels=static_cast<std::uint32_t*>(bits);
        std::fill(pixels,pixels+width*height,0u);
        render_strip(pixels,width,height,unit,gap,symbol,font,levels,theme,dc);
        POINT source{},destination{area.left,area.top};SIZE sz{width,height};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        bool positioned=true;
        if(embedded){
            POINT local=destination;
            positioned=ScreenToClient(tray,&local)!=FALSE &&
                SetWindowPos(hwnd,HWND_TOP,local.x,local.y,width,height,SWP_NOACTIVATE)!=FALSE;
        }
        BOOL ok=positioned && UpdateLayeredWindow(hwnd,nullptr,embedded?nullptr:&destination,
                                                   &sz,dc,&source,0,&blend,ULW_ALPHA);
        DWORD err=ok?0:GetLastError();
        SelectObject(dc,before);DeleteObject(bmp);DeleteDC(dc);
        if(!ok){
            preferEmbedded=!embedded;detach_surface();
            log("Layered surface update failed: "+std::to_string(err)+"; alternate mode next",tr,area);return false;
        }
        RECT actual{};
        if(!raise_surface(area,true) || !GetWindowRect(hwnd,&actual) ||
           !EqualRect(&actual,&area)){
            preferEmbedded=!embedded;detach_surface();
            log("Surface positioning failed; alternate mode next",tr,area);return false;
        }
        last=area;lastTray=tr;lastAnchor=acceptedAnchor;lastLevels=current;lastTheme=theme;drawn=true;usingWidget=true;lastSurfaceCheck=GetTickCount64();
        preferEmbedded=embedded;
        int shellHits=0;int hits=hit_count(tray,area,shellHits);
        log(std::string(embedded?"Taskbar child":"Topmost popup")+" | hit="+
            std::to_string(hits)+"/3 | explorer-cover="+std::to_string(shellHits),tr,area);
        return true;
    }
};
}
