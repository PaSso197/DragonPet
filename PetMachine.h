#pragma once
#include "Monitor.h"

// View 是窗口情况，PetState 是这次看到的信号，Pose 是最终给动画的状态。
enum class View { None, Foreground, Background, Minimized, Hidden, Stale };
enum class Pose { Waiting, Sleeping, Idle, Ready, Busy, Finished };
inline const char* poseName(Pose p) {
    switch(p) {
    case Pose::Sleeping: return "SLEEPING";
    case Pose::Idle: return "IDLE";
    case Pose::Ready: return "READY";
    case Pose::Busy: return "BUSY";
    case Pose::Finished: return "FINISHED";
    default: return "WAITING";
    }
}
inline bool readable(View v) {
    return v==View::Foreground || v==View::Background;
}
inline unsigned delayMs(View v) {
    return v==View::Foreground ? 1200u : v==View::Background ? 4000u : 6000u;
}
enum class LinkState { Waiting, Chat, Code, Sync, Error, Hook };
inline LinkState connection(View view,Signal mode,PetState ui,bool failed,unsigned active){
    if(active)return LinkState::Hook;
    if(failed)return LinkState::Error;
    if(view==View::None)return LinkState::Waiting;
    if(view==View::Hidden || view==View::Minimized || view==View::Stale ||
       (view==View::Background && mode!=Signal::Codex))return LinkState::Sync;
    if(ui==PetState::Unknown)return LinkState::Error;
    if(mode==Signal::ChatGPT)return LinkState::Chat;
    if(mode==Signal::Codex)return LinkState::Code;
    return LinkState::Error;
}
struct PetMachine {
    // 全部时间单位为毫秒。只在收到新样本时更新记忆。
    static constexpr Tick grace=3500, away=30000, finish=1600;
    Tick pid=0, window=0, lastGood=0, finishedAt=0;
    Signal mode=Signal::Unknown;
    Pose saved=Pose::Waiting;
    bool disconnected=false;

    void accept(Tick now, Tick process, Tick handle, View view, Signal next, PetState ui) {
        if (view==View::None) { *this=PetMachine{}; saved=Pose::Sleeping; return; }
        if (view==View::Stale) { disconnected=true; return; }
        if (process!=pid || handle!=window ||
            (next!=Signal::Unknown && mode!=Signal::Unknown && next!=mode)) {
            *this=PetMachine{};
            pid=process; window=handle;
        }
        if (next!=Signal::Unknown) mode=next;
        if (!readable(view)) { disconnected=true; return; }
        if (ui==PetState::Unknown) return;
        // 只对连续观测到的忙碌转空闲播放收尾。恢复、换模式都直接同步。
        if (ui==PetState::Idle && saved==Pose::Busy && !disconnected &&
            now-lastGood<=6500 && next!=Signal::Unknown) {
            finishedAt=now;
        } else if (ui!=PetState::Idle || disconnected) finishedAt=0;
        saved=ui==PetState::Busy ? Pose::Busy :
              ui==PetState::Ready ? Pose::Ready : Pose::Idle;
        lastGood=now;
        disconnected=false;
    }
    Pose display(Tick now, View view, PetState ui, unsigned active) const {
        if (active) return Pose::Busy;
        if (view==View::None) return Pose::Sleeping;
        if (view==View::Stale || !lastGood) return Pose::Waiting;
        if (!readable(view))
            return now-lastGood>=away ? Pose::Waiting : saved;
        if (ui==PetState::Unknown)
            return disconnected || now-lastGood>=grace ? Pose::Waiting : saved;
        if (finishedAt && now-finishedAt<finish) return Pose::Finished;
        return saved;
    }
};
