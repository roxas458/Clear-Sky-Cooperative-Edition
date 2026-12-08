#ifndef CST_ALIFE_EXPANSION_HPP
#define CST_ALIFE_EXPANSION_HPP
#include "csce_native_npc.hpp"
#include <set>
#include <deque>
#include <algorithm>
namespace csce_exp {
using Entity=csce_adapter::Entity;
inline bool identity(const Entity& a,const Entity& b){
    return a.level==b.level&&a.kind==b.kind&&a.detail.present&&b.detail.present&&
      csce_detail::same_identity(a.detail,b.detail)&&a.detail.model!="-"&&a.detail.model==b.detail.model;
}
struct Match {unsigned host_id,local_id;};
inline std::vector<Match> matches(const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local){
    csce_native::IdentityIndex hosts,guests;
    for(const auto& row:remote)hosts.add(row.second,false);
    for(const auto& e:local)guests.add(e,false);
    std::vector<Match> out;out.reserve(remote.size());
    for(const auto& row:remote){
        const auto& h=row.second;const auto key=csce_native::identity_key(h,false);
        const auto* l=guests.unique(key);
        if(h.detail.extended&&hosts.unique(key)==&h&&l&&l->id&&identity(h,*l))
            out.push_back({row.first,l->id});
    }
    return out;
}
// Script movement, animation movement and dialog/trade are intentionally
// excluded from generic behavior or health corrections.
inline bool eligible(const Entity& local,const Entity& host){
    return identity(local,host)&&local.detail.extended&&host.detail.extended&&
      !local.detail.story&&!host.detail.story&&!(local.detail.flags&15)&&!(host.detail.flags&15)&&local.alive;
}
inline bool health_target(const Entity& local,const Entity& host,float& target){
    if(!eligible(local,host)||!host.alive||host.detail.health<=0||local.detail.health<=0)return false;
    if(std::abs(local.detail.health-host.detail.health)<.025f)return false;
    target=std::max(.01f,std::min(1.f,host.detail.health));return true;
}
inline bool life_event(const Entity& local,const Entity& host){
    return eligible(local,host)&&!host.alive&&host.detail.health<=.001f&&local.kind=="mutant";
}
inline bool idle_lease(const Entity& local,const Entity& host){
    return eligible(local,host)&&host.alive&&host.detail.speed<.1f&&local.detail.speed<.15f&&
      std::sqrt((local.x-host.x)*(local.x-host.x)+(local.y-host.y)*(local.y-host.y)+(local.z-host.z)*(local.z-host.z))<=1.5f;
}
inline std::string stable_key(const Entity& e){
    if(!e.detail.present||e.detail.section=="-")return {};
    if(e.detail.story)return e.kind+":"+e.detail.section+":story:"+std::to_string(e.detail.story);
    if(e.detail.name=="-")return {};
    return e.kind+":"+e.detail.section+":"+e.detail.name;
}
struct Event {std::string type,key;};
struct Roster {
    unsigned owner=0;uint64_t revision=0;std::string map;
    std::map<std::string,Entity> previous;
    std::deque<Event> events;
    std::map<std::string,unsigned> squads;
    unsigned alive=0,dead=0,ambiguous=0,busy=0;
    void clear(){*this=Roster{};}
    void push(std::string type,const std::string& key){events.push_back({std::move(type),key});if(events.size()>24)events.pop_front();}
    void update(unsigned h,uint64_t rev,const std::string& scope,const std::map<unsigned,Entity>& rows){
        if(!h){clear();return;}
        if(h==owner&&scope==map&&rev<=revision)return;
        if(h!=owner||scope!=map)clear();
        const bool baseline=!owner;
        owner=h;map=scope;revision=rev;squads.clear();alive=dead=ambiguous=busy=0;
        std::map<std::string,Entity> next;std::set<std::string> duplicate;
        for(const auto& row:rows){
            const auto& e=row.second;const auto key=stable_key(e);
            if(e.alive)++alive;else ++dead;
            if(e.detail.extended){
                if(e.detail.flags&12)++busy;
                if(e.alive)++squads[e.group+"/"+std::to_string(e.detail.squad)+"/"+std::to_string(e.detail.subgroup)];
            }
            if(key.empty())continue;
            if(!next.emplace(key,e).second)duplicate.insert(key);
        }
        ambiguous=(unsigned)duplicate.size();for(const auto& key:duplicate)next.erase(key);
        if(!baseline){
            for(const auto& x:next){
                auto i=previous.find(x.first);
                if(i==previous.end())push("observed_online",x.first);
                else{
                    if(i->second.alive&&!x.second.alive)push("life_ended",x.first);
                    if(!i->second.alive&&x.second.alive)push("alive_observed",x.first);
                    if(i->second.group!=x.second.group||i->second.detail.squad!=x.second.detail.squad||i->second.detail.subgroup!=x.second.detail.subgroup)push("group_changed",x.first);
                    if((i->second.detail.flags&12)!=(x.second.detail.flags&12))push("interaction_changed",x.first);
                }
            }
            for(const auto& x:previous)if(!next.count(x.first)&&!duplicate.count(x.first))push("not_observed",x.first);
        }
        previous=std::move(next);
    }
};
}
#endif
