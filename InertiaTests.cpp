#include "Mix.h"
#include <cassert>
#include <chrono>
#include <iostream>
#include <array>
#include <fstream>
#include <vector>
using namespace dragon;
using Values=std::array<double,8>;
static Values values(Offset a){
    return {a.tuft,a.curlL,a.curlR,a.rearX,a.wingL,a.wingR,a.pendant,a.tail};
}
static Drive drive(double t){
    return {6*sin(t*2),50*cos(t*3),4*sin(2.7*t),3*sin(t*2-.5),3*sin(t*2+.5),
            7*sin(t*3.1),5*sin(t*2.5),2+4*sin(t*1.56)};
}
int main(){
    Inertia slow,fast;
    Values peak{},limit{6,4,4,5,3,3,6,3};
    double error=0;
    for(int i=0;i<=960;i++){
        auto a=values(fast.step(drive(i/60.),1./60,true));
        if(i%2)continue;
        auto b=values(slow.step(drive(i/60.),1./30,true));
        for(int j=0;j<8;j++){
            assert(std::isfinite(a[j]) && std::abs(a[j])<=limit[j]);
            peak[j]=std::max(peak[j],std::abs(a[j]));
            error=std::max(error,std::abs(a[j]-b[j]));
        }
        assert(a[4]==-a[5]);
    }
    for(double p:peak)assert(p>.1);
    assert(error<.05);
    assert(values(fast.step(drive(3),10,true))==Values{});
    fast.reset();
    assert(values(fast.step(drive(2),.01,true))==Values{});
    std::vector<PixelByte> tex(bytes),p(288*252*4),q(p.size());
    std::ifstream in("atlas.bin",std::ios::binary);
    if(!in.read((char*)tex.data(),bytes))return 1;
    Canvas left{p.data(),tex.data(),288,252},right{q.data(),tex.data(),288,252};
    Mixer m;
    int changed=0;
    for(int i=0;i<480;i++){
        double t=i/30.;
        m.step(demo(t),1./30);
        left.render(m,t,1);
        right.render(m,t,1,&fast,1./30,i<390);
        if(i>=396)assert(p==q);
        if(i<390 && p!=q)++changed;
    }
    assert(changed>375);
    std::cout<<"Max 30/60 difference "<<error<<", changed "<<changed<<", storage "<<sizeof(Inertia)<<" bytes\n";
    constexpr int count=500000;
    volatile double sum=0;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<count;i++)sum+=fast.step(drive(i/60.),1./60,true).tail;
    double ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
    std::cout<<ns/count<<" ns/step including synthetic input, checksum "<<sum<<"\n";
}
