#pragma once
#include "PetMachine.h"
#include <random>
#include <algorithm>
namespace blink {
constexpr unsigned closeMs=80, holdMs=60, openMs=130;
constexpr unsigned duration=closeMs+holdMs+openMs;
inline bool allowed(Pose p){return p==Pose::Idle || p==Pose::Ready || p==Pose::Busy;}
// 眼睛开度从 1 到 0，再回到 1。左右眼目前同步。
struct Eyes { float left=1.f,right=1.f; };
inline float openness(unsigned age){
    if(age<closeMs)return 1.f-float(age)/closeMs;
    if(age<closeMs+holdMs)return 0.f;
    if(age>=duration)return 1.f;
    return float(age-closeMs-holdMs)/openMs;
}
inline int indexOf(float v){return int(std::clamp(v,0.f,1.f)*5.f+0.5f);}
struct Controller {
    std::minstd_rand rng{1};
    int wait=0;
    unsigned age=duration;
    bool repeat=false;
    Pose mode=Pose::Waiting;
    bool moving()const{return age<duration;}
    int gap(){
        return mode==Pose::Busy ? std::uniform_int_distribution<int>(4000,8000)(rng)
                                : std::uniform_int_distribution<int>(2000,6000)(rng);
    }
    void enter(Pose p){
        mode=p;
        repeat=false;age=duration;
        wait=allowed(p)?gap():0;
    }
    void trigger(){
        if(!allowed(mode))return;
        age=0; wait=0;
        repeat=std::uniform_int_distribution<int>(0,9)(rng)==0;
    }
    void advance(unsigned dt){
        if(!allowed(mode))return;
        if(!moving()){
            wait-=int(dt);
            if(wait>0)return;
            if(repeat){repeat=false;age=0;wait=0;}
            else trigger();
            return;
        }
        age+=dt;
        if(!moving())wait=repeat?150:gap();
    }
    Eyes eyes()const{
        float value=allowed(mode)?openness(age):0.f;
        return {value,value};
    }
};
}
