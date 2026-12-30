#pragma once
#include "Atlas.h"
#include "Inertia.h"
#include "Tail.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace dragon {
enum Action{Idle,Ready,Think,Work,Done,Sleep,Count};
inline Action demo(double t){
    t=std::fmod(t,16.);
    return t<2?Idle:t<3.5?Ready:t<7?Think:t<11?Work:t<12.6?Done:t<15.2?Sleep:Idle;
}
struct Mixer {
    double w[Count]={1},from[Count]={1},age=1;
    Action goal=Idle;
    // Save the current mixture on interruption, even mid-transition.
    void step(Action next,double dt){
        if(next!=goal){std::copy(w,w+Count,from);age=0;goal=next;}
        age+=dt;
        double u=std::clamp(age/(next==Sleep?.78:.48),0.,1.);
        u=u*u*(3-2*u);
        for(int i=0;i<Count;i++)w[i]=from[i]*(1-u)+(next==i?u:0);
    }
};
struct Bone {
    double a=1,b=0,c=0,d=1,x=0,y=0;
    Bone child(double px,double py,double dx=0,double dy=0,double angle=0,double sx=1,double sy=1)const{
        double r=angle*.01745329252,s=sin(r),k=cos(r);
        Bone n{(a*k+c*s)*sx,(b*k+d*s)*sx,(c*k-a*s)*sy,(d*k-b*s)*sy};
        n.x=x+a*(px+dx)+c*(py+dy)-n.a*px-n.c*py;
        n.y=y+b*(px+dx)+d*(py+dy)-n.b*px-n.d*py;return n;
    }
};
using PixelByte=unsigned char;
struct Canvas {
    PixelByte* dst;const PixelByte* atlas;int width,height;
    // Inverse sample premultiplied BGRA at pixel centres. No temporary bitmaps.
    void draw(int id,Bone m,double alpha=1){
        if(alpha<.002)return;
        auto z=art[id];auto src=atlas+z.offset;
        double cx=m.x+m.a*(z.x+.5*z.w)+m.c*(z.y+.5*z.h);
        double cy=m.y+m.b*(z.x+.5*z.w)+m.d*(z.y+.5*z.h);
        double rx=.5*(fabs(m.a)*z.w+fabs(m.c)*z.h)+2,ry=.5*(fabs(m.b)*z.w+fabs(m.d)*z.h)+2;
        double det=m.a*m.d-m.b*m.c;if(det<1e-10)return;
        double du=m.d*z.pw/(z.w*det),dv=-m.b*z.ph/(z.h*det);
        int l=std::max(0,int(cx-rx)),r=std::min(width,int(cx+rx+1));
        if(l>=r)return;
        int firstRow=std::max(0,int(cy-ry));
        // Rear hair only translates and scales. Clip its crown behind the bangs
        // in model coordinates, keeping the original sampling grid below it.
        if(id==2) firstRow=std::max(firstRow,int(m.y+m.d*350));
        for(int y=firstRow;y<std::min(height,int(cy+ry+1));y++){
            double u=(l+.5-cx)*du-(y+.5-cy)*m.c*z.pw/(z.w*det)+.5*(z.pw-1);
            double v=(l+.5-cx)*dv+(y+.5-cy)*m.a*z.ph/(z.h*det)+.5*(z.ph-1);
            span(z,src,alpha,y,l,r,u,v,du,dv);
        }
    }
    void span(const Sprite& z,const PixelByte* src,double alpha,int y,int l,int r,
              double u,double v,double du,double dv){
            PixelByte* out=dst+4*(y*width+l);
            for(int x=l;x<r;x++,out+=4,u+=du,v+=dv){
                if(u<=-1||v<=-1||u>=z.pw||v>=z.ph)continue;
                int i=u<0?-1:int(u),j=v<0?-1:int(v),fx=int((u-i)*256),fy=int((v-j)*256);
                // Common case: four in-bounds samples, no whole-layer fade.
                // Interpolate two channels in parallel in separate 32-bit lanes.
                if(alpha==1 && i>=0 && j>=0 && i+1<z.pw && j+1<z.ph){
                    auto top=src+4*(j*z.pw+i),bottom=top+4*z.pw;
                    if(!(top[3]|top[7]|bottom[3]|bottom[7]))continue;
                    const int aa=(256-fx)*(256-fy),ab=fx*(256-fy);
                    const int ba=(256-fx)*fy,bb=fx*fy;
                    auto pair=[](const PixelByte* q){
                        return (std::uint64_t(q[2])<<32)|q[0];
                    };
                    auto sample=[&](int n){
                        return (pair(top+n)*aa+pair(top+4+n)*ab+
                                pair(bottom+n)*ba+pair(bottom+4+n)*bb+
                                0x800000008000ULL)>>16;
                    };
                    auto ga=sample(1);
                    int a=int(ga>>32);
                    if(!a)continue;
                    auto br=sample(0);
                    if(a==255){
                        out[0]=PixelByte(br);out[1]=PixelByte(ga);
                        out[2]=PixelByte(br>>32);out[3]=255;
                    }else{
                        int inv=255-a;
                        out[0]=PixelByte(PixelByte(br)+(out[0]*inv+127)/255);
                        out[1]=PixelByte(PixelByte(ga)+(out[1]*inv+127)/255);
                        out[2]=PixelByte((br>>32)+(out[2]*inv+127)/255);
                        out[3]=PixelByte(a+(out[3]*inv+127)/255);
                    }
                    continue;
                }
                int p[4]={};
                for(int yy=0;yy<2;yy++)for(int xx=0;xx<2;xx++){
                    if(i+xx<0||j+yy<0||i+xx>=z.pw||j+yy>=z.ph)continue;
                    auto q=src+4*((j+yy)*z.pw+i+xx);
                    int weight=(xx?fx:256-fx)*(yy?fy:256-fy);
                    for(int k=0;k<4;k++)p[k]+=weight*q[k];
                }
                int a=int(p[3]*alpha/65536+.5);
                if(!a)continue;
                for(int k=0;k<3;k++)out[k]=PixelByte(std::min(255,int(p[k]*alpha/65536+.5)+(out[k]*(255-a)+127)/255));
                out[3]=PixelByte(a+(out[3]*(255-a)+127)/255);
            }
    }
    // Triangle scan conversion. Shared edges use the same low-to-high
    // ordering and half-open intervals so adjacent bones never double blend.
    void tailTriangle(Tail::Vertex a,Tail::Vertex b,Tail::Vertex c){
        if(a.y>b.y)std::swap(a,b);
        if(b.y>c.y)std::swap(b,c);
        if(a.y>b.y)std::swap(a,b);
        auto first=[](double v){return int(std::ceil(v-.5));};
        auto edge=[](Tail::Vertex p,Tail::Vertex q,double y){
            double f=(y-p.y)/(q.y-p.y);
            return Tail::Vertex{p.x+f*(q.x-p.x),y,p.u+f*(q.u-p.u),p.v+f*(q.v-p.v)};
        };
        for(int y=std::max(0,first(a.y));y<std::min(height,first(c.y));++y){
            double py=y+.5;
            auto p=edge(a,c,py),q=py<b.y?edge(a,b,py):edge(b,c,py);
            if(p.x>q.x)std::swap(p,q);
            int l=std::max(0,first(p.x)),r=std::min(width,first(q.x));
            if(l>=r)continue;
            double du=(q.u-p.u)/(q.x-p.x),dv=(q.v-p.v)/(q.x-p.x);
            span(art[1],atlas+art[1].offset,1,y,l,r,p.u+(l+.5-p.x)*du,p.v+(l+.5-p.x)*dv,du,dv);
        }
    }
    void drawTail(Tail tail,Bone root){
        auto z=art[1];
        for(auto& row:tail.strip){
            for(auto v:{&row.left,&row.right}){
                v->x=root.x+root.a*v->x;v->y=root.y+root.d*v->y;
                v->u=(v->u-z.x)*z.pw/z.w-.5;v->v=(v->v-z.y)*z.ph/z.h-.5;
            }
        }
        for(int i=1;i<Tail::count;i++){
            auto p=tail.strip[i-1],q=tail.strip[i];
            tailTriangle(p.left,p.right,q.right);
            tailTriangle(p.left,q.right,q.left);
        }
    }
    void render(const Mixer& mix,double t,double open,Inertia* physics=nullptr,double dt=0,bool enabled=true){
        std::memset(dst,0,width*height*4);
        auto w=mix.w;double s=w[Sleep],k=w[Work],q=w[Think],f=w[Done],r=w[Ready];
        double zoom=std::min(width/1470.,height/1240.);
        Bone root{zoom,0,0,zoom,(width-1460*zoom)/2,height-1203*zoom};
        double breath=(.5-.5*cos(t*1.84))*(14-6*s),beat=sin(t*17);
        Bone body=root.child(670,1170,0,0,0,1,1+breath/405);
        Drive d{1.5*sin(t*1.35)-6*q+4*s+2*r+2*f,60*s+25*k-20*r-26*f-breath+4*beat*k,
                4*sin(2.7*t),3*sin(t*2-.5),3*sin(t*2-.5+1),
                (7-5*s)*sin(t*3.1)+5*f-8*s,5*sin(t*2.5),2+4*sin(t*1.56)};
        Offset a=physics?physics->step(d,dt,enabled):Offset{};
        Bone head=root.child(670,755,-32*q+12*s,d.drop,d.tilt);
        if(a.flex>0)drawTail(Tail(t,s,k,q,d.tail,a.tail,a.flex),root);
        else draw(1,root.child(1050,1080,0,0,d.tail));
        draw(2,root.child(670,1170,a.rearX,0,0,1,1+breath/1000));
        draw(3,body.child(477,927,0,0,d.flap+a.wingL));
        draw(4,body.child(863,927,0,0,-d.flap+a.wingR));
        draw(5,body);
        for(int i=0;i<2;i++)draw(6+i,head.child(420+i*500,670,0,0,i?d.right+a.curlR:d.left+a.curlL));
        draw(9,root);if(q<=.47)draw(8,root.child(490,1174,30*q,0,5*q,1,1+.51*q));
        for(int i=12;i<=15;i++)draw(i,head);
        double eye=(1-s)*open*(1-.18*q-.11*k+.06*r);
        for(int i=0;i<2;i++){
            int x=521+298*i;
            if(eye<.24)draw(30+i,head);
            else if(eye<.63)draw(36+i,head.child(x,680,0,0,0,1,eye/.52));
            else draw(16+i,head.child(x,680,0,0,0,1,eye));
            draw(18+i,head.child(x,520,0,-20*r-12*f+14*s+12*k+(i?18:-20)*q,(i?-1:1)*(10*k-8*s)+11*q));
        }
        draw(s>.5?35:q+k>.48?34:r+f>.5?33:32,head);
        draw(20,head);draw(21,head.child(670,197,0,0,d.tuft+a.tuft));
        draw(22,head.child(961,489,0,0,d.pendant+a.pendant));draw(23,head);

        // Route the wrist through one point; switch hand drawings only at the joint.
        draw(24,root.child(670,1178,0,173*(1-k)),k);
        for(int i=0;i<2;i++){
            double b=(i?-beat:beat),think=i?0:q;
            double x=(i?874:466)+(i?-79:79)*k+91*think;
            double y=1146-(109-21*b)*k-(330+breath)*think;
            if(think>.47)draw(27,root.child(563,802,x-563,y-802,-6*think));
            else if(k>.44){
                auto hand=root.child(544+251*i,1032,x-(544+251*i),y-1032,b*3);
                draw(25+i,hand);draw(38+i,hand);
            }else draw(10+i,root.child(466+408*i,1146,x-(466+408*i),y-1146));
        }
        if(q>.47)draw(8,root.child(490,1174,30*q,0,5*q,1,1+.51*q));
        draw(28,root.child(114,359,-16,-35-breath,t*240),q);
        for(int i=0;i<3;i++){
            double u=fmod(t*.55+i/3.,1.),size=.65+.74*u;
            draw(29,root.child(1145,378,50+138*u,54-342*u,10*sin(u*6),size,size),s*sin(u*3.14159265));
        }
    }
};
}
