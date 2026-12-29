#pragma once
#include <cmath>
#include "PetMachine.h"

namespace motion {
// 先只调这两个数。画布为 240 × 210，角度单位为度。
constexpr float breathHeight = 2.2f;
constexpr float headTilt = 2.6f;

struct Frame {
    float chestLift;
    float headLift;
    float angle;
};
// 身体底部钉在 207，脖子在 155。头只继承脖子的位置。
inline Frame sample(double seconds, Pose pose) {
    constexpr double tau=6.283185307179586;
    bool sleep=pose==Pose::Sleeping;
    double phase=seconds*tau/(sleep?6.0:4.0);
    float lift=breathHeight*float(0.5-0.5*std::cos(phase));
    float tilt=headTilt*float(std::sin(phase*0.5));
    if(sleep) tilt*=0.25f;
    if(pose==Pose::Busy) tilt*=0.4f;
    return {lift,lift,tilt};
}
struct Clock {
    double seconds=0;
    Tick last=0;
    void pause(){last=0;}
    void advance(Tick now){
        if(last && now>last && now-last<=300) seconds+=(now-last)/1000.0;
        last=now;
    }
};
}
