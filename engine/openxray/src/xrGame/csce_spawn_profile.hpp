#pragma once
#include "csce_world_adapter.hpp"
#include <chrono>
#include <map>
#include <mutex>
#include <string>

namespace csce_spawn_profile {
using Clock=std::chrono::steady_clock;
using Entity=csce_adapter::Entity;
inline std::string key(const std::string& section,const std::string& name){
    if(!csce_detail::token(section)||!csce_detail::token(name)||section=="-"||name=="-")return {};
    return section+"|"+name;
}
inline bool eligible(const Entity& e,const std::string& scope){
    const auto& d=e.detail;
    return e.kind=="npc"&&e.level==scope&&e.alive&&csce_adapter::valid(e)&&
        d.present&&d.extended&&!d.story&&!d.flags&&!key(d.section,d.name).empty()&&
        d.model!="-"&&d.profile.present&&csce_detail::profile_ok(d.profile)&&
        !d.display_name.empty()&&csce_detail::display_name_ok(d.display_name);
}
inline bool agrees(const Entity& a,const Entity& b){
    return a.id==b.id&&a.detail.instance==b.detail.instance&&a.level==b.level&&a.kind==b.kind&&a.group==b.group&&
        csce_detail::same_identity(a.detail,b.detail)&&a.detail.model==b.detail.model&&
        a.detail.squad==b.detail.squad&&a.detail.subgroup==b.detail.subgroup&&
        a.detail.display_name==b.detail.display_name&&
        csce_detail::equal_profile(a.detail.profile,b.detail.profile);
}
struct Grant {
    unsigned owner=0;
    uint64_t revision=0,generation=0;
    Entity entity={};
};
// Pure values only. Cache is scoped to the current guest session, map and
// two distinct host snapshots, with bounded coalescing for tagged instances.
// Same-revision reads never renew its lease.
class Catalogue {
    mutable std::mutex mutex_;
    unsigned owner_=0;
    uint64_t revision_=0,generation_=0;
    std::string scope_;
    Clock::time_point sampled_{};
    std::map<std::string,Entity> previous_,confirmed_;
    void clear_locked(){
        ++generation_;owner_=0;revision_=0;scope_.clear();sampled_={};
        previous_.clear();confirmed_.clear();
    }
    bool fresh(Clock::time_point now)const{
        return owner_&&now>=sampled_&&now-sampled_<=std::chrono::seconds(3);
    }
public:
    void clear(){std::lock_guard<std::mutex> l(mutex_);clear_locked();}
    void update(unsigned owner,uint64_t rev,const std::string& scope,
        const std::map<unsigned,Entity>& records,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex_);
        if(!owner||!rev||!csce_adapter::token(scope)){clear_locked();return;}
        if(owner_!=owner||scope_!=scope||!fresh(now))clear_locked();
        if(owner_&&rev<=revision_)return;
        if(!owner_||rev-revision_!=1){
            // Live pose snapshots can be coalesced by the bridge. Retain
            // only incarnation-tagged evidence over a short bounded gap.
            if(!owner_||rev-revision_>3||now-sampled_>std::chrono::milliseconds(1500))
                previous_.clear();
            else for(auto it=previous_.begin();it!=previous_.end();){
                if(!it->second.detail.instance)it=previous_.erase(it);
                else ++it;
            }
        }
        std::map<std::string,unsigned> names;
        std::map<std::string,Entity> next;
        confirmed_.clear();
        for(const auto& item:records){
            const auto& e=item.second;
            if(e.level==scope&&e.detail.present&&e.detail.name!="-")++names[e.detail.name];
        }
        for(const auto& item:records){
            const auto& e=item.second;
            if(!item.first||item.first!=e.id||!eligible(e,scope)||names[e.detail.name]!=1)continue;
            const auto k=key(e.detail.section,e.detail.name);
            auto it=previous_.find(k);
            if(it!=previous_.end()&&agrees(it->second,e))confirmed_.emplace(k,e);
            next.emplace(k,e);
        }
        previous_=std::move(next);owner_=owner;revision_=rev;scope_=scope;sampled_=now;
    }
    Grant find(const std::string& scope,const std::string& section,const std::string& name,
        Clock::time_point now=Clock::now())const{
        std::lock_guard<std::mutex> l(mutex_);
        if(!fresh(now)||scope!=scope_)return {};
        const auto it=confirmed_.find(key(section,name));
        if(it==confirmed_.end())return {};
        return {owner_,revision_,generation_,it->second};
    }
    bool current(const Grant& g,Clock::time_point now=Clock::now())const{
        std::lock_guard<std::mutex> l(mutex_);
        if(!g.owner||!fresh(now)||g.owner!=owner_||g.revision!=revision_||g.generation!=generation_||
           !eligible(g.entity,scope_))return false;
        const auto it=confirmed_.find(key(g.entity.detail.section,g.entity.detail.name));
        return it!=confirmed_.end()&&agrees(it->second,g.entity);
    }
};
inline Catalogue catalogue;
}
