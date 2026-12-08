#pragma once
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Small read-only team roster independent of the detailed world snapshots.
namespace csce_party {
constexpr unsigned max_players=4;
constexpr unsigned capacity=4096;
struct Member {
    unsigned id=0;
    std::string name,map,faction;
    float x=0,y=0,z=0;
    unsigned alive=1;
    int health=-1,power=-1; // unavailable is not zero
};
struct Snapshot {
    unsigned self=0,host=0;
    std::vector<Member> members;
};
inline bool token(const std::string& s){
    return !s.empty()&&s.size()<=48&&s.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool coordinate(float v){return std::isfinite(v)&&std::abs(v)<=100000.f;}
inline bool valid(const Member& m){
    return m.id&&token(m.name)&&token(m.map)&&token(m.faction)&&
        coordinate(m.x)&&coordinate(m.y)&&coordinate(m.z)&&m.alive<=1&&
        m.health>=-1&&m.health<=100&&m.power>=-1&&m.power<=100&&
        ((m.health<0)==(m.power<0))&&
        (m.map!="-"||(m.health==-1&&m.faction=="-"&&m.x==0&&m.y==0&&m.z==0));
}
inline bool valid(const Snapshot& s){
    if(!s.self||s.members.empty()||s.members.size()>max_players)return false;
    std::set<unsigned> ids;std::set<std::string> names;
    for(const auto& m:s.members)
        if(!valid(m)||!ids.insert(m.id).second||!names.insert(m.name).second)return false;
    return ids.count(s.self)&&(!s.host||ids.count(s.host));
}
inline std::string write(const Snapshot& s){
    if(!valid(s))return "ERR invalid_party";
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<std::setprecision(9)<<"PARTY "<<s.self<<' '<<s.host<<' '<<s.members.size();
    for(const auto& m:s.members)
        out<<' '<<m.id<<' '<<m.name<<' '<<m.map<<' '<<m.faction<<' '<<m.x<<' '<<m.y<<' '<<m.z
           <<' '<<m.alive<<' '<<m.health<<' '<<m.power;
    return out.str();
}
inline bool parse(const std::string& text,Snapshot& result){
    if(text.empty()||text.size()>=capacity)return false;
    std::istringstream in(text);in.imbue(std::locale::classic());
    Snapshot s;std::string tag,extra;unsigned count;
    if(!(in>>tag>>s.self>>s.host>>count)||tag!="PARTY"||!count||count>max_players)return false;
    for(unsigned i=0;i<count;++i){
        Member m;
        if(!(in>>m.id>>m.name>>m.map>>m.faction>>m.x>>m.y>>m.z>>m.alive>>m.health>>m.power))return false;
        s.members.push_back(std::move(m));
    }
    if(in>>extra||!valid(s))return false;
    result=std::move(s);return true;
}
inline int percent(float value){
    if(!std::isfinite(value)||value<0||value>1)return -1;
    return static_cast<int>(std::lround(value*100.f));
}
inline std::string display(const Member& m,unsigned host){
    // Avoid long player names covering the full HUD.
    auto name=m.name.size()>24?m.name.substr(0,21)+"...":m.name;
    return name+(m.id==host?" [HOST]":"");
}
}
