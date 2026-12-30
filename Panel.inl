// Owned tool window, independent of the pet's zoom. All coordinates in DIPs.
static HWND panel=nullptr;
static int unitDpi=96, fps=settings::rate(),actual=0;
static bool linked=false,physicsOn=settings::physics();
static LinkState linkStatus=LinkState::Waiting;
void connectionStatus(LinkState status){
    if(linkStatus==status)return;
    linkStatus=status;
    if(edit && panel)InvalidateRect(panel,nullptr,FALSE);
}
static const wchar_t* statusLabel(){
    switch(linkStatus){
    case LinkState::Chat:return L"ChatGPT 已连接";
    case LinkState::Code:return L"Codex 已连接";
    case LinkState::Error:return L"识别异常 · 检查客户端";
    case LinkState::Sync:return L"等待窗口同步";
    case LinkState::Hook:return L"Codex 任务信号";
    default:return L"等待客户端";
    }
}
static int px(int n){return MulDiv(n,unitDpi,96);}
static void locatePanel(){
    if(!panel)return;
    if(!edit||!IsWindowVisible(petWnd)){ShowWindow(panel,SW_HIDE);return;}
    auto work=info(screen).rcWork;
    unitDpi=dpi(screen);
    int w=px(252),h=px(239),x=(box.l+box.r-w)/2,y=box.t-h-px(5);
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
        cell(0,0,252,239,L"");
        std::wstring label=L"DragonPet   /   "+std::to_wstring(actual)+L" FPS";
        cell(4,3,178,29,label.c_str());cell(187,4,55,27,L"完成",2);
        cell(8,38,151,27,L"随客户端启动和退出");cell(164,38,78,27,linked?L"已开启":L"已关闭",linked?1:2);
        cell(8,73,66,27,L"帧率");cell(78,73,78,27,L"30 FPS",fps==30?1:2);cell(164,73,78,27,L"60 FPS",fps==60?1:2);
        cell(8,108,151,27,L"惯性物理");cell(164,108,78,27,physicsOn?L"已开启":L"已关闭",physicsOn?1:2);
        cell(10,142,110,25,L"位置复位",2);cell(130,142,112,25,L"退出桌宠",2);
        cell(10,174,110,25,L"恢复默认",2);cell(130,174,112,25,L"关于",2);
        cell(8,205,162,27,statusLabel(),2);
        cell(174,205,68,27,(std::to_wstring(percent)+L"%").c_str());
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
            if(x>=130&&x<242)PostQuitMessage(0);
            else if(x>=10&&x<=120)reset();
        }else if(y>=174&&y<199&&x>=130&&x<242){
            constexpr auto feedback=L"https://github.com/PaSso197/DragonPet-Feedback/issues/new/choose";
            if(MessageBoxW(h,L"DragonPet 1.0.0 RC1 · 修订 2  /  PaSso197\n独立开发，非 OpenAI 官方产品。\n\n仅支持 Windows 11 x64 上的 ChatGPT 和 Codex 桌面客户端，暂不支持网页端和 macOS。后台状态可能延迟，请切回客户端同步。\n\n是否用浏览器打开 GitHub 反馈页？反馈公开可见，请隐去聊天和个人信息。程序不会自动提交数据。",L"关于 DragonPet · 问题反馈",MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION)==IDYES){
                auto result=ShellExecuteW(h,L"open",feedback,nullptr,nullptr,SW_SHOWNORMAL);
                if(reinterpret_cast<INT_PTR>(result)<=32)
                    MessageBoxW(h,feedback,L"浏览器未打开，请手动访问",MB_OK|MB_ICONWARNING);
            }
        }else if(y>=174&&y<199&&x>=10&&x<120){
            if(MessageBoxW(h,L"恢复 150% 缩放、主屏右下角、30 FPS 和惯性物理，并关闭本程序的客户端联动？",L"恢复默认设置",MB_OKCANCEL|MB_DEFBUTTON2)!=IDOK)return 0;
            fps=30;physicsOn=true;
            bool ok=settings::saveRate(fps);
            if(!settings::savePhysics(true))ok=false;
            if(settings::linked()&&!settings::toggleLink())ok=false;
            linked=settings::linked();
            reset();
            if(!ok)MessageBoxW(h,L"部分设置未能保存，请检查联动状态和用户权限。",L"DragonPet",MB_ICONWARNING);
        }
        InvalidateRect(h,nullptr,FALSE);return 0;
    }
    return DefWindowProcW(h,m,a,b);
}
