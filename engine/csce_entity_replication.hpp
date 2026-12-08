#pragma once
#include "csce_zone_census.hpp"
#include <deque>
#include <map>
#include <set>
#include <string>
namespace csce_entity {
// Only the existing offline free-movement subset is eligible. No raw
// coordinates, story objects, squad members or online mutations.
inline bool candidate(const csce_zone::Row& r,const std::string& scope){
    if(!csce_zone::valid(r)||r.level==scope||r.name=="unknown"||r.team==255)return false;
    if(r.kind=="npc"){
        if(!csce_zone::human_appearance(r))return false;
    }else if(r.kind!="mutant"||!r.free_movement)return false;
    // The local native factory uses section + zero-padded numeric ID for
    // dynamically spawned names. Reject arbitrary scripted names.
    if(r.name.rfind(r.section,0)!=0)return false;
    const auto suffix=r.name.substr(r.section.size());
    return suffix.size()>=4&&suffix.size()<=5&&suffix.find_first_not_of("0123456789")==std::string::npos;
}
inline bool same(const csce_zone::Row& a,const csce_zone::Row& b){
    return csce_zone::key(a)==csce_zone::key(b)&&a.graph==b.graph&&a.level==b.level&&a.team==b.team&&
        (a.kind!="npc"||csce_detail::equal(a.appearance,b.appearance));
}
// A rolling creation budget prevents a permanent population ceiling.
// Keep it across map changes and reconnects; steady-clock time is local.
class CreationBudget {
    std::deque<csce_zone::Clock::time_point> recent_;
public:
    bool available(csce_zone::Clock::time_point now=csce_zone::Clock::now()){
        if(!recent_.empty()&&now<recent_.back())return false;
        while(!recent_.empty()&&now-recent_.front()>=std::chrono::seconds(30))
            recent_.pop_front();
        return recent_.size()<8;
    }
    bool record(csce_zone::Clock::time_point now=csce_zone::Clock::now()){
        if(!available(now))return false;
        recent_.push_back(now);return true;
    }
};
// Death observations are authority-scoped and independent of temporary
// missing or partial local rosters. A native name is not an incarnation ID:
// suppress ambiguous re-use rather than silently recreate a dead human.
class HumanLifecycle {
    unsigned owner_=0;
    uint64_t revision_=0,g0_=0,g1_=0;
    unsigned vertices_=0;
    std::set<std::string> dead_;
    bool saturated_=false;
public:
    void clear(){owner_=vertices_=0;revision_=g0_=g1_=0;dead_.clear();saturated_=false;}
    void observe(const csce_zone::Snapshot& snapshot){
        const auto& c=snapshot.census;
        if(!snapshot.owner||!snapshot.revision||!c.complete||!csce_zone::valid(c))return;
        if(owner_!=snapshot.owner||g0_!=c.guid0||g1_!=c.guid1||vertices_!=c.vertices){
            clear();owner_=snapshot.owner;g0_=c.guid0;g1_=c.guid1;vertices_=c.vertices;
        }
        if(snapshot.revision<=revision_)return;
        revision_=snapshot.revision;
        std::map<std::string,unsigned> keys,names;
        for(const auto& r:c.rows){++keys[csce_zone::key(r)];++names[r.name];}
        for(const auto& r:c.rows){
            if(r.kind!="npc"||r.alive||r.story||r.name=="unknown"||
               keys.at(csce_zone::key(r))!=1||names.at(r.name)!=1)continue;
            // Do not infer death from an omitted row or a partial census.
            if(dead_.size()>=4096&&!dead_.count(r.name)){saturated_=true;continue;}
            dead_.insert(r.name);
        }
    }
    bool blocks(const csce_zone::Row& r)const{
        return r.kind=="npc"&&(saturated_||dead_.count(r.name)!=0);
    }
};
struct Decisions {
    std::map<std::string,csce_zone::Row> create;
    std::set<std::string> withdraw,retire_humans;
};
class Tracker {
    unsigned owner=0;uint64_t revision=0,g0=0,g1=0;
    std::string scope;
    std::map<std::string,csce_zone::Row> previous;
    std::map<std::string,unsigned> absent;
    std::set<std::string> issued,previous_missing;
    HumanLifecycle lifecycle;
    // Creation receipts survive invalid census windows and level changes
    // within one authority/graph. They never survive a new session/host.
    unsigned issued_owner=0,issued_vertices=0;
    uint64_t issued_g0=0,issued_g1=0;
public:
    void invalidate(){owner=0;revision=g0=g1=0;scope.clear();previous.clear();absent.clear();previous_missing.clear();}
    void clear(){invalidate();issued.clear();issued_owner=issued_vertices=0;issued_g0=issued_g1=0;lifecycle.clear();}
    Decisions update(const csce_zone::Census& local,const csce_zone::Snapshot& host,
                     const std::set<std::string>& owned){
        Decisions out;
        const auto& remote=host.census;
        if(csce_zone::compatible(local,remote)&&local.scope==remote.scope)lifecycle.observe(host);
        if(!host.owner||!host.revision||!local.complete||!remote.complete||
           !csce_zone::valid(local)||!csce_zone::valid(remote)||!csce_zone::compatible(local,remote)||
           local.scope!=remote.scope){invalidate();return out;}
        if(issued_owner!=host.owner||issued_g0!=remote.guid0||issued_g1!=remote.guid1||
           issued_vertices!=remote.vertices){
            invalidate();issued.clear();
            issued_owner=host.owner;issued_g0=remote.guid0;issued_g1=remote.guid1;issued_vertices=remote.vertices;
        }
        if(owner!=host.owner||scope!=remote.scope||g0!=remote.guid0||g1!=remote.guid1)invalidate();
        if(owner&&host.revision<=revision)return out;
        const bool consecutive=owner&&host.revision-revision==1;
        if(!consecutive){previous.clear();absent.clear();previous_missing.clear();}
        std::map<std::string,csce_zone::Row> rows,local_rows;
        std::map<std::string,unsigned> remote_keys,remote_names,local_keys,local_names;
        // Isolate ambiguity to the affected identities and names. A duplicate
        // unrelated squad or NPC must not block every independent replica.
        for(const auto& r:remote.rows){
            const auto key=csce_zone::key(r);
            ++remote_keys[key];++remote_names[r.name];rows.emplace(key,r);
        }
        for(const auto& r:local.rows){
            const auto key=csce_zone::key(r);
            ++local_keys[key];++local_names[r.name];local_rows.emplace(key,r);
        }
        for(auto it=rows.begin();it!=rows.end();){
            if(remote_keys.at(it->first)!=1||remote_names.at(it->second.name)!=1)it=rows.erase(it);
            else ++it;
        }
        // Require independent evidence of local absence in both samples,
        // not just two stable host records. A just-unloaded local object
        // or a disappearing name collision must restart confirmation.
        std::set<std::string> missing;
        for(const auto& item:rows){
            const auto& key=item.first;const auto& r=item.second;
            if(lifecycle.blocks(r)||!candidate(r,local.scope)||local_keys.count(key)||local_names.count(r.name)||owned.count(key)||issued.count(key))continue;
            missing.insert(key);
            const auto prior=previous.find(key);
            if(previous_missing.count(key)&&prior!=previous.end()&&candidate(prior->second,local.scope)&&same(prior->second,r))
                out.create.emplace(key,r);
        }
        // Absence is not a destruction event. Only allow withdrawal of
        // locally created replicas after three consecutive complete misses.
        // Never withdraw an original object or one explicitly present dead.
        for(const auto& key:owned){
            // Even an ambiguous host presence or a conflicting host name
            // is NOT absence. Verify the locally owned identity is unique.
            const auto found=local_rows.find(key);
            if(remote_keys.count(key)||found==local_rows.end()||local_keys.at(key)!=1||
               local_names.at(found->second.name)!=1||remote_names.count(found->second.name)){
                absent.erase(key);continue;
            }
            // Native online/offline switches and protected local states
            // must not accumulate evidence for physical removal.
            if(!candidate(found->second,local.scope)){absent.erase(key);continue;}
            auto& misses=absent[key];
            const bool newly_confirmed=misses==2;
            if(misses<3)++misses;
            if(misses>=3){
                // Human inventory and script ownership are not replicated
                // transactionally. Record a retirement request once, but
                // leave removal to a future explicit lifecycle protocol.
                if(found->second.kind=="npc"){
                    if(newly_confirmed)out.retire_humans.insert(key);
                }else out.withdraw.insert(key);
            }
        }
        previous_missing=std::move(missing);
        previous=std::move(rows);owner=host.owner;revision=host.revision;scope=remote.scope;
        g0=remote.guid0;g1=remote.guid1;return out;
    }
    void mark_created(const std::string& key){issued.insert(key);previous_missing.erase(key);}
    // Only the engine's successful withdrawal path may re-arm this key.
    // The engine rolling creation budget still applies.
    void mark_withdrawn(const std::string& key){issued.erase(key);absent.erase(key);previous.erase(key);previous_missing.erase(key);}
};
}
