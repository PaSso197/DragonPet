// Owned tool window, independent of the pet's zoom. All coordinates in DIPs.
static HWND panel=nullptr;
static int unitDpi=96, fps=settings::rate(),actual=0;
static bool linked=false,physicsOn=settings::physics();
static int px(int n){return MulDiv(n,unitDpi,96);}
static void locatePanel(){
    if(!panel)return;
    if(!edit||!IsWindowVisible(petWnd)){ShowWindow(panel,SW_HIDE);return;}
    auto work=info(screen).rcWork;
    unitDpi=dpi(screen);
    int w=px(252),h=px(173),x=(box.l+box.r-w)/2,y=box.t-h-px(5);
    if(y<work.top)y=box.b+px(5);
    x=std::clamp(x,int(work.left),std::max(int(work.left),int(work.right)-w));
    y=std::clamp(y,int(work.top),std::max(int(work.top),int(work.bottom)-h));
    SetWindowPos(panel,HWND_TOPMOST,x,y,w,h,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    InvalidateRect(panel,nullptr,FALSE);
}
static LRESULT CALLBACK panelProc(HWND h,UINT m,WPARAM a,LPARAM b){
    if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(m==WM_CLOSE){if(edit)toggle();return 0;}
    if(m==WM_PAINT){
        PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
        auto font=CreateFontW(-px(14),0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
        auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);
        auto cell=[&](int x,int y,int w,int height,const wchar_t* str,int style=0){
            RECT rc{px(x),px(y),px(x+w),px(y+height)};
            auto bg=CreateSolidBrush(style==1?RGB(205,185,255):style==2?RGB(66,60,87):RGB(38,34,54));
            FillRect(dc,&rc,bg);DeleteObject(bg);
            SetTextColor(dc,style==1?RGB(39,31,59):RGB(245,240,255));
            DrawTextW(dc,str,-1,&rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        };
        cell(0,0,252,173,L"");
        std::wstring label=L"DragonPet   /   "+std::to_wstring(actual)+L" FPS";
        cell(4,3,178,29,label.c_str());cell(187,4,55,27,L"完成",2);
        cell(8,38,151,27,L"随客户端启动和退出");cell(164,38,78,27,linked?L"已开启":L"已关闭",linked?1:2);
        cell(8,73,66,27,L"帧率");cell(78,73,78,27,L"30 FPS",fps==30?1:2);cell(164,73,78,27,L"60 FPS",fps==60?1:2);
        cell(8,108,151,27,L"惯性物理");cell(164,108,78,27,physicsOn?L"已开启":L"已关闭",physicsOn?1:2);
        cell(10,142,110,25,L"位置复位",2);cell(130,142,112,25,L"退出桌宠",2);
        SelectObject(dc,old);DeleteObject(font);EndPaint(h,&ps);return 0;
    }
    if(m==WM_LBUTTONDOWN){
        int x=MulDiv(GET_X_LPARAM(b),96,unitDpi),y=MulDiv(GET_Y_LPARAM(b),96,unitDpi);
        if(y<33&&x>=187)toggle();
        else if(y>=38&&y<=65&&x>=164){
            if(!linked && MessageBoxW(h,L"开启后，当前用户登录时会运行轻量监听进程。ChatGPT 或 Codex 启动时显示桌宠，两个客户端都退出后关闭桌宠。关闭联动会移除登录项。是否开启？",L"客户端联动",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return 0;
            if(!settings::toggleLink())MessageBoxW(h,L"无法更新联动设置。请将程序放在固定的较短路径，检查登录项权限。",L"DragonPet",MB_ICONWARNING);
            linked=settings::linked();
        }else if(y>=73&&y<=100&&((x>=78&&x<156)||(x>=164&&x<242))){
            fps=x<160?30:60;
            if(!settings::saveRate(fps))MessageBoxW(h,L"本次已生效，无法保存设置。",L"DragonPet",MB_ICONWARNING);
        }else if(y>=108&&y<135&&x>=164&&x<242){
            physicsOn=!physicsOn;
            if(!settings::savePhysics(physicsOn))MessageBoxW(h,L"本次已生效，无法保存设置。",L"DragonPet",MB_ICONWARNING);
        }else if(y>=142&&y<167){
            if(x>=130)PostQuitMessage(0);
            else if(x>=10&&x<=120)reset();
        }
        InvalidateRect(h,nullptr,FALSE);return 0;
    }
    return DefWindowProcW(h,m,a,b);
}
