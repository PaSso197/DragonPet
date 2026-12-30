#pragma once
#include <algorithm>
namespace layout {
struct Box { int l,t,r,b; };
inline constexpr int defaultZoom=150;
inline constexpr int maxZoom=300;
inline int savedZoom(unsigned v){
    return v>=50 && v<=maxZoom && v%10==0 ? int(v) : defaultZoom;
}
inline int zoom(int percent) {return std::clamp(percent,50,maxZoom);}
inline int px(int units,int dpi) {return (units*dpi+48)/96;}
inline Box place(Box work,int dpi,int scale,int x,int y,bool home) {
    int w=std::min({px(192*zoom(scale)/100,dpi),work.r-work.l,(work.b-work.t)*8/7});
    int h=w*7/8;
    if(home){x=work.r-w-px(12,dpi); y=work.b-h;}
    x=std::clamp(x,work.l,work.r-w);
    y=std::clamp(y,work.t,work.b-h);
    return {x,y,x+w,y+h};
}
inline bool covers(Box window,Box screen,bool framedMax) {
    return !framedMax && window.l<=screen.l+1 && window.t<=screen.t+1 &&
        window.r>=screen.r-1 && window.b>=screen.b-1;
}
}
