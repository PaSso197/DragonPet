constexpr UINT trayEvent=WM_APP+103;
static bool tray(HWND w,bool add){
    NOTIFYICONDATAW n{};n.cbSize=sizeof n;n.hWnd=w;n.uID=1;
    n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;n.uCallbackMessage=trayEvent;
    n.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(402));
    if(!n.hIcon)n.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    lstrcpynW(n.szTip,L"DragonPet · 双击编辑 · 右键菜单",128);
    if(Shell_NotifyIconW(add?NIM_ADD:NIM_DELETE,&n))return true;
    return add && Shell_NotifyIconW(NIM_MODIFY,&n);
}
static void ensureTray(HWND w){
    if(tray(w,true))KillTimer(w,23);
    else SetTimer(w,23,3000,nullptr);
}
static void trayMenu(HWND w){
    auto menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING,1,L"编辑与设置    Ctrl+Shift+F6");
    AppendMenuW(menu,MF_STRING,2,L"位置和大小复位");
    if(settings::linked())AppendMenuW(menu,MF_STRING,4,L"关闭客户端联动");
    AppendMenuW(menu,MF_STRING,5,L"演示开关");
    AppendMenuW(menu,MF_STRING,6,L"暂停或继续动画");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,3,L"退出桌宠    Ctrl+Shift+F9");
    POINT p{};GetCursorPos(&p);SetForegroundWindow(w);
    int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,w,nullptr);
    PostMessageW(w,WM_NULL,0,0);DestroyMenu(menu);
    if(id==1)overlay::toggle();
    if(id==2)overlay::reset();
    if(id==5)overlay::toggleDemo();
    if(id==6)overlay::toggleMotion();
    if(id==3)PostQuitMessage(0);
    if(id==4&&settings::linked()){
        if(!settings::toggleLink())MessageBoxW(nullptr,L"无法关闭联动",L"DragonPet",MB_ICONWARNING);
        overlay::refreshPanel();
    }
}
