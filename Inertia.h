#pragma once
#include <algorithm>
#include <cmath>

namespace dragon {
// The original pose stays authoritative. Only the difference between a
// spring and its moving target reaches the renderer. Units are degrees,
// except rearX (model pixels). Tail stages drive one existing sprite.
struct Offset {
    double tuft=0, curlL=0, curlR=0, rearX=0, wingL=0, wingR=0, pendant=0, tail=0, flex=0;
};
struct Drive {
    double tilt, drop, tuft, left, right, flap, pendant, tail;
};
class Inertia {
    struct Spring {
        double value=0,velocity=0;
        void advance(double target,double omega,double damping,double dt){
            velocity+=(omega*omega*(target-value)-2*damping*omega*velocity)*dt;
            value+=velocity*dt;
        }
    };
    Spring nodes[10]{};
    double previous[8]{}, blend=0;
    bool active=false;
public:
    void reset(){*this=Inertia{};}
    Offset step(const Drive& d,double dt,bool enabled){
        if(!enabled&&!active)return {};
        const double target[]={
            d.tuft+1.3*d.tilt+.09*d.drop,
            d.left+d.tilt+.065*d.drop, d.right+d.tilt-.065*d.drop,
            1.8*d.tilt, d.flap, -d.flap, d.pendant+d.tilt, d.tail
        };
        if(!active || dt<0 || dt>.15 || !std::isfinite(dt)){
            reset();
            if(enabled){
                active=true;
                for(int i=0;i<8;i++)nodes[i].value=previous[i]=target[i];
                nodes[8].value=nodes[9].value=d.tail;
            }
            return {};
        }
        blend=std::clamp(blend+(enabled?dt:-dt)/.18,0.,1.);
        if(!enabled && blend==0){reset();return {};}
        // Interpolate the drive over substeps of at most 1/120 second.
        constexpr double speed[]={15,12,12,10,13,13,11,16,15,14};
        constexpr double damping[]={.46,.59,.59,.76,.52,.52,.46,.64,.64,.64};
        int n=int(std::ceil(dt*120));
        for(int j=1;j<=n;j++){
            for(int i=0;i<10;i++){
                double goal=i<8?previous[i]+(target[i]-previous[i])*j/n:nodes[i-1].value;
                nodes[i].advance(goal,speed[i],damping[i],dt/n);
            }
        }
        for(int i=0;i<8;i++)previous[i]=target[i];
        double gain=blend*blend*(3-2*blend);
        auto lag=[&](int i,double limit){
            double delta=nodes[i].value-target[std::min(i,7)];
            return gain*std::clamp(delta,-limit,limit);
        };
        return {lag(0,6),lag(1,4),lag(2,4),lag(3,5),lag(4,3),lag(5,3),
                lag(6,6),lag(9,3),gain};
    }
};
}
