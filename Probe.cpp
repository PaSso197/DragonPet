#define NOMINMAX
#include <windows.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <iostream>
#include <string>
#include <thread>
#include <mutex>
#include <atomic>
#include <cstring>
#include <cwchar>
#include <cstdio>
#include <chrono>
#include "Diagnostic.h"
#include "PetMachine.h"
#include "Overlay.h"
#include "Settings.h"
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
using Microsoft::WRL::ComPtr;
using Element = ComPtr<IUIAutomationElement>;
PetMachine pet;
const char* views[]={"NO_WINDOW","FOREGROUND","BACKGROUND","MINIMIZED","HIDDEN","STALE"};
struct Sample {
    View view=View::None;
    HWND target=nullptr;
    Signal mode=Signal::Unknown;
    PetState ui=PetState::Unknown;
    int candidates=0, voices=0, dictations=0;
    Signal source=Signal::Unknown;
    bool fast=false;
    int buttons=-1;
    DWORD pid=0;
    long long us=0; int enabled=-1;
    Tick sampled=0, seq=0;
    bool failed=false;
    std::string point;

};
struct Request { HWND window{}; POINT point{}; };
Request request;
std::mutex pointLock;
std::atomic<HWND> currentWindow{nullptr};
HANDLE sampleEvent;
std::atomic<bool> refresh{false};
void wakeScanner() {
    refresh=true;
    SetEvent(sampleEvent);
}
// 回调只唤醒采样线程。COM 和 UIA 调用留在工作线程。
void CALLBACK windowChanged(HWINEVENTHOOK,DWORD ev,HWND w,LONG object,LONG,DWORD,DWORD) {
    HWND target=currentWindow.load();
    if (ev==EVENT_SYSTEM_FOREGROUND) {
        if (!target || w==target) wakeScanner();
    } else if (w && w==target && object==OBJID_WINDOW) wakeScanner();
}
std::string stamp() {
    SYSTEMTIME t{}; GetLocalTime(&t);
    char out[32]{};
    std::snprintf(out,sizeof out,"[%02u:%02u:%02u] ",unsigned(t.wHour),unsigned(t.wMinute),unsigned(t.wSecond));
    return out;
}
// 仅在明确按 F7 时读取鼠标下的按钮名称。避免打印其它节点文本。
std::string inspect(IUIAutomation* ui, HWND w, Request r) {
    if (!w || w!=r.window || w!=GetForegroundWindow() ||
        GetAncestor(WindowFromPhysicalPoint(r.point),GA_ROOT)!=w) return "SKIP foreground changed";
    Element e;
    ComPtr<IUIAutomationTreeWalker> walk;
    if (FAILED(ui->ElementFromPoint(r.point,e.GetAddressOf())) || !e ||
        FAILED(ui->get_ControlViewWalker(walk.GetAddressOf())) || !walk) return "POINT_ERROR";
    std::string chain;
    for (int i=0; i<6 && e; ++i) {
        CONTROLTYPEID type=0;
        if (FAILED(e->get_CurrentControlType(&type))) return chain+"READ_ERROR";
        chain+=std::to_string(type)+" ";
        if (type==UIA_ButtonControlTypeId) {
            BSTR b=nullptr;
            HRESULT hr=e->get_CurrentName(&b);
            std::wstring name;
            if (SUCCEEDED(hr) && b && SysStringLen(b)<=64) name.assign(b,SysStringLen(b));
            bool large=b && SysStringLen(b)>64;
            SysFreeString(b);
            if (FAILED(hr)) return chain+"NAME_ERROR";
            if (large) return chain+"NAME_OVER_64";
            for (auto& ch:name) if (ch<32 || (ch>=127 && ch<=159)) ch=L' ';
            char utf[300]{};
            WideCharToMultiByte(CP_UTF8,0,name.c_str(),-1,utf,sizeof utf,nullptr,nullptr);
            BOOL en=FALSE;
            bool known=SUCCEEDED(e->get_CurrentIsEnabled(&en));
            return chain+"name=["+utf+"] signal="+label(classify(name))+" enabled="+(known?(en?"1":"0"):"?");
        }
        if (type==UIA_EditControlTypeId || type==UIA_WindowControlTypeId ||
            type==UIA_DocumentControlTypeId) break;
        Element parent;
        if (FAILED(walk->GetParentElement(e.Get(),parent.GetAddressOf()))) break;
        e=parent;
    }
    return chain+"NO_BUTTON";
}

Sample last, pending;
std::mutex sampleLock;
Tracker tracker;
Tick received=0;
std::atomic<HWND> pinned{nullptr};
std::atomic<DWORD> pinnedPid{0};
HANDLE quitEvent;
constexpr UINT SampleMsg=WM_APP+21;
DWORD pidOf(HWND w) {
    DWORD id=0;
    if (w) GetWindowThreadProcessId(w,&id);
    return id;
}
struct Choice { HWND w=nullptr; long long score=-1; };
BOOL CALLBACK chooseWindow(HWND w,LPARAM param) {
    if (!IsWindowVisible(w) || GetWindow(w,GW_OWNER)) return TRUE;
    RECT r{};
    if (!GetWindowRect(w,&r)) return TRUE;
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pidOf(w));
    if (!h) return TRUE;
    wchar_t path[2048]{};
    DWORD size=2048;
    BOOL ok=QueryFullProcessImageNameW(h,0,path,&size);
    CloseHandle(h);
    if (!ok) return TRUE;
    const wchar_t* name=wcsrchr(path,L'\\');
    name=name?name+1:path;
    if (_wcsicmp(name,L"Codex.exe") && _wcsicmp(name,L"ChatGPT.exe")) return TRUE;
    auto& c=*reinterpret_cast<Choice*>(param);
    long long score=1LL*(r.right-r.left)*(r.bottom-r.top);
    if (GetForegroundWindow()==w) score+=1000000000000LL;
    if (score>c.score) c={w,score};
    return TRUE;
}
HWND selectWindow(HWND previous) {
    HWND manual=pinned.load();
    if (manual && IsWindow(manual) && pidOf(manual)==pinnedPid.load()) return manual;
    Choice c;
    EnumWindows(chooseWindow,reinterpret_cast<LPARAM>(&c));
    return c.w?c.w:previous;
}
// 缓存接口，下一轮重新读值。后台或样本不明确时始终全查。
struct Binding {
    Element mode, action;
    HWND window=nullptr;
    DWORD pid=0;
    Tick at=0;
    Signal oldMode=Signal::Unknown, oldAction=Signal::Unknown;
    bool enabled=false;
    int buttons=0;
    bool reuse(HWND w, Sample& s) const {
        if (!mode || !action || window!=w || pid!=s.pid || s.view!=View::Foreground ||
            GetTickCount64()-at>=5000) return false;
        auto current=[](const Element& e) {
            BSTR b=nullptr;
            auto hr=e->get_CurrentName(&b);
            auto result=SUCCEEDED(hr) && b ? classify(std::wstring_view(b,SysStringLen(b))) : Signal::Unknown;
            SysFreeString(b);
            return result;
        };
        BOOL on=FALSE;
        if (current(mode)!=oldMode || current(action)!=oldAction ||
            FAILED(action->get_CurrentIsEnabled(&on)) || (on!=FALSE)!=enabled ||
            !IsWindow(w) || pidOf(w)!=pid) return false;
        Actions evidence;
        evidence.add(oldAction,enabled);
        s.mode=oldMode; s.ui=evidence.decide(oldMode); s.source=oldAction; s.enabled=enabled?1:0;
        s.buttons=buttons; s.candidates=1; s.fast=true;
        return true;
    }
};
// 自动寻找按钮。原型只读取按钮名称做精确匹配，不打印其内容。
Sample observe(IUIAutomation* ui, IUIAutomationCondition* condition, HWND w, Binding& binding, bool force) {
    Sample s;
    if (!w || !IsWindow(w)) { binding=Binding{}; return s; }
    s.target=w; s.pid=pidOf(w);
    s.view=!IsWindowVisible(w)?View::Hidden:IsIconic(w)?View::Minimized:
        GetForegroundWindow()==w?View::Foreground:View::Background;
    if (!readable(s.view)) { binding=Binding{}; return s; }
    if (!force && binding.reuse(w,s)) return s;
    binding=Binding{};
    Actions evidence;
    Element modeButton, mainButton, voiceButton;
    Element root;
    ComPtr<IUIAutomationElementArray> list;
    ComPtr<IUIAutomationCacheRequest> cache;
    if (FAILED(ui->CreateCacheRequest(cache.GetAddressOf())) || !cache ||
        FAILED(cache->AddProperty(UIA_NamePropertyId)) ||
        FAILED(cache->AddProperty(UIA_IsEnabledPropertyId))) return s;
    if (FAILED(ui->ElementFromHandle(w,root.GetAddressOf())) || !root ||
        FAILED(root->FindAllBuildCache(TreeScope_Descendants,condition,cache.Get(),list.GetAddressOf())) || !list ||
        FAILED(list->get_Length(&s.buttons))) return s;
    if (s.buttons>500) return s;
    int modes=0;
    bool& failed=s.failed;
    for (int i=0;i<s.buttons;++i) {
        Element e;
        if (FAILED(list->GetElement(i,e.GetAddressOf())) || !e) { failed=true; continue; }
        BSTR text=nullptr;
        HRESULT hr=e->get_CachedName(&text);
        Signal sig=Signal::Unknown;
        if (SUCCEEDED(hr) && text) sig=classify(std::wstring_view(text,SysStringLen(text)));
        SysFreeString(text);
        if (FAILED(hr)) { failed=true; continue; }
        if (sig==Signal::ChatGPT || sig==Signal::Codex) {
            ++modes; s.mode=sig; modeButton=e; continue;
        }
        if (sig==Signal::Dictation) { evidence.add(sig,false); continue; }
        if (sig!=Signal::Send && sig!=Signal::Stop && sig!=Signal::Voice) continue;
        BOOL enabled=FALSE;
        if (FAILED(e->get_CachedIsEnabled(&enabled))) failed=true;
        evidence.add(sig,enabled!=FALSE);
        if (sig==Signal::Voice) voiceButton=e; else mainButton=e;
    }
    if (modes!=1) s.mode=Signal::Unknown;
    s.voices=evidence.voices; s.dictations=evidence.dictations;
    s.candidates=evidence.matches(s.mode);
    if (!IsWindow(w) || pidOf(w)!=s.pid) failed=true;
    if (failed) return s;
    s.ui=evidence.decide(s.mode);
    if (s.candidates==1) s.source=evidence.primary?evidence.action:Signal::Voice;
    if (s.candidates==1) s.enabled=(evidence.primary?evidence.enabled:evidence.voiceEnabled)?1:0;
    if (s.view==View::Foreground && modes==1 && s.ui!=PetState::Unknown &&
        evidence.primary+evidence.voices==1) {
        binding.mode=modeButton; binding.action=evidence.primary?mainButton:voiceButton;
        binding.oldMode=s.mode; binding.oldAction=s.source;
        binding.enabled=evidence.primary?evidence.enabled:evidence.voiceEnabled;
        binding.window=w; binding.pid=s.pid; binding.buttons=s.buttons; binding.at=GetTickCount64();
    }
    return s;
}
void worker(HWND sink) {
    if (FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) {
        PostMessageW(sink,WM_APP+22,0,0); return;
    }
    {
        ComPtr<IUIAutomation> ui;
        ComPtr<IUIAutomationCondition> cond;
        VARIANT v{}; v.vt=VT_I4; v.lVal=UIA_ButtonControlTypeId;
        if (SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,
              IID_PPV_ARGS(ui.GetAddressOf()))) &&
            SUCCEEDED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId,v,cond.GetAddressOf()))) {
            HWND w=nullptr;
            DWORD id=0;
            Tick seq=0;
            Binding binding;
            HANDLE events[]={quitEvent,sampleEvent};
            do {
                if (!IsWindow(w) || pidOf(w)!=id) w=nullptr;
                bool force=refresh.exchange(false);
                if (!w || force || (GetForegroundWindow()!=w && IsWindowVisible(w) && !IsIconic(w))) w=selectWindow(w);
                id=pidOf(w);
                currentWindow=w;
                Request r;
                { std::lock_guard<std::mutex> lock(pointLock); r=request; request={}; }
                std::string point;
                if (r.window) point=inspect(ui.Get(),w,r);
                Tick start=GetTickCount64();
                auto beginScan=std::chrono::steady_clock::now();
                Sample s=observe(ui.Get(),cond.Get(),w,binding,force || r.window!=nullptr);
                s.seq=++seq; s.sampled=start; s.point=point;
                s.us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-beginScan).count();
                { std::lock_guard<std::mutex> lock(sampleLock); pending=s; }
                PostMessageW(sink,SampleMsg,0,0);
                DWORD delay=delayMs(s.view);
                DWORD status=WaitForMultipleObjects(2,events,FALSE,delay);
                if (status==WAIT_OBJECT_0 || status==WAIT_FAILED) break;
            } while(true);
        } else PostMessageW(sink,WM_APP+22,0,0);
    }
    CoUninitialize();
}
static bool automationFailed=false;
void report(bool force=false) {
    Tick now=GetTickCount64();
    unsigned count=tracker.active(now);
    Sample s=last;
    if (expired(now,s.sampled)) { s.view=View::Stale; s.source=Signal::Unknown; s.enabled=-1; s.ui=PetState::Unknown; s.mode=Signal::Unknown; }
    const bool skip=!readable(s.view);
    const char* why=s.view==View::Stale?"STALE":s.view==View::None?"NO_WINDOW":
        skip?"PAUSED":reasonFor(s.buttons,s.candidates,s.failed,s.ui);
    Pose pose=pet.display(now,s.view,s.ui,count);
    overlay::connectionStatus(connection(s.view,s.mode,s.ui,automationFailed || s.failed,count));
    overlay::setPose(pose,count>0 || pet.mode==Signal::Codex);
    std::string line=std::string(views[static_cast<int>(s.view)])+" pid="+std::to_string(s.pid)
        +" mode="+label(s.mode)+" path="+(skip?"SKIP":s.fast?"CACHE":"FULL")
        +((skip || s.fast)?"":(" buttons="+std::to_string(s.buttons)+" voice="+std::to_string(s.voices)+" dict="+std::to_string(s.dictations)))
        +" source="+label(s.source)+" enabled="+std::to_string(s.enabled)
        +" matches="+std::to_string(s.candidates)+" ui="+petStateLabel(s.ui)
        +" hookActive="+std::to_string(count)+" petState="+poseName(pose);
    static std::string old;
    if (force || old!=line) { std::cout << stamp() << "#" << s.seq << " " << line << " reason=" << why << " scanMs=" << (s.us/1000) << " scanUs=" << s.us << '\n'; old=line; }
}
#include "Tray.inl"
LRESULT CALLBACK receiver(HWND w,UINT m,WPARAM a,LPARAM b) {
    if(m==settings::closeLinked){if(settings::linked())PostQuitMessage(0);return 0;}
    if(m==settings::editRequested){overlay::editMode();return 0;}
    if(m==WM_APP+104 || (m==WM_TIMER && a==23)){
        ensureTray(w);return 0;
    }
    if(m==trayEvent){
        if(b==WM_LBUTTONDBLCLK)overlay::toggle();
        if(b==WM_RBUTTONUP)trayMenu(w);
        return 0;
    }
    if (m==WM_COPYDATA) {
        auto d=reinterpret_cast<const COPYDATASTRUCT*>(b);
        if (!d || d->dwData!=202 || d->cbData!=sizeof(Packet) || !d->lpData) return FALSE;
        Packet p{}; std::memcpy(&p,d->lpData,sizeof p);
        if (p.event<Event::Start || p.event>Event::Interrupt) return FALSE;
        tracker.update(p,GetTickCount64());
        std::cout << "[HOOK] " << (p.event==Event::Start?"START":p.event==Event::Stop?"STOP":"INTERRUPT") << '\n';
        report(true); return TRUE;
    }
    if (m==SampleMsg) {
        { std::lock_guard<std::mutex> lock(sampleLock); last=pending; } received=GetTickCount64();
        View actual=expired(received,last.sampled)?View::Stale:last.view;
        pet.accept(last.sampled,last.pid,reinterpret_cast<std::uintptr_t>(last.target),actual,last.mode,last.ui);
        if (!last.point.empty()) std::cout<<stamp()<<"[POINT] "<<last.point<<'\n';
        report(true); return 0;
    }
    if(m==WM_APP+22){
        automationFailed=true;
        report();
        MessageBoxW(nullptr,L"Windows UI 自动化初始化失败，无法识别客户端。请重启桌宠，仍可使用演示模式。",L"DragonPet",MB_ICONWARNING);
        return 0;
    }
    if (m==WM_TIMER) {
        static Tick beat=0;
        Tick now=GetTickCount64();
        if (now-beat>=6000) {
            std::cout<<stamp()<<"[HEART] latest=#"<<last.seq<<" ageMs="<<(received?std::to_string(now-received):"NA")<<'\n';
            beat=now;
        }
        report(); return 0;
    }
    if (m==WM_HOTKEY) {
        if (a==8) overlay::testBlink();
        if (a==7) overlay::toggleDemo();
        if (a==6) overlay::toggleMotion();
        if (a==4) overlay::toggle();
        if (a==5) overlay::reset();
#ifdef _DEBUG
        if (a==3) {
            Request r; r.window=GetForegroundWindow();
            if (!r.window || r.window!=currentWindow.load() || !GetPhysicalCursorPos(&r.point)) {
                std::cout<<"[POINT] SKIP activate detected client first\n"; return 0;
            }
            { std::lock_guard<std::mutex> lock(pointLock); request=r; }
            SetEvent(sampleEvent);
        }
#endif
        if (a==2) PostQuitMessage(0);
        if (a==1) {
            HWND front=GetForegroundWindow();
            Choice candidate;
            if(front)chooseWindow(front,reinterpret_cast<LPARAM>(&candidate));
            if (candidate.w==front && front) {
                pinnedPid=pidOf(front); pinned=front; wakeScanner();
                std::cout<<"Pinned foreground window. Restart to reset.\n";
            }
        }
        return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
static int startupError(const wchar_t* step,int result,DWORD code=GetLastError()){
    auto msg=std::wstring(L"启动失败 · ")+step+L"\nWindows 错误码 "+std::to_wstring(code);
    MessageBoxW(nullptr,msg.c_str(),L"DragonPet 1.0 RC1",MB_ICONERROR);
    return result;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int) {
    if(!wcscmp(args,L"--watch"))return settings::watch();
    bool automatic=!wcscmp(args,L"--linked");
    if(automatic&&!settings::linked())return 0;
    if (!wcscmp(args,L"--hook")) {
        hookMain(); std::cout<<"{}\n"; return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND existing=FindWindowExW(HWND_MESSAGE,nullptr,channel,nullptr);
    if(existing){if(!automatic)PostMessageW(existing,settings::editRequested,0,0);return 0;}
    HANDLE single=CreateMutexW(nullptr,FALSE,L"Local\\DragonPet.Single.10");
    if(!single)return startupError(L"创建单实例锁",2);
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        if(!automatic)MessageBoxW(nullptr,L"已有实例正在启动或退出，请稍后重试。",L"DragonPet",MB_ICONINFORMATION);
        return 0;
    }
    if(settings::linked()&&!settings::ensureWatch())MessageBoxW(nullptr,L"联动监听未启动，请检查程序路径。",L"DragonPet",MB_ICONWARNING);
    WNDCLASSW wc{}; wc.hInstance=GetModuleHandleW(nullptr); wc.lpfnWndProc=receiver; wc.lpszClassName=channel;
    if (!RegisterClassW(&wc)) return startupError(L"注册消息窗口",3);
    HWND sink=CreateWindowExW(0,channel,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,wc.hInstance,nullptr);
    if(!sink)return startupError(L"创建消息窗口",4);
    quitEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!quitEvent)return startupError(L"创建退出事件",4);
    sampleEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if (!sampleEvent || !SetTimer(sink,1,2000,nullptr))return startupError(L"初始化采样",4);
    UINT mods=MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT;
    if (!overlay::open()) { overlay::close(); return 5; }
    constexpr UINT keys[]={VK_F8,VK_F9,VK_F7,VK_F6,VK_F5,VK_F4,VK_F3,VK_F2};
    std::wstring unavailable;
    for(int i=0;i<8;i++){
#ifndef _DEBUG
        if(keys[i]==VK_F7)continue;
#endif
        if(!RegisterHotKey(sink,i+1,mods,keys[i]))
            unavailable+=L" F"+std::to_wstring(keys[i]-VK_F1+1);
    }
    ensureTray(sink);
    if(!unavailable.empty()){
        auto msg=L"无法注册 Ctrl+Shift 组合键："+unavailable+
            L"。可能已被其他程序占用。\n仍可右键托盘图标操作，或再运行一次打开设置。";
        MessageBoxW(nullptr,msg.c_str(),L"DragonPet · 快捷键不可用",MB_ICONWARNING);
    }
    auto listen=[](DWORD first,DWORD end) {
        return SetWinEventHook(first,end,nullptr,windowChanged,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    };
    HWINEVENTHOOK listeners[]={listen(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND),
        listen(EVENT_SYSTEM_MINIMIZESTART,EVENT_SYSTEM_MINIMIZEEND),
        listen(EVENT_OBJECT_SHOW,EVENT_OBJECT_HIDE)};
    for (auto listener:listeners) if (!listener) std::cerr<<"Window event unavailable; periodic fallback active.\n";
    std::thread scan;
    try {scan=std::thread(worker,sink);}
    catch(const std::system_error& e){
        tray(sink,false);overlay::close();
        return startupError(L"创建采样线程",6,e.code().value());
    }
    overlay::runLoop();
    tray(sink,false);
    for (auto listener:listeners) if (listener) UnhookWinEvent(listener);
    overlay::close();
    SetEvent(quitEvent);
    scan.join();
    DestroyWindow(sink); CloseHandle(quitEvent); CloseHandle(sampleEvent);CloseHandle(single);
    return 0;
}
