#pragma once
#include <chrono>
#include <array>
#include <cmath>
#include <iomanip>
#include <locale>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>

namespace csce_cutscene {
using Clock=std::chrono::steady_clock;
constexpr auto lifetime=std::chrono::seconds(5);
// Camera data describes only the rendered viewpoint, never an actor or a
// script command. Ten bounded floats: position, forward, up and FOV.
struct Pose {
    std::string map;
    std::array<float,10> v{};
    bool valid()const{
        if(map.empty()||map.size()>64||map.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)return false;
        for(float x:v)if(!std::isfinite(x))return false;
        for(unsigned i=0;i<3;++i)if(std::abs(v[i])>100000.f)return false;
        const float d=v[3]*v[3]+v[4]*v[4]+v[5]*v[5];
        const float n=v[6]*v[6]+v[7]*v[7]+v[8]*v[8];
        const float dot=v[3]*v[6]+v[4]*v[7]+v[5]*v[8];
        return d>.98f&&d<1.02f&&n>.98f&&n<1.02f&&std::abs(dot)<.02f&&v[9]>=10.f&&v[9]<=150.f;
    }
};
constexpr auto playback_lease=std::chrono::milliseconds(1500);
constexpr std::size_t wire_limit=384;
struct Sample {
    std::uint64_t serial=0,key=0;
    bool active=false;
    Pose pose{};
    bool valid()const{return (active?serial&&key:!key)&&(pose.map.empty()||(active&&pose.valid()));}
};
struct View {unsigned host=0;Sample scene;};
inline bool number(const std::string& text,std::uint64_t& value){
    value=0;
    if(text.empty()||text.size()>20)return false;
    for(char c:text){
        if(c<'0'||c>'9')return false;
        const unsigned d=unsigned(c-'0');
        if(value>((std::numeric_limits<std::uint64_t>::max)()-d)/10)return false;
        value=value*10+d;
    }
    return true;
}
inline std::string fields(const Sample& s){
    std::string base=std::to_string(s.serial)+" "+std::to_string(s.active?1:0)+" "+std::to_string(s.key);
    if(s.active&&s.pose.valid()){
        std::ostringstream stream;stream.imbue(std::locale::classic());
        stream<<" P1 "<<s.pose.map<<std::setprecision(9);
        for(float x:s.pose.v)stream<<' '<<x;
        base+=stream.str();
    }
    return base;
}
inline bool parse_sample(std::istream& in,Sample& out){
    std::string a,b,c,extra;std::uint64_t active=0;Sample s;
    in.imbue(std::locale::classic());
    if(!(in>>a>>b>>c)||!number(a,s.serial)||!number(b,active)||
       active>1||!number(c,s.key))return false;
    s.active=active!=0;
    if(in>>extra){
        if(extra!="P1"||!(in>>s.pose.map))return false;
        for(auto& x:s.pose.v)if(!(in>>x))return false;
        if(in>>extra||!s.pose.valid())return false;
    }
    if(!s.valid())return false;
    out=s;return true;
}
inline std::string encode(const View& v){return "CUT1 "+std::to_string(v.host)+" "+fields(v.scene);}
inline bool decode(const std::string& line,View& out){
    if(line.size()>wire_limit||line.find_first_of("\r\n")!=std::string::npos)return false;
    std::istringstream in(line);std::string tag,h;std::uint64_t host=0;View v;
    if(!(in>>tag>>h)||tag!="CUT1"||!number(h,host)||host>(std::numeric_limits<unsigned>::max)()||
       !parse_sample(in,v.scene)||(!host&&(v.scene.serial||v.scene.active)))return false;
    v.host=static_cast<unsigned>(host);out=v;return true;
}
// Opt-in view only, bound to a fresh server response and current map.
inline bool may_follow(bool enabled,bool guest,bool local_camera,const View& host,
                       const std::string& map,Clock::duration age){
    return enabled&&guest&&!local_camera&&host.host&&host.scene.active&&
        host.scene.pose.valid()&&host.scene.pose.map==map&&age>=Clock::duration::zero()&&age<playback_lease;
}
// A matching camera identity is not proof of synchronized animation time.
enum class Match { Waiting, Idle, HostOnly, LocalOnly, Different, SameCamera };
inline Match compare(const View& host,const Sample& local){
    if(!host.host||!host.scene.valid()||!local.valid())return Match::Waiting;
    if(!host.scene.active)return local.active?Match::LocalOnly:Match::Idle;
    if(!local.active)return Match::HostOnly;
    return host.scene.key==local.key?Match::SameCamera:Match::Different;
}
inline const char* status(Match match){
    switch(match){
    case Match::Idle:return "Scripted cameras: idle";
    case Match::HostOnly:return "Host camera active; local idle";
    case Match::LocalOnly:return "Local camera active; host idle";
    case Match::Different:return "Scripted cameras differ";
    case Match::SameCamera:return "Same camera identity (timing unchecked)";
    default:return "Host camera: waiting";
    }
}
inline std::uint64_t camera_key(const char* name,int id){
    if(!name||!*name)return 0;
    std::uint64_t h=14695981039346656037ULL;
    unsigned n=0;
    for(;n<256&&name[n];++n){unsigned char c=static_cast<unsigned char>(name[n]);
        if(c=='\\')c='/';
        if(c>='A'&&c<='Z')c=static_cast<unsigned char>(c-'A'+'a');
        h^=c;h*=1099511628211ULL;
    }
    if(n==256)return 0;
    h^=static_cast<std::uint32_t>(id);h*=1099511628211ULL;
    return h?h:1;
}
// Owned by the server's world mutex. No client can alter another player's
// camera. This is a leased observation, never a remote playback command.
class State {
    View value_;
    Clock::time_point seen_{};
public:
    bool update(unsigned player,unsigned host,const Sample& s,Clock::time_point now=Clock::now()){
        if(!player||player!=host||!s.valid())return false;
        if(value_.host==host){
            const auto& old=value_.scene;
            if(s.serial<old.serial)return false;
            if(s.serial==old.serial&&s.active&&(!old.active||s.key!=old.key))return false;
        }
        value_={host,s};seen_=now;return true;
    }
    View read(unsigned host,Clock::time_point now=Clock::now())const{
        if(!host||value_.host!=host||now-seen_>=lifetime)return {};
        auto result=value_;
        if(now-seen_>=playback_lease)result.scene.pose={};
        return result;
    }
};
}
