#pragma once
#include <cmath>
namespace csce_animation_recovery {
// No per-frame retry storm. A changed requested state bypasses this gate.
class Retry {
    bool pending_=false;
    double next_=0;
public:
    void clear(){pending_=false;next_=0;}
    bool pending()const{return pending_;}
    bool due(double now)const{return pending_&&std::isfinite(now)&&now>=next_;}
    void result(double now,bool ok){
        if(ok){clear();return;}
        pending_=true;next_=std::isfinite(now)?now+.25:0.;
    }
};
// A successful cycle may subsequently lose its blend. Only check loops
// periodically. A finite clip that reached its end must stay finished.
class LoopCheck {
    double next_=0.;
public:
    void clear(){next_=0.;}
    bool due(double now){
        if(!std::isfinite(now)||now<next_)return false;
        next_=now+.25;return true;
    }
};
template<class Live>
bool missing_loop(bool finite,unsigned part,unsigned all,unsigned count,Live live){
    if(finite)return false;
    if(part!=all)return part<count&&!live(part);
    for(unsigned i=0;i<count;++i)if(live(i))return false;
    return count!=0;
}
// The native all-part overload returns null even on success. Explicitly
// inspect the actual per-part results, as the native actor helper does.
template<class Play>
bool play_parts(unsigned count,Play play){
    bool played=false;
    for(unsigned part=0;part<count;++part)if(play(part))played=true;
    return played;
}
}
