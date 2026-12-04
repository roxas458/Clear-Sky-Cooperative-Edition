#pragma once
#include <string>
#include <cmath>
#include <algorithm>
namespace cst_rest_animation {
inline bool allowed(const std::string& name){
    if(name.empty()||name.size()>64)return false;
    for(char c:name)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;
    const auto part=[&](const std::string& token){
        std::size_t i=0;
        while((i=name.find(token,i))!=std::string::npos){
            const auto end=i+token.size();
            if((i==0||name[i-1]=='_')&&(end==name.size()||name[end]=='_'||(name[end]>='0'&&name[end]<='9')))return true;
            ++i;
        }
        return false;
    };
    if(part("attack")||part("reload")||part("fire")||part("death")||part("dead")||
       part("walk")||part("run")||part("jump")||part("damage")||part("turn")||
       part("begin")||part("end")||part("start")||part("stop"))return false;
    return part("sit")||part("sitting")||part("sleep")||part("sleeping")||part("rest")||
           part("campfire")||part("idle");
}
inline bool stationary(float speed){return std::isfinite(speed)&&speed>=0&&speed<.1f;}
// Optional one-shot transition names; require an explicitly resting family
// and a transition marker. A local motion definition must also be stop-at-end.
inline bool transition_allowed(const std::string& name){
    if(name.empty()||name.size()>64)return false;
    for(char c:name)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;
    const auto part=[&](const std::string& token){
        std::size_t i=0;
        while((i=name.find(token,i))!=std::string::npos){
            const auto end=i+token.size();
            if((i==0||name[i-1]=='_')&&(end==name.size()||name[end]=='_'||(name[end]>='0'&&name[end]<='9')))return true;
            ++i;
        }
        return false;
    };
    if(part("attack")||part("reload")||part("fire")||part("death")||part("dead")||
       part("walk")||part("run")||part("jump")||part("damage")||part("turn"))return false;
    return (part("sit")||part("sitting")||part("sleep")||part("sleeping")||part("rest")||part("campfire"))&&
           (part("begin")||part("end")||part("start")||part("stop")||part("enter")||part("exit"));
}
inline bool clip_allowed(const std::string& name){return allowed(name)||transition_allowed(name);}
inline constexpr unsigned unknown_phase=1000;
inline bool phase_valid(unsigned phase){return phase<=unknown_phase;}
inline unsigned sample_phase(float current,float total,bool once){
    if(!std::isfinite(current)||!std::isfinite(total)||current<0||total<=.001f)return unknown_phase;
    const float value=once?(std::min)(current/total, .999f):std::fmod(current,total)/total;
    return (std::min)(999u,static_cast<unsigned>(value*1000.f));
}
inline bool confirmed(const std::string& previous,const std::string& current,
                      unsigned old_phase=unknown_phase,unsigned phase=unknown_phase){
    if(previous!=current||!clip_allowed(current)||!phase_valid(old_phase)||!phase_valid(phase))return false;
    if(transition_allowed(current))
        return old_phase<unknown_phase&&phase<unknown_phase&&phase>=old_phase;
    return true;
}
// Normalized time correction. Loop phases take the shortest circular path;
// finite transitions never wrap or move backwards. Only fresh grants apply it.
inline float correction(float local,unsigned remote,bool once,bool first){
    if(!std::isfinite(local)||local<0||local>=1||remote>=unknown_phase)return 0.f;
    float delta=static_cast<float>(remote)/1000.f-local;
    if(once&&delta<0)return 0.f;
    if(!once){
        if(delta>.5f)delta-=1.f;
        if(delta<-.5f)delta+=1.f;
    }
    return first?delta:(std::max)(-.08f,(std::min)(.08f,delta));
}
}
