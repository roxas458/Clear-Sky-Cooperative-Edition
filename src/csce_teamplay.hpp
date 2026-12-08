#pragma once
#include <chrono>
#include <map>
#include <sstream>
#include <string>
#include <cstdint>
#include "csce_native_stash.hpp"

namespace csce_teamplay {
using Clock=std::chrono::steady_clock;
enum class Signal:unsigned { None, Wait, Regroup, Supplies, Thanks };
inline const char* label(Signal s){
    switch(s){case Signal::Wait:return "Wait";case Signal::Regroup:return "Regroup";
    case Signal::Supplies:return "Need supplies";case Signal::Thanks:return "Thanks";
    default:return "No signal";}
}
struct Entry{Signal signal=Signal::None;std::string map;Clock::time_point expires{};};
struct Store{
    std::map<unsigned,Entry> entries;
    std::map<unsigned,Clock::time_point> last;
    void remove(unsigned id){entries.erase(id);last.erase(id);}
    void clear(){entries.clear();last.clear();}
    template<class Players> void sweep(const Players& players,Clock::time_point now){
        for(auto it=entries.begin();it!=entries.end();){
            auto p=players.find(it->first);
            if(p==players.end()||p->second.level!=it->second.map||!p->second.alive||
               now>=it->second.expires)it=entries.erase(it);else ++it;
        }
        for(auto it=last.begin();it!=last.end();){
            if(!players.count(it->first))it=last.erase(it);else ++it;
        }
    }
    template<class Players> std::string set(unsigned id,const Players& players,std::istream& in,Clock::time_point now=Clock::now()){
        unsigned raw=0;std::string extra;
        if(!(in>>raw)||raw>4||in>>extra)return "ERR team_signal";
        sweep(players,now);
        auto p=players.find(id);
        if(p==players.end()||p->second.level.empty()||!p->second.alive||
           now-p->second.presence_at>std::chrono::seconds(3))return "ERR team_unavailable";
        auto old=last.find(id);
        if(old!=last.end()&&now-old->second<std::chrono::seconds(1))return "ERR team_rate";
        last[id]=now;
        if(!raw)entries.erase(id);
        else entries[id]={static_cast<Signal>(raw),p->second.level,now+std::chrono::seconds(30)};
        return "OK TEAMSIGNAL";
    }
};
struct Report{
    unsigned self=0,host=0,bread=0,bandage=0,medkit=0,uncertain=0;
    bool frozen=false;
    std::map<unsigned,Signal> signals;
};
template<class Players,class Stash> Report report(Store& store,unsigned self,unsigned host,const Players& players,Stash& stash,Clock::time_point now=Clock::now()){
    store.sweep(players,now);
    Report r;r.self=self;r.host=host;r.frozen=stash.frozen;
    r.uncertain=static_cast<unsigned>(stash.uncertain.size());
    for(const auto& item:stash.items){
        if(item.second.section=="bread")++r.bread;
        else if(item.second.section=="bandage")++r.bandage;
        else if(item.second.section=="medkit")++r.medkit;
    }
    for(const auto& p:players){
        auto it=store.entries.find(p.first);
        r.signals.emplace(p.first,it==store.entries.end()?Signal::None:it->second.signal);
    }
    return r;
}
inline std::string write(const Report& r){
    std::ostringstream s;
    s<<"TEAMPLAY "<<r.self<<' '<<r.host<<' '<<(r.frozen?1:0)<<' '<<r.bread<<' '<<r.bandage<<' '<<r.medkit<<' '<<r.uncertain<<' '<<r.signals.size();
    for(const auto& row:r.signals)s<<' '<<row.first<<' '<<static_cast<unsigned>(row.second);
    return s.str();
}
inline bool parse(const std::string& wire,Report& out){
    if(wire.empty()||wire.size()>512)return false;
    std::istringstream in(wire);std::string tag,extra;
    Report r;unsigned frozen=0,n=0;
    if(!(in>>tag>>r.self>>r.host>>frozen>>r.bread>>r.bandage>>r.medkit>>r.uncertain>>n)||
       tag!="TEAMPLAY"||!r.self||frozen>1||n>4||r.bread>64||r.bandage>64||r.medkit>64||
       r.bread+r.bandage+r.medkit>64)return false;
    r.frozen=frozen!=0;
    for(unsigned i=0;i<n;++i){unsigned id=0,raw=0;
        if(!(in>>id>>raw)||!id||raw>4||!r.signals.emplace(id,static_cast<Signal>(raw)).second)return false;}
    if(in>>extra||!r.signals.count(r.self)||(r.host&&!r.signals.count(r.host)))return false;
    out=std::move(r);return true;
}
}
