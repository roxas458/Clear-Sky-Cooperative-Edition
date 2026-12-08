#pragma once
#include "csce_story.hpp"
#include <algorithm>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>

namespace csce_campaign_gate {
enum class Reason : unsigned { Ready, NoHost, Missing, Partial, Map, Diverged, Unready };
inline const char* label(Reason r){
    switch(r){
    case Reason::Ready:return "ready";
    case Reason::NoHost:return "host unavailable";
    case Reason::Missing:return "journal missing or expired";
    case Reason::Partial:return "partial journal";
    case Reason::Map:return "different or unloaded map";
    case Reason::Diverged:return "journal differs";
    case Reason::Unready:return "not ready";
    }
    return "unknown";
}
struct Report {
    uint64_t revision=0;
    unsigned host=0;
    bool guard=false;
    std::string map="-",active="-";
    unsigned goal=0; // 1-based for display, zero means unavailable
    std::map<unsigned,Reason> rows;
    unsigned ready() const {
        return static_cast<unsigned>(std::count_if(rows.begin(),rows.end(),
            [](const auto& r){return r.second==Reason::Ready;}));
    }
    bool allowed() const {return host&&rows.count(host)&&!rows.empty()&&ready()==rows.size();}
};
template<class Players>
Report evaluate(csce_story::Store& story,unsigned host,const Players& players,bool guard,
                csce_story::Clock::time_point now=csce_story::Clock::now()){
    story.sweep(now);
    Report out;out.revision=story.revision;out.host=host;out.guard=guard;
    const auto h=story.members.find(host);
    const auto hp=players.find(host);
    if(hp!=players.end()&&!hp->second.level.empty()&&csce_story::token(hp->second.level))
        out.map=hp->second.level;
    if(h!=story.members.end()&&out.map!="-"&&h->second.journal.map==out.map){
        const auto& j=h->second.journal;
        auto t=j.tasks.find(j.active);
        if(t!=j.tasks.end()){out.active=j.active;out.goal=t->second.active+1;}
    }
    for(const auto& row:players){
        const auto m=story.members.find(row.first);
        Reason r=Reason::Ready;
        if(!host||hp==players.end())r=Reason::NoHost;
        else if(h==story.members.end()||m==story.members.end())r=Reason::Missing;
        else if(hp->second.level.empty()||row.second.level!=hp->second.level||
                h->second.journal.map!=hp->second.level||m->second.journal.map!=row.second.level)r=Reason::Map;
        else if(!h->second.journal.complete||!m->second.journal.complete)r=Reason::Partial;
        else if(!csce_story::full_aligned(h->second.journal,m->second.journal))r=Reason::Diverged;
        else if(!m->second.ready)r=Reason::Unready;
        out.rows.emplace(row.first,r);
    }
    return out;
}
inline std::string write(const Report& r){
    std::ostringstream s;
    s<<"CAMPAIGN "<<r.revision<<' '<<r.host<<' '<<(r.guard?1:0)<<' '<<r.map<<' '<<r.active<<' '<<r.goal<<' '<<r.rows.size();
    for(const auto& row:r.rows)s<<' '<<row.first<<' '<<static_cast<unsigned>(row.second);
    return s.str();
}
inline bool parse(const std::string& wire,Report& out){
    if(wire.empty()||wire.size()>512)return false;
    std::istringstream in(wire);std::string tag;
    Report r;unsigned enabled=0,n=0;
    if(!(in>>tag>>r.revision>>r.host>>enabled>>r.map>>r.active>>r.goal>>n)||tag!="CAMPAIGN"||
       !r.revision||enabled>1||n>4||!csce_story::token(r.map)||!csce_story::token(r.active)||
       r.goal>csce_story::objective_limit||(r.active=="-")!=(r.goal==0)||
       (r.active!="-"&&r.map=="-"))return false;
    r.guard=enabled!=0;
    for(unsigned i=0;i<n;++i){
        unsigned id=0,reason=0;
        if(!(in>>id>>reason)||!id||reason>static_cast<unsigned>(Reason::Unready)||
           !r.rows.emplace(id,static_cast<Reason>(reason)).second)return false;
    }
    if(!csce_story::end(in)||(r.host&&!r.rows.count(r.host)))return false;
    out=std::move(r);return true;
}
inline std::string set_mode(bool& current,unsigned id,unsigned host,std::istream& in){
    unsigned expected=0,desired=0;
    if(!(in>>expected>>desired)||expected>1||desired>1||!csce_story::end(in))return "ERR campaign_mode";
    if(!host||id!=host)return "ERR campaign_host";
    if(current!=(expected!=0))return "ERR campaign_mode_changed";
    current=desired!=0;return current?"OK CAMPAIGN ON":"OK CAMPAIGN OFF";
}
}
