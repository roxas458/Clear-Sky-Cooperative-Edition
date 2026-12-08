#pragma once
#include "csce_session.hpp"
#include "csce_dynamic_world.hpp"
namespace csce_environment {
// Add time spent in the bridge cache to the host sample age; never allow
// a cached environment to look newer simply because the UI reads it again.
inline std::string aged_coop(const std::string& wire,unsigned elapsed){
    csce_sync::Snapshot s;
    if(!csce_sync::parse_snapshot(wire,s))return {};
    if(!s.has_env)return wire;
    const auto start=wire.find(" | E ");
    if(start==std::string::npos)return {};
    const auto age_end=wire.find(' ',start+5);
    if(age_end==std::string::npos)return {};
    if(elapsed>4000-s.age_ms){
        const auto next=wire.find(" | ",age_end);
        return wire.substr(0,start)+(next==std::string::npos?std::string{}:wire.substr(next));
    }
    return wire.substr(0,start+5)+std::to_string(s.age_ms+elapsed)+wire.substr(age_end);
}
struct ClockGate {
    unsigned owner=0;
    uint64_t time=0;
    std::string map,weather;
    float factor=0;
    csce_sync::Clock::time_point at{};
    void clear(){*this={};}
    bool accept(const csce_sync::Snapshot& s,const std::string& scope,
                csce_sync::Clock::time_point now=csce_sync::Clock::now()){
        const auto& e=s.env;
        if(!s.host||!s.has_env||s.age_ms>2000||e.map!=scope||e.fx||
           !csce_sync::range(e.factor,.01f,1000.f)||!e.time||
           e.weather=="unknown"||e.weather=="-"){clear();return false;}
        if(owner==s.host&&map==scope&&e.time==time){
            // Repeated player telemetry revisions are not new host samples.
            if(now<at||now-at>std::chrono::seconds(2))clear();
            return false;
        }
        const bool ok=owner==s.host&&map==scope&&weather==e.weather&&
            now>=at&&now-at<=std::chrono::seconds(2)&&e.time>time&&
            std::abs(e.factor-factor)<=.1f&&e.time-time<=3000000ULL;
        owner=s.host;time=e.time;map=scope;weather=e.weather;factor=e.factor;at=now;
        return ok;
    }
};
struct EffectGate {
    csce_dynamic::Snapshot previous;
    void clear(){previous={};}
    bool accept(const csce_dynamic::Snapshot& s){
        const auto& p=previous;
        const bool good=s.host&&s.fx_epoch&&s.age_ms<=2000&&s.world.effect!="-"&&
            s.world.cycle!="-"&&s.world.remaining>0;
        if(!good){clear();return false;}
        if(p.host==s.host&&p.revision==s.revision)return false;
        const bool ok=p.host==s.host&&p.fx_epoch==s.fx_epoch&&
            s.revision>p.revision&&s.revision-p.revision==1&&
            p.world.map==s.world.map&&p.world.cycle==s.world.cycle&&
            p.world.effect==s.world.effect&&std::abs(p.world.factor-s.world.factor)<=.1f&&
            s.world.remaining<=p.world.remaining+1.f;
        previous=s;
        // Only metadata is needed for confirmation, not the object census.
        previous.world.rows.clear();previous.events.clear();
        return ok;
    }
};
struct Zones {
    unsigned observed=0,matched=0,different=0,ambiguous=0,unmatched=0;
};
inline Zones compare_zones(const csce_dynamic::World& local,const csce_dynamic::World& host){
    Zones z;if(local.map!=host.map)return z;
    csce_dynamic::Index a(local),b(host);
    for(const auto& row:host.rows)if(row.kind=="zone")++z.observed;
    for(const auto& row:host.rows){
        if(row.kind!="zone")continue;
        const auto key=csce_dynamic::key(row);
        if(b.duplicate.count(key)||a.duplicate.count(key)){++z.ambiguous;continue;}
        const auto it=a.unique.find(key);
        if(it==a.unique.end()){++z.unmatched;continue;}
        if(!csce_dynamic::compatible(*it->second,row)){++z.ambiguous;continue;}
        ++z.matched;if(it->second->state!=row.state)++z.different;
    }
    return z;
}
}
