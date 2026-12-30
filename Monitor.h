#pragma once
#include "Signal.h"
#include <cstdint>
#include <map>
using Tick = std::uint64_t;
enum class Event : unsigned { Start=1, Stop, Interrupt };
struct Packet { Tick key; Event event; unsigned reserved; };
inline constexpr wchar_t channel[] = L"DragonPetProbe.Local.V02.700e1429";
int hookMain();
struct Tracker {
    struct Entry { Event event; Tick time; };
    std::map<Tick,Entry> turns;
    static constexpr Tick expiry = 15*60*1000; // 教学版：十五分钟无新证据，降为未知
    void update(Packet p, Tick now) {
        auto it = turns.find(p.key);
        if (it != turns.end() && it->second.event != Event::Start) return;
        if (turns.size() >= 256 && it == turns.end()) {
            // Reuse the oldest finished/expired slot before dropping a new turn.
            auto victim=turns.end();
            for(auto i=turns.begin();i!=turns.end();++i){
                if(i->second.event==Event::Start && now-i->second.time<expiry)continue;
                if(victim==turns.end() || i->second.time<victim->second.time)victim=i;
            }
            if(victim==turns.end())return;
            turns.erase(victim);
        }
        turns[p.key] = {p.event,now};
    }
    unsigned active(Tick now) {
        unsigned count=0;
        for (auto i=turns.begin(); i!=turns.end();) {
            auto age=now-i->second.time;
            if (age>=2*expiry) { i=turns.erase(i); continue; }
            if (i->second.event==Event::Start && age<expiry) ++count;
            ++i;
        }
        return count;
    }
};
// 一个窗口内多个动作按钮可能属于不同任务，保守返回未知。
inline PetState mergeState(PetState ui, unsigned count) {
    if (count>0) return PetState::Busy;
    return ui;
}
