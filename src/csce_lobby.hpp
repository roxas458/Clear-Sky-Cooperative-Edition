#pragma once
#include "csce_party.hpp"
#include <cstdint>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>
namespace csce_lobby {
constexpr unsigned capacity=2048;
enum class Action { Unready=0, Ready=1, Start=2, Reopen=3 };
struct Member {
    unsigned id=0;
    std::string name,map;
    unsigned alive=0,ready=0;
};
struct View {
    uint64_t revision=0;
    unsigned self=0,host=0,released=0;
    std::vector<Member> members;
    const Member* member(unsigned id)const{
        for(const auto& m:members)if(m.id==id)return &m;
        return nullptr;
    }
    bool can_start()const{
        const auto* h=member(host);
        if(!h||released||h->map=="-"||!h->alive)return false;
        for(const auto& m:members)if(!m.ready||!m.alive||m.map!=h->map)return false;
        return !members.empty();
    }
};
inline bool number(const std::string& s,uint64_t& v){
    if(s.empty()||s.size()>20)return false;
    v=0;for(char ch:s){if(ch<'0'||ch>'9')return false;
        const unsigned digit=static_cast<unsigned>(ch-'0');
        if(v>((std::numeric_limits<uint64_t>::max)()-digit)/10)return false;
        v=v*10+digit;
    }return true;
}
inline bool valid(const View& v){
    if(!v.revision||!v.self||v.released>1||v.members.empty()||v.members.size()>csce_party::max_players)return false;
    std::set<unsigned> ids;
    for(const auto& m:v.members)
        if(!m.id||!ids.insert(m.id).second||!csce_party::token(m.name)||!csce_party::token(m.map)||
           m.alive>1||m.ready>1||(m.ready&&(!m.alive||m.map=="-")))return false;
    if(v.released){
        const auto* h=v.member(v.host);
        if(!h||h->map=="-")return false;
        for(const auto& m:v.members)if(!m.ready||!m.alive||m.map!=h->map)return false;
    }
    return ids.count(v.self)&&(!v.host||ids.count(v.host));
}
inline std::string encode(const View& v){
    if(!valid(v))return "ERR lobby_unavailable";
    std::ostringstream s;s<<"LOBBY 1 "<<v.revision<<' '<<v.self<<' '<<v.host<<' '<<v.released<<' '<<v.members.size();
    for(const auto& m:v.members)s<<' '<<m.id<<' '<<m.name<<' '<<m.map<<' '<<m.alive<<' '<<m.ready;
    return s.str();
}
inline bool decode(const std::string& text,View& out){
    if(text.empty()||text.size()>=capacity)return false;
    std::istringstream in(text);View v;std::string tag,ver,rev,extra;unsigned n;
    if(!(in>>tag>>ver>>rev>>v.self>>v.host>>v.released>>n)||tag!="LOBBY"||ver!="1"||
       !number(rev,v.revision)||!n||n>csce_party::max_players)return false;
    for(unsigned i=0;i<n;++i){Member m;if(!(in>>m.id>>m.name>>m.map>>m.alive>>m.ready))return false;v.members.push_back(std::move(m));}
    if(in>>extra||!valid(v))return false;out=std::move(v);return true;
}
// Caller serializes access with the existing server world mutex.
class Room {
    View state;
    void advance(){if(++state.revision==0)state.revision=1;}
    void clear_ready(){state.released=0;for(auto& m:state.members)m.ready=0;advance();}
public:
    void invalidate(){clear_ready();state.members.clear();state.host=0;}
    void sync(const csce_party::Snapshot& roster){
        std::vector<Member> next;
        for(const auto& m:roster.members)next.push_back({m.id,m.name,m.map,m.map=="-"?0u:m.alive,0});
        bool same=state.host==roster.host&&state.members.size()==next.size();
        if(same)for(size_t i=0;i<next.size();++i){
            const auto& a=state.members[i];const auto& b=next[i];
            if(a.id!=b.id||a.name!=b.name||a.map!=b.map||a.alive!=b.alive){same=false;break;}
        }
        if(!same){state.members=std::move(next);state.host=roster.host;clear_ready();}
        if(!state.revision)advance();
    }
    View view(unsigned self)const{auto v=state;v.self=self;return v;}
    std::string request(unsigned self,uint64_t expected,Action action){
        auto it=std::find_if(state.members.begin(),state.members.end(),[&](const Member& m){return m.id==self;});
        if(it==state.members.end())return "ERR lobby_member";
        if(expected!=state.revision)return "ERR lobby_revision";
        if(action==Action::Start||action==Action::Reopen){
            if(!state.host||self!=state.host)return "ERR host_only";
            if(action==Action::Start){
                if(!state.can_start())return "ERR lobby_not_ready";
                state.released=1;advance();
            }else clear_ready();
        }else{
            if(action!=Action::Ready&&action!=Action::Unready)return "ERR lobby_arguments";
            if(state.released)return "ERR lobby_started";
            if(action==Action::Ready&&(!it->alive||it->map=="-"))return "ERR lobby_loading";
            const unsigned desired=action==Action::Ready?1u:0u;
            if(it->ready!=desired){it->ready=desired;advance();}
        }
        return encode(view(self));
    }
};
}
