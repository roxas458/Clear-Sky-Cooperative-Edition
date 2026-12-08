#ifndef CST_NPC_AUDIO_HPP_INCLUDED
#define CST_NPC_AUDIO_HPP_INCLUDED
#include <string>
#include <cstdint>
#include <limits>
#include <atomic>
namespace csce_npc_audio {
inline std::atomic<std::uint64_t> sequence{0};
inline constexpr unsigned start_window=1500, max_age=60000;
inline std::string asset_key(std::string value){
    if(value.empty()||value.size()>120)return {};
    for(char& c:value){
        if(c=='/')c='\\';
        else if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        else if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c=='\\'))return {};
    }
    if(value.size()>4&&value.substr(value.size()-4)==".ogg")value.resize(value.size()-4);
    if(value.empty()||value.front()=='\\'||value.back()=='\\'||value.find('.')!=std::string::npos||
       value.find("\\\\")!=std::string::npos)return {};
    return value;
}
struct Sample {std::uint64_t id=0;unsigned age=0;std::string asset;};
inline bool number(const std::string& s,std::uint64_t limit,std::uint64_t& n){
    if(s.empty()||s.size()>20||(s.size()>1&&s.front()=='0'))return false;
    n=0;
    for(char c:s){
        if(c<'0'||c>'9')return false;
        const auto d=unsigned(c-'0');
        if(d>limit||n>(limit-d)/10)return false;
        n=n*10+d;
    }
    return true;
}
inline bool decode(const std::string& wire,Sample& output){
    if(wire=="-"){output={};return true;}
    if(wire.empty()||wire.size()>148)return false;
    const auto a=wire.find(':'),b=a==std::string::npos?a:wire.find(':',a+1);
    Sample s;std::uint64_t age=0;
    if(a==std::string::npos||b==std::string::npos||
       !number(wire.substr(0,a),(std::numeric_limits<std::uint64_t>::max)(),s.id)||!s.id||
       !number(wire.substr(a+1,b-a-1),max_age,age))return false;
    s.age=static_cast<unsigned>(age);s.asset=wire.substr(b+1);
    if(s.asset.empty()||asset_key(s.asset)!=s.asset)return false;
    output=s;return true;
}
inline std::string encode(const Sample& s){
    if(!s.id||s.age>max_age||s.asset.empty()||asset_key(s.asset)!=s.asset)return "-";
    return std::to_string(s.id)+":"+std::to_string(s.age)+":"+s.asset;
}
// Independent from snapshot generation: a sound event is consumed once,
// including a skipped event. Silence stops playback but does not reset dedup.
enum class Action { Stop, Keep, Start, Ignore };
class Events {
    unsigned owner_=0;
    std::uint64_t seen_=0;
    std::string asset_;
public:
    void clear(){owner_=0;seen_=0;asset_.clear();}
    Action observe(unsigned owner,const Sample& s){
        if(!owner)return Action::Ignore;
        if(owner!=owner_){clear();owner_=owner;}
        if(!s.id)return Action::Stop;
        if(s.id<seen_)return Action::Ignore;
        if(s.id==seen_)return s.asset==asset_?Action::Keep:Action::Ignore;
        seen_=s.id;asset_=s.asset;
        return s.age<=start_window?Action::Start:Action::Stop;
    }
};
}
#endif // CST_NPC_AUDIO_HPP_INCLUDED
