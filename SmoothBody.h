#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace smoothBody {
// 以像素中心计算采样位置。身体底边 207，颈部 155，两点相距 52。
inline double sourceY(int y,int height,double lift) {
    const double pivot=207.0*height/210.0;
    return pivot+(y+0.5-pivot)/(1.0+lift/52.0)-0.5;
}
// 输入和输出均为预乘透明度 BGRA。每行只计算一次比例，颜色和透明度同步混合。
inline void render(const unsigned char* src,unsigned char* dst,int width,int height,double lift) {
    const int stride=width*4;
    for(int y=0;y<height;++y){
        double row=std::clamp(sourceY(y,height,lift),0.0,double(height-1));
        int top=int(row);
        int b=int((row-top)*256.0+0.5);
        auto first=src+top*stride;
        auto out=dst+y*stride;
        if(!b || top==height-1){std::memcpy(out,first,stride);continue;}
        auto next=first+stride;
        for(int i=0;i<stride;++i)
            out[i]=static_cast<unsigned char>((first[i]*(256-b)+next[i]*b+128)>>8);
    }
}
}
