// Phase-locked, one-shot timer. Skip missed deadlines rather than drawing catch-up frames.
void runLoop(){
    using namespace std::chrono;
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,0x2,TIMER_ALL_ACCESS);
    if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
    auto now=steady_clock::now(),next=now,measured=now;
    unsigned frames=0;
    int previous=0;
    for(;;){
        MSG msg{};
        for(int i=0;i<64&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++i){
            if(msg.message==WM_QUIT){if(timer)CloseHandle(timer);return;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        int hz=ticking&&!drag&&IsWindowVisible(petWnd)?fps:0;
        now=steady_clock::now();
        if(hz!=previous){previous=hz;next=measured=now;frames=0;actual=0;}
        if(!hz){
            if(timer)CancelWaitableTimer(timer);
            MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            continue;
        }
        if(now>=next){
            Tick ms=duration_cast<milliseconds>(now.time_since_epoch()).count();
            if(clock06.last && ms>clock06.last && ms-clock06.last<=300)
                eyelids.advance(unsigned(ms-clock06.last));
            clock06.advance(ms);
            if(paint()){++frames;dirty=false;}
            double elapsed=duration<double>(now-measured).count();
            if(elapsed>=1.0){
                actual=int(frames/elapsed+.5);frames=0;measured=now;
                if(edit)InvalidateRect(panel,nullptr,FALSE);
            }
            auto period=duration_cast<steady_clock::duration>(nanoseconds(1000000000/hz));
            auto finish=steady_clock::now();
            next+=period*(1+(finish-next)/period);
        }
        auto us=duration_cast<microseconds>(next-steady_clock::now()).count();
        if(us<=0)continue;
        LARGE_INTEGER due{};due.QuadPart=-10*us;
        if(timer&&SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))
            MsgWaitForMultipleObjectsEx(1,&timer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        else MsgWaitForMultipleObjectsEx(0,nullptr,DWORD((us+999)/1000),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
}
