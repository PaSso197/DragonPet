#include "Mix.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
using namespace dragon;
static double area(Tail::Vertex a,Tail::Vertex b,Tail::Vertex c){
    return (b.y-a.y)*(c.x-a.x)-(b.x-a.x)*(c.y-a.y);
}
static double length(Tail::Vertex a,Tail::Vertex b){
    return std::hypot(a.x-b.x,a.y-b.y);
}
int main(){
    double right=0,tip=0,full=0;
    Inertia physics;
    for(int i=0;i<36000;i++){
        double t=i/60.,base=2+4*sin(1.56*t);
        Drive d{}; d.tail=base;
        auto offset=physics.step(d,1./60,i%503<480);
        Tail tail(t,i%3==1,i%3==0,i%3==2,base,offset.tail,offset.flex);
        for(int j=1;j<Tail::count;j++){
            auto p=tail.strip[j-1],q=tail.strip[j];
            assert(area(p.left,p.right,q.right)>0);
            assert(area(p.left,q.right,q.left)>0);
            auto axis=[](Tail::Pair row,double x){
                auto a=row.left,b=row.right;
                double k=(x-a.u)/(b.u-a.u);
                return Tail::Vertex{a.x+k*(b.x-a.x),a.y+k*(b.y-a.y),x,a.v};
            };
            constexpr double xs[]={1150,1298,1316,1328,1336,1334,1334,1336,1345,1366,1395};
            auto a=axis(p,xs[j-1]),b=axis(q,xs[j]);
            assert(std::abs(length(a,b)-std::hypot(a.u-b.u,a.v-b.v))<1e-6);
            right=std::max(right,q.right.x);
            if(offset.flex==1)assert(q.right.x<1460);
            if(j==10){double c=(q.right.x-q.left.x)/140,s=(q.right.y-q.left.y)/140; double x=q.left.x+124*c-80*s;tip=std::max(tip,x);if(offset.flex==1)full=std::max(full,x);}
            assert(q.right.y<1203 && q.left.y<1203);
        }
    }
    std::cout<<"36000 poses, rightmost mesh edge "<<right<<" tip "<<tip<<" active "<<full<<std::endl;
    std::vector<PixelByte> tex(bytes),p(480*420*4),q(p.size());
    std::ifstream in("atlas.bin",std::ios::binary);
    if(!in.read((char*)tex.data(),bytes))return 1;
    Canvas a{p.data(),tex.data(),480,420},b{q.data(),tex.data(),480,420};
    Bone root{.327,0,0,.327,2,24};
    a.draw(1,root);
    b.drawTail(Tail(0,0,0,0,0,0,0),root);
    int maxDelta=0;
    for(size_t i=0;i<p.size();i++)maxDelta=std::max(maxDelta,std::abs(p[i]-q[i]));
    std::cout<<"Rest pose max channel difference "<<maxDelta<<std::endl;
    assert(maxDelta<=1);
}
