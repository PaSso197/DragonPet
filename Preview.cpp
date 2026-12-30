#include "Mix.h"
#include "Blink.h"
#include <fstream>
#include <vector>
#include <cassert>
#include <cstdio>
int main(){
    using namespace dragon;
    std::vector<PixelByte> tex(bytes),frame(480*420*4);
    std::ifstream in("atlas.bin",std::ios::binary);
    if(!in.read((char*)tex.data(),bytes))return 1;
    Canvas c{frame.data(),tex.data(),480,420}; Mixer m; Inertia physics;
    for(int i=0;i<480;i++){
        double t=i/30.;m.step(demo(t),1./30);
        double sum=0;for(auto a:m.w){assert(a>=0&&a<=1);sum+=a;}assert(fabs(sum-1)<1e-6);
        double eye=1;for(double at:{1.1,4.8,8.9,11.45})if(t>=at)eye=blink::openness(unsigned((t-at)*1000));
        c.render(m,t,eye,&physics,1./30);
        for(int j=0;j<480*420*4;j+=4)for(int k=0;k<3;k++)frame[j+k]+=((255-frame[j+3])*(k==0?54:k==1?34:38)+127)/255;
        std::fwrite(frame.data(),1,frame.size(),stdout);
    }
}
