#define NOMINMAX
#include "Settings.h"
#include "Layout.h"
#include "Monitor.h"
#include "Follow.h"
#include <tlhelp32.h>
#include <string>
#pragma comment(lib,"advapi32.lib")
namespace settings {
constexpr auto prefs=L"Software\\DragonPet";
constexpr auto run=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto value=L"DragonPet.Link";
constexpr auto owner=L"Local\\DragonPet.Follow.1";
static std::wstring path(){
    wchar_t buf[32768];auto n=GetModuleFileNameW(nullptr,buf,32768);
    return n&&n<32768?std::wstring(buf,n):L"";
}
static std::wstring command(bool watcher){
    return L"\""+path()+(watcher?L"\" --watch":L"\" --linked");
}
bool linked(){
    wchar_t buf[1024]{};DWORD n=sizeof buf;
    return RegGetValueW(HKEY_CURRENT_USER,run,value,RRF_RT_REG_SZ,nullptr,buf,&n)==ERROR_SUCCESS
        && !_wcsicmp(command(true).c_str(),buf);
}
bool physics(){
    DWORD v=1,n=sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER,prefs,L"Inertia",RRF_RT_REG_DWORD,nullptr,&v,&n)!=0 || v!=0;
}
bool savePhysics(bool on){
    DWORD v=on?1:0;
    return RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Inertia",REG_DWORD,&v,sizeof v)==0;
}
int zoomPercent(){
    DWORD v=0,n=sizeof v;
    if(RegGetValueW(HKEY_CURRENT_USER,prefs,L"Zoom",RRF_RT_REG_DWORD,nullptr,&v,&n)!=0)
        return layout::defaultZoom;
    return layout::savedZoom(v);
}
bool saveZoom(int percent){
    DWORD v=layout::savedZoom(percent);
    return RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Zoom",REG_DWORD,&v,sizeof v)==0;
}
int rate(){
    DWORD v=0,n=sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER,prefs,L"FPS",RRF_RT_REG_DWORD,nullptr,&v,&n)==0 && v==60?60:30;
}
bool saveRate(int fps){
    return RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"FPS",REG_DWORD,&fps,sizeof fps)==0;
}
static bool launch(bool watcher){
    auto cmd=command(watcher);
    STARTUPINFOW si{};si.cb=sizeof si; PROCESS_INFORMATION pi{};
    if(!CreateProcessW(path().c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return false;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;
}
bool ensureWatch(){
    HANDLE other=OpenMutexW(SYNCHRONIZE,FALSE,owner);
    if(other){CloseHandle(other);return true;}
    return launch(true);
}
bool toggleLink(){
    if(linked())return RegDeleteKeyValueW(HKEY_CURRENT_USER,run,value)==0;
    auto cmd=command(true);
    if(cmd.size()>=260 || path().empty())return false;
    if(RegSetKeyValueW(HKEY_CURRENT_USER,run,value,REG_SZ,cmd.c_str(),DWORD((cmd.size()+1)*sizeof(wchar_t))))return false;
    if(ensureWatch())return true;
    RegDeleteKeyValueW(HKEY_CURRENT_USER,run,value);return false;
}
// A console-only Codex CLI must not keep the desktop pet alive.
static bool desktop(DWORD pid){
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!p)return true;
    wchar_t file[4096]; DWORD size=4096;
    bool ok=QueryFullProcessImageNameW(p,0,file,&size)!=0;CloseHandle(p);
    if(!ok)return true;
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return true;
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 pe{};DWORD n=0;
    ok=ReadFile(h,&dos,sizeof dos,&n,nullptr)&&n==sizeof dos&&dos.e_magic==IMAGE_DOS_SIGNATURE&&dos.e_lfanew>0&&
        SetFilePointer(h,dos.e_lfanew,nullptr,FILE_BEGIN)!=INVALID_SET_FILE_POINTER&&
        ReadFile(h,&pe,sizeof pe,&n,nullptr)&&n==sizeof pe&&pe.Signature==IMAGE_NT_SIGNATURE;
    CloseHandle(h);
    return !ok||pe.OptionalHeader.Subsystem!=IMAGE_SUBSYSTEM_WINDOWS_CUI;
}
static HANDLE running=nullptr;
static int clients(){
    if(running){
        DWORD result=WaitForSingleObject(running,0);
        if(result==WAIT_TIMEOUT)return 1;
        CloseHandle(running);running=nullptr;
    }
    DWORD session=0;
    if(!ProcessIdToSessionId(GetCurrentProcessId(),&session))return -1;
    HANDLE list=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(list==INVALID_HANDLE_VALUE)return -1;
    PROCESSENTRY32W e{};e.dwSize=sizeof e;int result=0;
    for(BOOL more=Process32FirstW(list,&e);;more=Process32NextW(list,&e)){
        if(!more){if(GetLastError()!=ERROR_NO_MORE_FILES)result=-1;break;}
        if(_wcsicmp(e.szExeFile,L"ChatGPT.exe")&&_wcsicmp(e.szExeFile,L"Codex.exe"))continue;
        DWORD sid=0;
        if(ProcessIdToSessionId(e.th32ProcessID,&sid)&&sid==session&&desktop(e.th32ProcessID)){
            running=OpenProcess(SYNCHRONIZE,FALSE,e.th32ProcessID);
            result=1;break;
        }
    }
    CloseHandle(list);return result;
}
int watch(){
    HANDLE lock=CreateMutexW(nullptr,FALSE,owner);
    if(!lock)return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(lock);return 0;}
    follow::Cycle cycle;
    while(linked()){
        HWND pet=FindWindowExW(HWND_MESSAGE,nullptr,channel,nullptr);
        auto action=cycle.step(clients(),pet!=nullptr);
        if(action==follow::Cycle::Launch&&!launch(false))cycle.seen=false;
        if(action==follow::Cycle::Close && linked())PostMessageW(pet,closeLinked,0,0);
        Sleep(1500);
    }
    if(running)CloseHandle(running);
    CloseHandle(lock);return 0;
}
}
