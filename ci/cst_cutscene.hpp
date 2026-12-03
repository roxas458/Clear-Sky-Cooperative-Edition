#pragma once
#include <chrono>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>

namespace cst_cutscene {
using Clock=std::chrono::steady_clock;
constexpr auto lifetime=std::chrono::seconds(5);
struct Sample {
    std::uint64_t serial=0,key=0;
    bool active=false;
    bool valid()const{return active?serial&&key:!key;}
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
    return std::to_string(s.serial)+" "+std::to_string(s.active?1:0)+" "+std::to_string(s.key);
}
inline bool parse_sample(std::istream& in,Sample& out){
    std::string a,b,c,extra;std::uint64_t active=0;Sample s;
    if(!(in>>a>>b>>c)||(in>>extra)||!number(a,s.serial)||!number(b,active)||
       active>1||!number(c,s.key))return false;
    s.active=active!=0;if(!s.valid())return false;
    out=s;return true;
}
inline std::string encode(const View& v){return "CUT1 "+std::to_string(v.host)+" "+fields(v.scene);}
inline bool decode(const std::string& line,View& out){
    if(line.size()>96||line.find_first_of("\r\n")!=std::string::npos)return false;
    std::istringstream in(line);std::string tag,h;std::uint64_t host=0;View v;
    if(!(in>>tag>>h)||tag!="CUT1"||!number(h,host)||host>(std::numeric_limits<unsigned>::max)()||
       !parse_sample(in,v.scene)||(!host&&(v.scene.serial||v.scene.active)))return false;
    v.host=static_cast<unsigned>(host);out=v;return true;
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
        return value_;
    }
};
}
