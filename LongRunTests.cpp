// Accelerated model time, not an 8-hour Windows soak test.
#include "Mix.h"
#include "PetMachine.h"
#include <cassert>
#include <vector>
#include <fstream>
#include <iostream>
using namespace dragon;
int main(){
    std::vector<PixelByte> atlas(bytes),pixels(288*252*4);
    if(!std::ifstream("atlas.bin",std::ios::binary).read((char*)atlas.data(),bytes))return 1;
    Canvas canvas{pixels.data(),atlas.data(),288,252};
    Mixer mixer;
    Inertia inertia;
    Tracker tracker;
    unsigned frames=0,draws=0;
    for(int sec=0;sec<8*3600;++sec){
        int rate=(sec/60)%2?60:30;
        bool enabled=sec%61<55;
        if(sec%257==0)inertia.reset();
        Tick ms=Tick(sec)*1000;
        tracker.update({Tick(sec/2),sec%2?Event::Stop:Event::Start,0},ms);
        if(tracker.active(ms)!=unsigned(sec%2==0)){std::cerr<<"failed at second "<<sec<<" size "<<tracker.turns.size()<<" active "<<tracker.active(ms)<<"\n";return 2;}
        assert(tracker.turns.size()<=256);
        for(int i=0;i<rate;i++){
            double t=sec+double(i)/rate,dt=1./rate;
            mixer.step(demo(t),dt);
            ++frames;
            if(sec%10==0 && !i){
                canvas.render(mixer,t,1,&inertia,dt,enabled);
                ++draws;
            }else{
                auto a=inertia.step({6*sin(t),60*cos(t),4*sin(t),2,-2,7*sin(t*3),5,2+4*sin(t*1.56)},dt,enabled);
                Tail tail(t,mixer.w[Sleep],mixer.w[Work],mixer.w[Think],2,a.tail,a.flex);
                for(auto &row:tail.strip)assert(std::isfinite(row.right.x)&&std::isfinite(row.left.y));
            }
        }
    }
    std::cout<<frames<<" simulation ticks, "<<draws<<" sampled renders OK\n";
}
