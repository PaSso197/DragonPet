#pragma once
#include <algorithm>
#include <cmath>
namespace dragon {
// Cross sections in atlas authoring coordinates. The first two span
// the broad hidden base. Keep the arrowhead on one rigid end bone.
struct Tail {
    struct Vertex { double x,y,u,v; };
    struct Pair { Vertex left,right; };
    static constexpr int count=11;
    Pair strip[count];
    Tail(double t,double sleep,double work,double think,double base,double lag,double gain){
        struct Section {double x,y,left,right;};
        constexpr Section bind[count]={
            {1150,1132,995,1375},{1298,1000,995,1375},
            {1316,968,1230,1380},{1328,932,1240,1380},
            {1336,894,1270,1380},{1334,855,1270,1380},
            {1334,816,1280,1380},{1336,777,1280,1380},
            {1345,742,1290,1390},{1366,715,1300,1440},
            {1395,568,1300,1440}};
        const double wave=1.56*t+.24*sin(.83*t);
        const double amount=(1-.74*sleep)*(1+.12*work+.08*think);
        double oldAngle=0, x=1050,y=1080, bx=x,by=y;
        for(int i=0;i<count;i++){
            auto b=bind[i];
            // Delay increases towards the tip. An inward bias leaves room
            // for the return stroke at the right edge of the overlay.
            double u=i<2?0:(std::min(i,9)-1)/8.;
            double swing=(3+21*u)*sin(wave-3.95*u)
                        +5*u*u*sin(2*wave-5*u+.6);
            double angle=(base+gain*(-base-3-9*u+amount*swing)
                          +lag*(.35+.65*u))*.0174532925199433;
            double mid=i?(angle+oldAngle)*.5:angle;
            double c=cos(mid),s=sin(mid);
            x+=c*(b.x-bx)-s*(b.y-by);
            y+=s*(b.x-bx)+c*(b.y-by);
            bx=b.x;by=b.y;oldAngle=angle;
            auto vertex=[&](double edge){
                return Vertex{x+cos(angle)*(edge-bx),y+sin(angle)*(edge-bx),edge,by};
            };
            strip[i]={vertex(b.left),vertex(b.right)};
        }
    }
};
}
