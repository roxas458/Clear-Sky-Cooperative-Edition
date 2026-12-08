#pragma once
#include <array>
#include <string>
#include <cstddef>
namespace csce_profile {
// Model and animation names come only from local configuration, never the network.
inline bool safe_asset(const std::string& s, bool model) {
    if(s.empty() || s.size()>180 || s.front()=='/' || s.front()=='\\' || s.find("..")!=std::string::npos) return false;
    for(char c:s) if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||(model&&(c=='/'||c=='\\'||c=='.')))) return false;
    return !model || (s.size()>4 && s.substr(s.size()-4)==".ogf");
}
struct Profile {
    std::string model;
    std::array<std::string,7> cycles{};
};
using Profiles=std::array<Profile,4>;
// Request a new animation only when motion changes; try idle once if missing.
class AnimationState {
    unsigned previous=7;
public:
    template<class Play> bool update(unsigned motion,const Profile& profile,Play play) {
        if(motion>=profile.cycles.size() || previous==motion) return false;
        previous=motion;
        const auto& cycle=profile.cycles[motion];
        if(safe_asset(cycle,false)&&play(cycle)) return true;
        const auto& idle=profile.cycles[0];
        return motion!=0 && idle!=cycle && safe_asset(idle,false)&&play(idle);
    }
};
// Perspective projection for screen labels. NDC, x/right and y/up.
struct ScreenPoint { float x=0,y=0; };
inline bool project(float x,float y,float z,float w,ScreenPoint& result) {
    if(!(w>0.01f) || !(z>=0 && z<=w) || !(x>=-w && x<=w && y>=-w && y<=w)) return false;
    result={x/w,-y/w}; return true;
}
}
