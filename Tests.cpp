#include "SmoothBody.h"
#include "Layout.h"
#include "Motion.h"
#include "Blink.h"
#include "PetMachine.h"
#include "Diagnostic.h"
#include <iostream>
int main() {
    struct Case { const wchar_t* name; Signal expected; };
    Case tests[] = {{L"Codex",Signal::Codex},{L"ChatGPT",Signal::ChatGPT},
        {L"切换模式，当前模式：ChatGPT",Signal::ChatGPT},{L"切换模式，当前模式：Codex",Signal::Codex},
        {L"发送消息",Signal::Send},{L"停止生成",Signal::Stop},{L"Stop",Signal::Stop},
        {L"Send message",Signal::Send},{L"",Signal::Unknown},
        {L"如何停止生成",Signal::Unknown},{L"Stopwatch",Signal::Unknown},
        {L"发送失败",Signal::Unknown}};
    int n = 0;
    for (const auto& t : tests) {
        if (classify(t.name) != t.expected) return 1;
        ++n;
    }
    using P=PetState;
#define CHECK(expr) do { if (!(expr)) {std::cerr<<"FAIL line "<<__LINE__<<'\n'; return 2;} ++n; } while(false)
    CHECK(getPetState(Signal::Send,false)==P::Idle);
    CHECK(getPetState(Signal::Send,true)==P::Ready);
    CHECK(getPetState(Signal::Stop,true)==P::Busy);
    CHECK(getPetState(Signal::Stop,false)==P::Unknown);
    CHECK(getPetState(Signal::Unknown,true)==P::Unknown);
    CHECK(mergeState(P::Unknown,0)==P::Unknown);
    CHECK(mergeState(P::Idle,1)==P::Busy);
    CHECK(mergeState(P::Unknown,2)==P::Busy);
    Tracker full;
    for(Tick i=0;i<256;i++)full.update({i,Event::Start,0},i);
    full.update({300,Event::Start,0},300);
    CHECK(full.active(300)==256 && !full.turns.count(300));
    full.update({4,Event::Stop,0},301);
    full.update({300,Event::Start,0},302);
    CHECK(full.active(302)==256 && full.turns.count(300) && !full.turns.count(4));
    Tracker t;
    t.update({1,Event::Start,0},0);
    t.update({1,Event::Start,0},1);
    CHECK(t.active(2)==1);
    t.update({2,Event::Start,0},3);
    CHECK(t.active(4)==2);
    t.update({1,Event::Stop,0},5);
    CHECK(t.active(6)==1);
    t.update({2,Event::Interrupt,0},7);
    CHECK(t.active(8)==0);
    t.update({1,Event::Start,0},9);
    CHECK(t.active(10)==0);
    t.update({3,Event::Start,0},11);
    CHECK(t.active(11+Tracker::expiry)==0);
    CHECK(t.active(11+Tracker::expiry*2)==0 && t.turns.empty());
    CHECK(std::string_view(reasonFor(181,0,false,P::Unknown))=="NO_MATCH");
    CHECK(std::string_view(reasonFor(181,0,true,P::Unknown))=="READ_ERROR");
    CHECK(std::string_view(reasonFor(181,2,false,P::Unknown))=="MULTIPLE");
    CHECK(std::string_view(reasonFor(181,1,false,P::Ready))=="OK");
    CHECK(expired(9000,100));
    CHECK(!expired(8600,100));
    CHECK(expired(20,0));
    using S=Signal;
    CHECK(classify(L"开始语音")==S::Voice);
    CHECK(classify(L"听写")==S::Dictation);
    CHECK(classify(L"Switch mode, current mode: Codex")==S::Codex);
    CHECK(classify(L"Switch mode. Current mode: ChatGPT")==S::ChatGPT);
    CHECK(classify(L"Start voice mode")==S::Voice);
    CHECK(classify(L"Dictate")==S::Dictation);
    CHECK(classify(L"Switch mode, current mode: Codex tutorial")==S::Unknown);
    CHECK(classify(L"Start voice test")==S::Unknown);
    CHECK(connection(View::Foreground,S::ChatGPT,P::Ready,false,0)==LinkState::Chat);
    CHECK(connection(View::Background,S::ChatGPT,P::Busy,false,0)==LinkState::Sync);
    CHECK(connection(View::Background,S::Codex,P::Idle,false,0)==LinkState::Code);
    CHECK(connection(View::Minimized,S::Codex,P::Idle,false,0)==LinkState::Sync);
    CHECK(connection(View::Stale,S::Codex,P::Idle,false,0)==LinkState::Sync);
    CHECK(connection(View::None,S::Unknown,P::Unknown,false,0)==LinkState::Waiting);
    CHECK(connection(View::Foreground,S::Unknown,P::Busy,false,0)==LinkState::Error);
    CHECK(connection(View::Foreground,S::ChatGPT,P::Unknown,false,0)==LinkState::Error);
    CHECK(connection(View::None,S::Unknown,P::Unknown,true,0)==LinkState::Error);
    CHECK(connection(View::None,S::Unknown,P::Unknown,false,1)==LinkState::Hook);
    for(unsigned z:{0u,49u,51u,301u,0xffffffffu})CHECK(layout::savedZoom(z)==150);
    for(unsigned z=50;z<=300;z+=10)CHECK(layout::savedZoom(z)==int(z));
    for(int dpi:{96,120,144,168,192,240,288}){
        auto monitor=layout::place({-3840,-2160,0,0},dpi,300,-9999,800,false);
        CHECK(monitor.l>=-3840 && monitor.r<=0 && monitor.t>=-2160 && monitor.b<=0);
        auto back=layout::place({0,0,1280,680},96,300,monitor.l,monitor.t,false);
        CHECK(back.l>=0 && back.r<=1280 && back.t>=0 && back.b<=680);
    }
    CHECK(classify(L"开始语音教程")==S::Unknown);
    Actions a;
    a.add(S::Dictation,true);
    CHECK(a.decide(S::ChatGPT)==P::Unknown);
    a.add(S::Voice,true);
    CHECK(a.decide(S::ChatGPT)==P::Idle);
    CHECK(a.matches(S::ChatGPT)==1);
    CHECK(a.decide(S::Unknown)==P::Unknown);
    CHECK(a.decide(S::Codex)==P::Idle);
    CHECK(a.matches(S::Codex)==1);
    CHECK(a.matches(S::Unknown)==0);
    CHECK(Actions{}.decide(S::Codex)==P::Unknown);
    a.add(S::Stop,true);
    CHECK(a.decide(S::ChatGPT)==P::Busy);
    CHECK(a.decide(S::Codex)==P::Busy);
    a.add(S::Send,true);
    CHECK(a.decide(S::ChatGPT)==P::Unknown);
    Actions b;
    b.add(S::Send,true); b.add(S::Voice,true);
    CHECK(b.decide(S::ChatGPT)==P::Ready);
    CHECK(b.decide(S::Codex)==P::Ready);
    Actions c; c.add(S::Voice,false);
    CHECK(c.decide(S::ChatGPT)==P::Unknown);
    CHECK(c.decide(S::Codex)==P::Unknown);
    c.add(S::Voice,true);
    CHECK(c.decide(S::ChatGPT)==P::Unknown);
    CHECK(c.decide(S::Codex)==P::Unknown);
    CHECK(mergeState(P::Idle,1)==P::Busy);
    using V=View;
    using A=Pose;
    PetMachine pet;
    auto step=[&](Tick now,V v,P ui,Signal mode=S::ChatGPT,Tick id=1) {
        pet.accept(now,42,id,v,mode,ui);
        return pet.display(now,v,ui,0);
    };
    CHECK(!readable(V::Hidden) && !readable(V::Minimized));
    CHECK(readable(V::Foreground) && readable(V::Background));
    CHECK(delayMs(V::Hidden)==6000 && delayMs(V::Background)==4000);
    CHECK(step(1000,V::None,P::Unknown)==A::Sleeping);
    CHECK(step(2000,V::Foreground,P::Idle)==A::Idle);
    CHECK(step(3000,V::Foreground,P::Ready)==A::Ready);
    CHECK(step(4000,V::Foreground,P::Unknown)==A::Ready);
    CHECK(step(6500,V::Foreground,P::Unknown)==A::Waiting);
    CHECK(step(7000,V::Foreground,P::Busy)==A::Busy);
    CHECK(step(8000,V::Foreground,P::Idle)==A::Finished);
    CHECK(step(9200,V::Foreground,P::Idle)==A::Finished);
    CHECK(pet.display(9600,V::Foreground,P::Idle,0)==A::Idle);
    CHECK(step(10000,V::Background,P::Busy)==A::Busy);
    CHECK(step(14000,V::Minimized,P::Unknown)==A::Busy);
    CHECK(step(39999,V::Hidden,P::Unknown)==A::Busy);
    CHECK(step(40000,V::Hidden,P::Unknown)==A::Waiting);
    CHECK(pet.display(40000,V::Hidden,P::Unknown,1)==A::Busy);
    CHECK(step(41000,V::Foreground,P::Idle)==A::Idle);
    CHECK(step(42000,V::Foreground,P::Busy)==A::Busy);
    CHECK(step(43000,V::Hidden,P::Unknown)==A::Busy);
    CHECK(step(44000,V::Foreground,P::Unknown)==A::Waiting);
    CHECK(step(45000,V::Foreground,P::Busy)==A::Busy);
    CHECK(step(46000,V::Foreground,P::Idle,S::Codex)==A::Idle);
    CHECK(step(47000,V::Foreground,P::Busy,S::Codex)==A::Busy);
    CHECK(step(48000,V::Foreground,P::Unknown,S::Codex,2)==A::Waiting);
    CHECK(step(49000,V::Foreground,P::Busy)==A::Busy);
    CHECK(step(50000,V::Stale,P::Busy)==A::Waiting);
    CHECK(step(51000,V::None,P::Unknown)==A::Sleeping);
    layout::Box work{0,0,1920,1032};
    auto def=layout::place(work,96,layout::defaultZoom,0,0,true);
    CHECK(def.b==1032 && def.r==1908 && def.r-def.l==288 && def.b-def.t==252);
    auto hd=layout::place(work,144,layout::defaultZoom,0,0,true);
    CHECK(hd.b==1032 && hd.r==1902 && hd.r-hd.l==432 && hd.b-hd.t==378);
    auto left=layout::place({-1600,-240,0,800},120,100,-2000,850,false);
    CHECK(left.l==-1600 && left.b==800);
    CHECK(layout::zoom(10)==50 && layout::zoom(330)==300);
    CHECK(layout::zoom(layout::defaultZoom+10)==160);
    for(int dpi:{96,120,144,192}){
        auto old=layout::place(work,dpi,100,0,0,true);
        auto now=layout::place(work,dpi,layout::defaultZoom,0,0,true);
        CHECK(now.r==old.r && now.b==old.b);
        CHECK(2*(now.r-now.l)==3*(old.r-old.l) && 2*(now.b-now.t)==3*(old.b-old.t));
    }
    CHECK(layout::covers({0,0,1920,1080},{0,0,1920,1080},false));
    CHECK(!layout::covers(work,{0,0,1920,1080},false));
    CHECK(!layout::covers({-8,-8,1928,1088},{0,0,1920,1080},true));
    CHECK(!layout::covers({1920,0,3840,1080},{0,0,1920,1080},false));
    for(int res:{96,120,144,192,240})
        for(int size=50;size<=layout::maxZoom;size+=10) {
            auto fitted=layout::place({-200,0,120,200},res,size,800,-80,false);
            CHECK(fitted.l>=-200 && fitted.t>=0 && fitted.r<=120 && fitted.b<=200);
        }
    motion::Clock clock06;
    clock06.advance(100); clock06.advance(166);
    CHECK(std::abs(clock06.seconds-0.066)<0.00001);
    clock06.pause(); clock06.advance(90000);
    CHECK(std::abs(clock06.seconds-0.066)<0.00001);
    for(auto pose:{A::Waiting,A::Sleeping,A::Idle,A::Ready,A::Busy,A::Finished}){
        bool valid=true;
        for(int k=0;k<=1200;++k){
            auto frame=motion::sample(k/60.,pose);
            valid=valid && frame.chestLift==frame.headLift && frame.headLift>=0 &&
              frame.headLift<=motion::breathHeight && std::abs(frame.angle)<=motion::headTilt;
        }
        CHECK(valid);
    }
    CHECK(motion::sample(2,A::Idle).angle>0);
    CHECK(motion::sample(6,A::Idle).angle<0);
    unsigned char rows[210*4]{},dest[210*4]{};
    for(int i=0;i<210;++i)rows[i*4+3]=static_cast<unsigned char>(i);
    smoothBody::render(rows,dest,1,210,0);
    CHECK(std::memcmp(rows,dest,sizeof rows)==0);
    CHECK(std::abs(smoothBody::sourceY(154,210,2.2)-156.13)<0.01);
    CHECK(std::abs(smoothBody::sourceY(206,210,2.2)-206)<0.03);
    rows[155*4]=64;rows[155*4+3]=128;
    rows[154*4]=0;rows[154*4+3]=0;
    smoothBody::render(rows,dest,1,210,0.5);
    CHECK(dest[154*4]==32 && dest[154*4+3]==64);
    smoothBody::render(rows,dest,1,1,2.2);
    CHECK(std::memcmp(rows,dest,4)==0);
    blink::Controller eyes;
    CHECK(blink::openness(0)==1.f);
    CHECK(blink::openness(40)==0.5f);
    CHECK(blink::openness(80)==0.f && blink::openness(139)==0.f);
    CHECK(blink::openness(205)==0.5f);
    CHECK(blink::openness(270)==1.f);
    for(auto state:{A::Waiting,A::Sleeping,A::Finished}){
        eyes.enter(state);eyes.trigger();eyes.advance(10);
        CHECK(!eyes.moving() && !blink::allowed(state));
    }
    for(auto state:{A::Idle,A::Ready,A::Busy}){
        eyes.enter(state);
        int least=state==A::Busy?4000:2000;
        CHECK(eyes.wait>=least && eyes.wait<=least+4000);
        eyes.advance(eyes.wait);
        CHECK(eyes.moving());
        eyes.advance(90);
        CHECK(eyes.eyes().left==0.f && eyes.eyes().right==0.f);
        eyes.repeat=true;eyes.advance(180);
        CHECK(!eyes.moving() && eyes.wait==150);
        eyes.advance(150);
        CHECK(eyes.moving() && !eyes.repeat);
        eyes.advance(270);
        CHECK(!eyes.moving() && eyes.wait>=least);
    }
    eyes.trigger();eyes.enter(A::Sleeping);eyes.enter(A::Idle);
    CHECK(!eyes.moving() && eyes.eyes().left==1.f);
    CHECK(blink::indexOf(-0.2f)==0 && blink::indexOf(1.2f)==5);
    std::cout<<n<<" tests passed\n";
}
