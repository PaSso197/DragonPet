#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <objidl.h>
#include <shlwapi.h>
#pragma comment(lib,"shlwapi.lib")
#include <algorithm>
#include <cwchar>
using std::min;
using std::max;
#include <gdiplus.h>
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <iostream>
#include <string>
#include "Overlay.h"
#include "Layout.h"
#include "Motion.h"
#include "Blink.h"
#include "Mix.h"
#include "Settings.h"
#include <chrono>
#include <vector>
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"shcore.lib")

namespace overlay {
using layout::Box;
static HWND petWnd=nullptr;
static ULONG_PTR token=0;

static std::wstring failure;
static void logPet(const std::wstring& msg){
    std::wstring line=L"[PET] "+msg+L"\n";
    OutputDebugStringW(line.c_str());
    int n=WideCharToMultiByte(CP_UTF8,0,line.c_str(),-1,nullptr,0,nullptr,nullptr);
    if(n>0){
        std::string utf(n,'\0');
        WideCharToMultiByte(CP_UTF8,0,line.c_str(),-1,utf.data(),n,nullptr,nullptr);
        std::cerr<<utf.c_str();
    }
}
static bool fail(const wchar_t* step,DWORD code,const wchar_t* domain=L"Win32"){
    failure=std::wstring(step)+L" | "+domain+L"="+std::to_wstring(code);
    logPet(failure);return false;
}
static bool checked(Gdiplus::Status status,const wchar_t* step){
    return status==Gdiplus::Ok || fail(step,static_cast<DWORD>(status),L"GDI+");
}
static Pose pose=Pose::Waiting;
static bool edit=false,drag=false,home=true,dirty=true;
static int percent=layout::defaultZoom,wheel=0;
static double dx=0,dy=0;
static Box box{};
static HMONITOR screen=nullptr;
static Box bounds(RECT r){return {int(r.left),int(r.top),int(r.right),int(r.bottom)};}
static MONITORINFO info(HMONITOR m){
    MONITORINFO i{}; i.cbSize=sizeof(i); GetMonitorInfoW(m,&i); return i;
}
static int dpi(HMONITOR m){
    UINT x=96,y=96;
    return SUCCEEDED(GetDpiForMonitor(m,MDT_EFFECTIVE_DPI,&x,&y))?int(x):96;
}
static HMONITOR primary(){return MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);}
static int width(){return box.r-box.l;}
static int height(){return box.b-box.t;}

// 比较可见边框与整个显示器，普通最大化窗口只覆盖工作区。
static bool full(){
    HWND f=GetForegroundWindow();
    if(!f || f==petWnd || f==GetShellWindow() || IsIconic(f) || !IsWindowVisible(f)) return false;
    wchar_t cls[128]{};
    GetClassNameW(f,cls,128);
    if(!wcscmp(cls,L"Progman") || !wcscmp(cls,L"WorkerW") || !wcscmp(cls,L"Shell_TrayWnd")) return false;
    RECT r{};
    if(FAILED(DwmGetWindowAttribute(f,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r)) &&
       !GetWindowRect(f,&r)) return false;
    LONG_PTR style=GetWindowLongPtrW(f,GWL_STYLE);
    return layout::covers(bounds(r),bounds(info(screen).rcMonitor),
        IsZoomed(f) && (style&WS_CAPTION)==WS_CAPTION && !(style&WS_POPUP));
}

#include "Panel.inl"
static blink::Controller eyelids;
static bool animate=true,ticking=false,showcase=false;
static motion::Clock clock06;
static dragon::Mixer mixer;
static dragon::Inertia inertia;
static dragon::Action live=dragon::Idle;
static const BYTE* atlas=nullptr;
static double start=0,lastStep=0;
static Tick idleAt=0;
void toggleDemo(){
    inertia.reset();showcase=!showcase;start=clock06.seconds;dirty=true;check();
    std::cout<<"[PET] demo "<<(showcase?"ON":"OFF")<<"\n";
}
static void timerForMotion(bool on){
    if(on!=ticking)clock06.pause();
    ticking=on;
}
void testBlink(){
    if(!animate || !blink::allowed(pose) || !IsWindowVisible(petWnd)){
        std::cout<<"[PET] blink skipped: requires visible animated IDLE, READY or BUSY.\n";return;
    }
    eyelids.trigger();clock06.pause();dirty=true;check();
    std::cout<<"[PET] blink test\n";
}
void toggleMotion(){
    inertia.reset();animate=!animate;eyelids.enter(pose);
    if(!animate){timerForMotion(false);}
    dirty=true;check();
    std::cout<<"[PET] motion "<<(animate?"ON":"OFF")<<"\n";
}

static bool paint(){
    int w=width(),h=height();
    if(w<=0 || h<=0) return fail(L"Invalid overlay bounds",ERROR_INVALID_PARAMETER);
    BITMAPINFO bi{}; auto& header=bi.bmiHeader;
    header.biSize=sizeof header; header.biWidth=w; header.biHeight=-h;
    header.biPlanes=1; header.biBitCount=32; header.biCompression=BI_RGB;
    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc) return fail(L"CreateCompatibleDC",GetLastError());
    void* pixels=nullptr;
    HBITMAP dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!dib){DWORD err=GetLastError();DeleteDC(dc);return fail(L"CreateDIBSection",err);}
    auto old=SelectObject(dc,dib);
    if(!old){DWORD err=GetLastError();DeleteObject(dib);DeleteDC(dc);return fail(L"SelectObject",err);}
    bool ok=false;
    {
        using namespace Gdiplus;

        double t=clock06.seconds;
        auto next=showcase?dragon::demo(t-start):live;
        if(!showcase && idleAt && GetTickCount64()-idleAt>=120000 && live==dragon::Idle)next=dragon::Sleep;
        double dt=t-lastStep;
        mixer.step(next,animate?dt:1.0);lastStep=t;
        double eye=animate && blink::allowed(pose)?eyelids.eyes().left:1.;
        if(showcase){
            double phase=std::fmod(t-start,16.);
            eye=1;
            for(double at:{1.1,4.8,8.9,11.45})if(phase>=at)eye=blink::openness(unsigned((phase-at)*1000));
        }
        dragon::Canvas canvas{static_cast<BYTE*>(pixels),atlas,w,h};
        canvas.render(mixer,showcase?t-start:t,eye,animate?&inertia:nullptr,dt,physicsOn);
        ok=true;
        if(edit){
            Bitmap target(w,h,4*w,PixelFormat32bppPARGB,static_cast<BYTE*>(pixels));
            Graphics g(&target);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.ScaleTransform(w/240.f,h/210.f);
            SolidBrush fill(Color(255,45,39,76));
            Pen ink(Color(255,255,255,255),3.0f);
            for(int x:{21,219}){
                g.FillEllipse(&fill,x-19,2,38,38);
                g.DrawEllipse(&ink,x-18,3,36,36);
                g.DrawLine(&ink,x-9,21,x+9,21);
                if(x>120) g.DrawLine(&ink,x,12,x,30);
            }
            g.Flush(FlushIntentionSync);
        }
    }
    POINT dest{box.l,box.t},zero{}; SIZE size{w,h};
    BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    if(ok && !UpdateLayeredWindow(petWnd,nullptr,&dest,&size,dc,&zero,0,&blend,ULW_ALPHA))
        ok=fail(L"UpdateLayeredWindow",GetLastError());
    SelectObject(dc,old); DeleteObject(dib); DeleteDC(dc);

    return ok;
}
static void stopDrag(){
    drag=false; KillTimer(petWnd,2);
    if(GetCapture()==petWnd) ReleaseCapture();
}
void check(){
    if(!petWnd) return;
    bool shown=IsWindowVisible(petWnd)!=FALSE;
    if(full()){
        inertia.reset();
        if(panel)ShowWindow(panel,SW_HIDE);
        timerForMotion(false);
        if(shown){stopDrag();ShowWindow(petWnd,SW_HIDE);std::cout<<"[PET] fullscreen hide\n";}
        return;
    }
    timerForMotion(animate);
    if(dirty){if(!paint()) return;dirty=false;}
    if(!shown || !(GetWindowLongPtrW(petWnd,GWL_EXSTYLE)&WS_EX_TOPMOST))
        SetWindowPos(petWnd,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
    if(!shown)locatePanel();
}
static void place(HMONITOR m,int x,int y){
    auto i=info(m);
    if(i.rcWork.right<=i.rcWork.left || i.rcWork.bottom<=i.rcWork.top) return;
    int oldW=width(),oldH=height();
    screen=m;
    box=layout::place(bounds(i.rcWork),dpi(m),percent,x,y,home);
    if(oldW!=width() || oldH!=height()) dirty=true;
    if(!dirty) SetWindowPos(petWnd,nullptr,box.l,box.t,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
    check();locatePanel();
}
static void persistZoom(){
    if(!settings::saveZoom(percent))
        MessageBoxW(panel,L"本次缩放已生效，但无法保存。",L"DragonPet",MB_ICONWARNING);
}
void reset(){stopDrag();home=true;percent=layout::defaultZoom;persistZoom();place(primary(),0,0);}
static void scale(int steps){
    stopDrag();
    int next=layout::zoom(percent+steps*10);
    if(next==percent)return;
    percent=next;persistZoom();
    auto b=layout::place(bounds(info(screen).rcWork),dpi(screen),percent,0,0,false);
    place(screen,box.l+(width()-(b.r-b.l))/2,box.b-(b.b-b.t));
}
void toggle(){
    stopDrag(); edit=!edit; wheel=0;linked=settings::linked();
    LONG_PTR style=GetWindowLongPtrW(petWnd,GWL_EXSTYLE);
    SetWindowLongPtrW(petWnd,GWL_EXSTYLE,edit?style&~LONG_PTR(WS_EX_TRANSPARENT):style|WS_EX_TRANSPARENT);
    SetWindowPos(petWnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    dirty=true;check();locatePanel();
    std::cout<<"[PET] "<<(edit?"adjust ON":"click-through ON")<<"\n";
}
void setPose(Pose p,bool coding){
    using namespace dragon;
    dragon::Action next=p==Pose::Busy?(coding?dragon::Work:dragon::Think):p==Pose::Ready?dragon::Ready:
        p==Pose::Finished?dragon::Done:p==Pose::Sleeping?dragon::Sleep:dragon::Idle;
    if(p==pose && next==live)return;
    idleAt=p==Pose::Idle?GetTickCount64():0;
    if(p!=pose)eyelids.enter(p);
    pose=p;live=next;dirty=true;check();
}
static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b){
    // Explorer broadcasts to top-level windows, not the message-only sink.
    static const UINT shellReady=RegisterWindowMessageW(L"TaskbarCreated");
    if(shellReady && msg==shellReady){
        if(HWND sink=FindWindowExW(HWND_MESSAGE,nullptr,channel,nullptr))
            PostMessageW(sink,WM_APP+104,0,0);
        return 0;
    }
    if(msg==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if(msg==WM_NCHITTEST && !edit) return HTTRANSPARENT;
    if(!petWnd) return DefWindowProcW(hwnd,msg,a,b);
    switch(msg){
    case WM_LBUTTONDOWN:
        if(edit){
            dx=double(GET_X_LPARAM(b))/width();dy=double(GET_Y_LPARAM(b))/height();
            if(dy<0.20 && (dx<0.175 || dx>0.825)){scale(dx<0.5?-1:1);return 0;}
            drag=true;SetCapture(hwnd);SetTimer(hwnd,2,16,nullptr);
        }
        return 0;
    case WM_CANCELMODE: case WM_LBUTTONUP: case WM_CAPTURECHANGED: stopDrag();return 0;
    case WM_MOUSEWHEEL:
        if(edit){wheel+=GET_WHEEL_DELTA_WPARAM(a); if(wheel/WHEEL_DELTA)scale(wheel/WHEEL_DELTA);wheel%=WHEEL_DELTA;}
        return 0;
    case WM_TIMER:
        if(a==2 && drag){
            POINT pt{};
            if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000) || !GetCursorPos(&pt)){stopDrag();return 0;}
            HMONITOR m=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
            auto s=layout::place(bounds(info(m).rcWork),dpi(m),percent,0,0,false);
            home=false;place(m,pt.x-int(dx*(s.r-s.l)),pt.y-int(dy*(s.b-s.t)));
        }else if(a==1) check();
        return 0;
    case WM_DPICHANGED: case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE:
        PostMessageW(hwnd,WM_APP+70,0,0);return 0;
    case WM_APP+70:
        if(!drag){
            HMONITOR next=home?primary():MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
            MONITORINFO old{};old.cbSize=sizeof(old);
            if(!GetMonitorInfoW(screen,&old)){home=true;next=primary();}
            dirty=true;
            place(next,box.l,box.t);
        }
        return 0;
    }
    return DefWindowProcW(hwnd,msg,a,b);
}
static bool initialize(){
    HMODULE mod=GetModuleHandleW(nullptr);
    auto res=FindResourceW(mod,MAKEINTRESOURCEW(401),MAKEINTRESOURCEW(10));
    if(!res || SizeofResource(mod,res)!=dragon::bytes)return fail(L"Atlas size",ERROR_INVALID_DATA);
    atlas=static_cast<const BYTE*>(LockResource(LoadResource(mod,res)));
    if(!atlas)return fail(L"Atlas load",GetLastError());
    eyelids.rng.seed(static_cast<unsigned>(GetTickCount64()));
    Gdiplus::GdiplusStartupInput input;
    if(!checked(Gdiplus::GdiplusStartup(&token,&input,nullptr),L"GdiplusStartup")) return false;
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;
    wc.lpszClassName=L"DragonPet.Overlay.05";wc.hCursor=LoadCursorW(nullptr,IDC_HAND);
    if(!RegisterClassW(&wc))return fail(L"RegisterClassW",GetLastError());
    petWnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,
        wc.lpszClassName,L"DragonPet",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    if(!petWnd)return fail(L"CreateWindowExW",GetLastError());
    wc.lpszClassName=L"DragonPet.Settings";wc.lpfnWndProc=panelProc;
    if(!RegisterClassW(&wc))return fail(L"Panel class",GetLastError());
    panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,wc.lpszClassName,L"DragonPet Settings",WS_POPUP,0,0,0,0,petWnd,nullptr,wc.hInstance,nullptr);
    if(!panel)return fail(L"Settings panel",GetLastError());
    if(!SetTimer(petWnd,1,600,nullptr))return fail(L"SetTimer",GetLastError());
    percent=settings::zoomPercent();
    place(primary(),0,0);
    if(dirty && !full()){
        if(failure.empty())fail(L"Initial monitor work area",ERROR_INVALID_DATA);
        return false;
    }
    return true;
}
bool open(){
    if(initialize()){logPet(L"Overlay ready (embedded BGRA available)");return true;}
    std::wstring msg=L"桌宠窗口启动失败\n\n"+failure+L"\n\n请保留这条错误信息。";
    MessageBoxW(nullptr,msg.c_str(),L"DragonPet 1.0 RC1",MB_OK|MB_ICONERROR);
    return false;
}
void editMode(){if(!edit)toggle();}
void refreshPanel(){linked=settings::linked();if(edit)InvalidateRect(panel,nullptr,FALSE);}
#include "FrameLoop.inl"
void close(){
    if(panel){DestroyWindow(panel);panel=nullptr;}
    timerForMotion(false);
    if(petWnd){stopDrag();DestroyWindow(petWnd);petWnd=nullptr;}
    if(token){Gdiplus::GdiplusShutdown(token);token=0;}
}
}
