#pragma once
namespace follow {
struct Cycle {
    bool seen=false;
    int missing=0;
    enum Decision { Wait, Launch, Close };
    Decision step(int client,bool pet){
        if(client<0){missing=0;return Wait;}
        if(client){
            missing=0;
            if(seen)return Wait;
            seen=true;
            return pet?Wait:Launch;
        }
        if(seen && ++missing>=2){
            seen=false; missing=0;
            return pet?Close:Wait;
        }
        return Wait;
    }
};
}
