#pragma once
// Client-side confirmation of already-loaded, uniquely matched NPCs.
// Uses the indexed identity helpers installed by the 0.16.8 overlay.
#include "cst_native_npc.hpp"
#include <chrono>
#include <map>
#include <string>
#include <vector>

namespace cst_npc_binding {
using Clock=std::chrono::steady_clock;
using Entity=cst_native::Entity;
inline bool eligible(const Entity& local,const Entity& host){
    return (host.kind=="npc"||host.kind=="mutant")&&
        cst_native::identity(local,host)&&local.alive&&host.alive&&
        local.detail.extended&&host.detail.extended&&
        !local.detail.story&&!host.detail.story&&!local.detail.flags&&!host.detail.flags&&
        cst_adapter::valid(local)&&cst_adapter::valid(host);
}
struct Binding {unsigned host_id=0,local_id=0;};
struct Result {
    std::vector<cst_native::Match> confirmed;
    unsigned pending=0,unmatched=0,excluded=0;
};
class Confirmations {
    unsigned owner=0;
    uint64_t revision=0;
    std::string map;
    Clock::time_point sampled{};
    std::map<std::string,Binding> prior;
public:
    void clear(){owner=0;revision=0;map.clear();sampled={};prior.clear();}
    Result update(unsigned h,uint64_t rev,const std::string& scope,
        const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local,
        Clock::time_point now=Clock::now()){
        Result result;
        if(!h||!rev||!cst_adapter::token(scope)){clear();return result;}
        if(h!=owner||scope!=map||now<sampled||now-sampled>std::chrono::seconds(3))clear();
        if(owner&&rev<=revision)return result;
        // Count ambiguity across all groups, including dead and excluded NPCs.
        // Never bind two local objects to one host ID or use proximity as identity.
        cst_native::IdentityIndex hosts,guests;
        for(const auto& item:remote)hosts.add(item.second,false);
        for(const auto& e:local)guests.add(e,false);
        std::map<std::string,Binding> next;
        for(const auto& item:remote){
            const auto& a=item.second;
            if(a.kind!="npc"&&a.kind!="mutant")continue;
            const auto key=cst_native::identity_key(a,false);
            const auto* b=guests.unique(key);
            if(key.empty()||a.level!=scope||hosts.unique(key)!=&a||!b||!b->id||!item.first){
                ++result.unmatched;continue;
            }
            if(!eligible(*b,a)){++result.excluded;continue;}
            const Binding binding{item.first,b->id};
            next.emplace(key,binding);
            const auto old=prior.find(key);
            if(old!=prior.end()&&old->second.host_id==binding.host_id&&old->second.local_id==binding.local_id)
                result.confirmed.push_back({binding.host_id,binding.local_id});
            else ++result.pending;
        }
        owner=h;map=scope;revision=rev;sampled=now;prior=std::move(next);
        return result;
    }
};
}
