#pragma once
// Read-only bounded display snapshot; never applied as native game events.
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
namespace csce_combat_view {
constexpr unsigned latest_limit=4,capacity=2048;
inline bool number(const std::string& s,uint64_t& v){
    if(s.empty()||s.size()>20)return false;
    v=0;
    for(char ch:s){
        if(ch<'0'||ch>'9')return false;
        const unsigned d=static_cast<unsigned>(ch-'0');
        if(v>((std::numeric_limits<uint64_t>::max)()-d)/10)return false;
        v=v*10+d;
    }
    return true;
}
inline bool read_number(std::istream& in,uint64_t& v){
    std::string s;return bool(in>>s)&&number(s,v);
}
inline bool token(const std::string& s){
    return !s.empty()&&s.size()<=80&&s!="-"&&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
struct Row{
    uint64_t seq=0,revision=0,id=0,hp_before=0,hp_after=0,alive_before=0,alive_after=0;
    std::string type,kind,section,name;
};
struct View{
    uint64_t epoch=0,revision=0,owner=0,last=0;
    std::string map;
    std::vector<Row> rows;
};
inline bool decode(const std::string& line,View& out){
    if(line.empty()||line.size()>=capacity)return false;
    std::istringstream in(line);
    View v;std::string tag,ver,bar,extra;uint64_t n=0;
    if(!(in>>tag>>ver)||tag!="COMBATRECENT"||ver!="1"||
       !read_number(in,v.epoch)||!read_number(in,v.revision)||!read_number(in,v.owner)||
       !(in>>v.map)||!token(v.map)||!read_number(in,v.last)||!read_number(in,n)||
       !v.epoch||!v.revision||!v.owner||v.owner>0xffffffffULL||
       n!=(v.last<latest_limit?v.last:latest_limit))return false;
    uint64_t last_revision=0;
    for(uint64_t i=0;i<n;++i){
        Row r;
        if(!(in>>bar)||bar!="|"||!read_number(in,r.seq)||!read_number(in,r.revision)||
           !(in>>r.type)||!read_number(in,r.id)||!(in>>r.kind>>r.section>>r.name)||
           !read_number(in,r.hp_before)||!read_number(in,r.hp_after)||
           !read_number(in,r.alive_before)||!read_number(in,r.alive_after)||
           r.seq!=v.last-n+i+1||!r.revision||r.revision<last_revision||r.revision>v.revision||
           !r.id||r.id>0xffffffffULL||(r.kind!="npc"&&r.kind!="mutant")||
           !token(r.section)||!token(r.name)||r.hp_before>1000||r.hp_after>1000||
           r.alive_before>1||r.alive_after>1)return false;
        if(r.type=="health_changed"){
            if(!r.alive_before||!r.alive_after||r.hp_before==r.hp_after)return false;
        }else if(r.type=="life_ended"){
            if(!r.alive_before||r.alive_after)return false;
        }else if(r.type=="alive_observed"){
            if(r.alive_before||!r.alive_after)return false;
        }else return false;
        last_revision=r.revision;v.rows.push_back(std::move(r));
    }
    if(in>>extra)return false;
    out=std::move(v);return true;
}
inline std::string label(const Row& r){
    const auto name=r.name.substr(0,22);
    if(r.type=="life_ended")return name+" | inactive";
    if(r.type=="alive_observed")return name+" | active";
    return name+" | HP "+std::to_string((r.hp_before+5)/10)+"% > "+std::to_string((r.hp_after+5)/10)+"%";
}
}
