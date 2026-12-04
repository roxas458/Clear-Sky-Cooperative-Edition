#pragma once
// Client-side confirmation of already-loaded, uniquely matched NPCs.
// Uses the indexed identity helpers installed by the 0.16.8 overlay.
#include "cst_native_npc.hpp"
#include "cst_ai_authority.hpp"
#include <set>
#include <chrono>
#include <map>
#include <string>
#include <vector>
#include <utility>

namespace cst_npc_binding {
using Clock=std::chrono::steady_clock;
using Entity=cst_native::Entity;
inline bool state_eligible(const Entity& local,const Entity& host){
    return (host.kind=="npc"||host.kind=="mutant")&&
        cst_native::identity(local,host)&&local.alive&&
        local.detail.extended&&host.detail.extended&&
        !local.detail.story&&!host.detail.story&&!local.detail.flags&&!host.detail.flags&&
        cst_adapter::valid(local)&&cst_adapter::valid(host)&&
        // Never infer death from absence. Only the existing native mutant
        // life-end path is supported; human death and resurrection are not.
        (host.alive||(host.kind=="mutant"&&host.detail.health<=.001f));
}
inline bool eligible(const Entity& local,const Entity& host){
    return state_eligible(local,host)&&host.alive;
}
// A managed idle grant must not arrest position convergence prematurely.
inline bool position_aligned(const Entity& local,const Entity& host){
    const float dx=local.x-host.x,dy=local.y-host.y,dz=local.z-host.z;
    const float d2=dx*dx+dy*dy+dz*dz;
    return std::isfinite(d2)&&d2<.45f*.45f;
}
struct Binding {
    unsigned host_id=0,local_id=0,host_alive=0;
    bool stationary=false;
    float x=0,y=0,z=0,health=0;
};
struct Result {
    std::vector<cst_native::Match> confirmed;
    std::set<unsigned> stationary,health_confirmed;
    unsigned pending=0,unmatched=0,excluded=0;
};
class Confirmations {
    unsigned owner=0;
    uint64_t revision=0;
    std::string map;
    Clock::time_point sampled{};
    std::map<std::string,Binding> prior;
    unsigned guest_only_=0;
public:
    void clear(){owner=0;revision=0;map.clear();sampled={};prior.clear();guest_only_=0;}
    unsigned guest_only()const{return guest_only_;}
    Result update(unsigned h,uint64_t rev,const std::string& scope,
        const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local,
        Clock::time_point now=Clock::now()){
        Result result;
        if(!h||!rev||!cst_adapter::token(scope)){clear();return result;}
        if(h!=owner||scope!=map||now<sampled||now-sampled>std::chrono::seconds(3))clear();
        if(owner&&rev<=revision)return result;
        // A missing revision could have contained an unload or ambiguity.
        // Require two consecutive observations before applying a state.
        if(owner&&rev-revision!=1)prior.clear();
        // Count ambiguity across all groups, including dead and excluded NPCs.
        // Never bind two local objects to one host ID or use proximity as identity.
        cst_native::IdentityIndex hosts,guests;
        for(const auto& item:remote)hosts.add(item.second,false);
        for(const auto& e:local)guests.add(e,false);
        // Diagnostic only: a local unique exact identity not seen in this
        // host sample may still exist outside its loaded scope or coverage.
        // Never authorize deletion from this count.
        guest_only_=0;
        for(const auto& e:local){
            if((e.kind!="npc"&&e.kind!="mutant")||e.level!=scope)continue;
            const auto key=cst_native::identity_key(e,false);
            if(!key.empty()&&guests.unique(key)==&e&&!hosts.rows.count(key))++guest_only_;
        }
        std::map<std::string,Binding> next;
        for(const auto& item:remote){
            const auto& a=item.second;
            if(a.kind!="npc"&&a.kind!="mutant")continue;
            const auto key=cst_native::identity_key(a,false);
            const auto* b=guests.unique(key);
            if(key.empty()||a.level!=scope||hosts.unique(key)!=&a||!b||!b->id||!item.first){
                ++result.unmatched;continue;
            }
            if(!state_eligible(*b,a)){++result.excluded;continue;}
            const Binding binding{item.first,b->id,a.alive,a.alive&&a.detail.speed<.1f,a.x,a.y,a.z,a.detail.health};
            next.emplace(key,binding);
            const auto old=prior.find(key);
            if(old!=prior.end()&&old->second.host_id==binding.host_id&&old->second.local_id==binding.local_id&&old->second.host_alive==binding.host_alive){
                result.confirmed.push_back({binding.host_id,binding.local_id});
                const auto& p=old->second;
                if(binding.host_alive&&std::abs(p.health-binding.health)<=.025f)
                    result.health_confirmed.insert(binding.host_id);
                if(p.stationary&&binding.stationary&&cst_ai_authority::settled(p.x,p.y,p.z,binding.x,binding.y,binding.z))
                    result.stationary.insert(binding.host_id);
            }else ++result.pending;
        }
        owner=h;map=scope;revision=rev;sampled=now;prior=std::move(next);
        return result;
    }
};
}
