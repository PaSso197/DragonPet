#include "Mix.h"
#include <cassert>
#include <fstream>
#include <vector>
#include <iostream>
int main(){
    using namespace dragon;
    std::vector<PixelByte> tex(bytes);
    std::ifstream in("atlas.bin",std::ios::binary);
    if(!in.read((char*)tex.data(),bytes))return 1;
    int end=0;
    for(int i=1;i<=39;i++){assert(art[i].offset==end);end+=art[i].pw*art[i].ph*4;}
    assert(end==bytes);
    Mixer m;
    m.step(Think,.2);double before=m.w[Think];
    m.step(Work,0);assert(before==m.w[Think]);m.step(Work,.5);assert(m.w[Work]==1);
    for(int size:{96,192,288,384,480,576}){
        std::vector<PixelByte> frame(size*size*7/8*4);
        Canvas c{frame.data(),tex.data(),size,size*7/8};
        for(int i=0;i<150;i++){
            m.step(Action((i/7)%Count),.05);
            double sum=0;for(auto a:m.w){assert(a>=0&&a<=1);sum+=a;}assert(fabs(sum-1)<1e-6);
            c.render(m,i*.05,(i%11)/10.);
            for(size_t j=0;j<frame.size();j+=4)for(int k=0;k<3;k++)assert(frame[j+k]<=frame[j+3]);
        }
    }
    std::cout<<"39 sprites, interrupted blends and 900 frames OK\n";
}
