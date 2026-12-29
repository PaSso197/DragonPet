// 可选的短命 Hook 进程。只转交轮次标识的数值摘要和事件类别。
#define NOMINMAX
#include <windows.h>
#ifdef __MINGW32__
#include <nlohmann/json.hpp>
#else
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Data.Json.h>
#endif
#include <string>
#include <cstdio>
#include "Monitor.h"
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"user32.lib")
int hookMain() {
    try {
        std::string bytes;
        char buf[4096];
        DWORD n=0;
        while (ReadFile(GetStdHandle(STD_INPUT_HANDLE),buf,sizeof buf,&n,nullptr) && n) {
            if (bytes.size()+n>1024*1024) return 0;
            bytes.append(buf,n);
        }
        HWND dst=FindWindowExW(HWND_MESSAGE,nullptr,channel,nullptr);
        if (!dst) return 0;
#ifdef __MINGW32__
        auto obj=nlohmann::json::parse(bytes);
        auto field=[&](const char* key){
            auto utf=obj.at(key).get<std::string>();
            int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf.data(),int(utf.size()),nullptr,0);
            std::wstring wide(n,0);
            if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf.data(),int(utf.size()),wide.data(),n);
            return wide;
        };
        auto kind=field("hook_event_name"),session=field("session_id"),turn=field("turn_id");
#else
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        auto obj=winrt::Windows::Data::Json::JsonObject::Parse(winrt::to_hstring(bytes));
        auto kind=obj.GetNamedString(L"hook_event_name");
        auto session=obj.GetNamedString(L"session_id");
        auto turn=obj.GetNamedString(L"turn_id");
#endif
        if (turn.empty() || session.empty()) return 0;
        Packet p{};
        if (kind==L"UserPromptSubmit") p.event=Event::Start;
        else if (kind==L"Stop") p.event=Event::Stop;
        else if (kind==L"Interrupt") p.event=Event::Interrupt;
        else return 0;
        // 非加密标识，仅用于本机去重。避免向接收端传递原始 ID。
        p.key=14695981039346656037ULL;
        auto add=[&](wchar_t c){ p.key=(p.key ^ static_cast<Tick>(c))*1099511628211ULL; };
        for (auto c:session) add(c);
        add(0);
        for (auto c:turn) add(c);
        COPYDATASTRUCT data{202,static_cast<DWORD>(sizeof p),&p};
        DWORD_PTR result=0;
        SendMessageTimeoutW(dst,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&data),
                            SMTO_ABORTIFHUNG|SMTO_BLOCK,150,&result);
    } catch (...) { /* 丢弃异常输入，不回写对话 */ }
    return 0;
}
