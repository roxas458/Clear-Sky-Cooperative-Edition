#pragma once
// Server catalogue of validated host observations, not native entity ownership.
// No remote spawn, deletion, teleport or script mutations are authorized here.
#include "csce_zone_census.hpp"
#include "csce_dynamic_world.hpp"
#include "csce_object_reservation.hpp"
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <tuple>
namespace csce_unified {
using Clock=std::chrono::steady_clock;
constexpr unsigned page_limit=128,event_limit=128;
struct Observation {
    std::string key,kind,section,name,map;
    uint64_t story=0;
    unsigned graph=0,online=0,alive=0,members=0,state=0;
    unsigned team=255;
    std::string site="-",squad="-";
    int native_community=-1;
    unsigned native_task=0;
};
inline Observation from(const csce_zone::Row& r){
    return {csce_zone::key(r),r.kind,r.section,r.name,r.level,r.story,
        r.graph,r.online,r.alive,r.members,0,r.team,r.site,r.squad,r.native_community,r.native_task};
}
inline Observation from(const csce_dynamic::Row& r,const std::string& map){
    return {csce_dynamic::key(r),r.kind,r.section,r.name,map,r.story,
        0,1,1,r.count,r.state};
}
inline bool changed(const Observation& a,const Observation& b){
    return a.map!=b.map||a.graph!=b.graph||a.online!=b.online||
        a.alive!=b.alive||a.members!=b.members||a.state!=b.state||
        a.team!=b.team||a.site!=b.site||a.squad!=b.squad||
        a.native_community!=b.native_community||a.native_task!=b.native_task;
}
struct Entry {
    uint64_t id=0;
    Observation row;
    unsigned absent=0;
    bool visible=false;
};
struct Event {uint64_t seq=0,id=0;std::string type;};
struct NpcEvent {
    uint64_t seq=0,id=0;
    std::string type,map;
    unsigned graph=0,online=0,alive=0;
};
constexpr unsigned npc_page_limit=64,npc_event_limit=256;
using SiteKey=std::pair<std::string,std::string>; // map, native smart terrain name
using SiteTeams=std::map<unsigned,std::set<std::string>>;
using Sites=std::map<SiteKey,SiteTeams>;
struct SiteEvent {
    uint64_t seq=0,revision=0;
    SiteKey site;
    std::string type;
    unsigned before=0,after=0;
};
inline unsigned population(const SiteTeams& teams){
    unsigned n=0;for(const auto& team:teams)n+=static_cast<unsigned>(team.second.size());return n;
}
inline const char* presence(const SiteTeams& teams){
    if(teams.empty())return "unobserved";
    if(teams.count(255))return "unknown_team";
    return teams.size()==1?"single_team":"multiple_teams";
}
// Native faction affiliation is a distinct observation from engine team.
// Stable membership is based on registry observation IDs, not headcounts.
using FactionKey=std::tuple<std::string,std::string,int>;
using FactionSites=std::map<FactionKey,std::set<uint64_t>>;
struct FactionEvent {
    uint64_t seq=0,revision=0;
    FactionKey site;
    unsigned before=0,after=0,joined=0,left=0;
};
class Stream {
    std::string prefix,scope;
    unsigned limit,ttl,owner=0;
    uint64_t guid0=0,guid1=0,epoch=0,revision=0,next_id=1,next_event=1;
    Clock::time_point at{};
    bool complete=false,overflow=false,suspended=false;
    unsigned duplicates=0;
    std::map<std::string,Entry> entries;
    std::deque<Event> events;
    std::deque<NpcEvent> npc_events;
    uint64_t npc_next=1;
    Sites site_pending,site_stable;
    std::deque<SiteEvent> site_events;
    uint64_t site_next=1,site_sample_revision=0;
    bool site_ready=false,site_baseline=false;
    FactionSites faction_pending,faction_stable;
    std::deque<FactionEvent> faction_events;
    uint64_t faction_next=1,faction_sample_revision=0;
    bool faction_ready=false,faction_baseline=false;
    void reset_faction_sample(){
        faction_pending.clear();faction_sample_revision=0;faction_ready=false;
    }
    void observe_factions(){
        if(prefix!="A"||!complete||overflow||duplicates){reset_faction_sample();return;}
        std::map<std::string,unsigned> names;
        for(const auto& item:entries)if(item.second.visible)++names[item.second.row.name];
        for(const auto& name:names)if(name.first=="unknown"||name.second!=1){
            reset_faction_sample();return;
        }
        FactionSites current;
        for(const auto& item:entries){
            const auto& e=item.second;const auto& a=e.row;
            if(!e.visible||a.kind!="npc"||!a.alive)continue;
            // No known faction or terrain means no confirmed full roster.
            if(a.native_community<0||a.site=="unknown"){reset_faction_sample();return;}
            if(a.site=="-")continue;
            current[{a.map,a.site,a.native_community}].insert(e.id);
        }
        const bool confirmed=faction_sample_revision&&
            revision-faction_sample_revision==1&&current==faction_pending;
        faction_pending=current;faction_sample_revision=revision;faction_ready=confirmed;
        if(!confirmed)return;
        if(faction_baseline){
            std::set<FactionKey> keys;
            for(const auto& row:faction_stable)keys.insert(row.first);
            for(const auto& row:current)keys.insert(row.first);
            for(const auto& key:keys){
                const auto old=faction_stable.find(key),now=current.find(key);
                const std::set<uint64_t> empty;
                const auto& a=old==faction_stable.end()?empty:old->second;
                const auto& b=now==current.end()?empty:now->second;
                if(a==b)continue;
                unsigned joined=0,left=0;
                for(auto id:b)if(!a.count(id))++joined;
                for(auto id:a)if(!b.count(id))++left;
                faction_events.push_back({faction_next++,revision,key,
                    static_cast<unsigned>(a.size()),static_cast<unsigned>(b.size()),joined,left});
                if(faction_events.size()>event_limit)faction_events.pop_front();
            }
        }
        faction_stable=std::move(current);faction_baseline=true;
    }
    void reset_site_sample(){site_pending.clear();site_sample_revision=0;site_ready=false;}
    Sites sampled_sites(bool& trustworthy)const{
        Sites current;trustworthy=!duplicates;
        std::map<std::string,unsigned> names;
        for(const auto& item:entries)if(item.second.visible)++names[item.second.row.name];
        for(const auto& item:entries){
            const auto& e=item.second;const auto& a=e.row;
            if(!e.visible||a.kind!="npc"||!a.alive)continue;
            if(a.name=="unknown"||names[a.name]!=1||a.site=="unknown"){trustworthy=false;continue;}
            if(a.site=="-")continue;
            current[{a.map,a.site}][a.team].insert(a.key);
        }
        return current;
    }
    void observe_sites(){
        if(prefix!="A"||!complete||overflow||duplicates){reset_site_sample();return;}
        bool trustworthy=false;auto current=sampled_sites(trustworthy);
        if(!trustworthy){reset_site_sample();return;}
        // Two consecutive complete observations must agree. Absence of a
        // smart-terrain affiliation is NOT proof of capture or vacancy.
        const bool confirmed=site_sample_revision&&revision-site_sample_revision==1&&current==site_pending;
        site_pending=current;site_sample_revision=revision;site_ready=confirmed;
        if(!confirmed)return;
        if(site_baseline){
            std::set<SiteKey> keys;
            for(const auto& s:site_stable)keys.insert(s.first);
            for(const auto& s:current)keys.insert(s.first);
            for(const auto& key:keys){
                const auto old=site_stable.find(key),now=current.find(key);
                const SiteTeams empty;
                const auto& a=old==site_stable.end()?empty:old->second;
                const auto& b=now==current.end()?empty:now->second;
                if(a==b)continue;
                const char* type=a.empty()?"affiliation_observed":b.empty()?"affiliation_unobserved":"roster_changed";
                site_events.push_back({site_next++,revision,key,type,population(a),population(b)});
                if(site_events.size()>event_limit)site_events.pop_front();
            }
        }
        site_stable=std::move(current);site_baseline=true;
    }
    bool npc(const Entry& e)const{
        return prefix=="A"&&(e.row.kind=="npc"||e.row.kind=="mutant");
    }
    void life(const char* type,const Entry& e){
        if(!npc(e))return;
        npc_events.push_back({npc_next++,e.id,type,e.row.map,e.row.graph,e.row.online,e.row.alive});
        if(npc_events.size()>npc_event_limit)npc_events.pop_front();
    }
    void push(const char* type,uint64_t id){
        events.push_back({next_event++,id,type});
        if(events.size()>event_limit)events.pop_front();
    }
public:
    Stream(std::string p,unsigned cap,unsigned age):prefix(std::move(p)),limit(cap),ttl(age){}
    void clear(){
        if(owner){++epoch;++revision;}
        owner=0;scope.clear();guid0=guid1=0;at={};complete=false;overflow=false;suspended=false;
        duplicates=0;entries.clear();events.clear();npc_events.clear();npc_next=1;
        reset_site_sample();site_stable.clear();site_events.clear();site_next=1;site_baseline=false;
        reset_faction_sample();faction_stable.clear();faction_events.clear();
        faction_next=1;faction_baseline=false;
    }
    // A map unload suspends A-Life queries immediately. The next fresh
    // census on a DIFFERENT map may reuse observed identity in the same graph.
    // Same-map reload, host change and timeout start a new generation.
    void suspend(){
        if(prefix!="A"){clear();return;}
        if(owner&&!suspended){suspended=true;++revision;reset_site_sample();reset_faction_sample();}
    }
    bool available()const{return owner&&!suspended;}
    void expire(unsigned host,Clock::time_point now=Clock::now()){
        if(owner&&(owner!=host||now<at||
           now-at>std::chrono::seconds(suspended?30:ttl)))clear();
    }
    void ingest(unsigned host,const std::string& map,uint64_t g0,uint64_t g1,bool full,
                const std::vector<Observation>& observations,Clock::time_point now=Clock::now()){
        if(!host||map.empty())return;
        expire(host,now);
        if(owner&&(guid0!=g0||guid1!=g1||(suspended&&scope==map)||
                   (prefix!="A"&&scope!=map)))clear();
        const bool baseline=!owner;
        if(baseline){++epoch;owner=host;guid0=g0;guid1=g1;}
        if(scope!=map){reset_site_sample();reset_faction_sample();}
        scope=map;suspended=false;
        at=now;++revision;duplicates=0;overflow=false;
        std::map<std::string,const Observation*> unique;
        std::set<std::string> ambiguous;
        std::map<std::string,unsigned> native_names;
        for(const auto& row:observations){
            if(row.key.empty()){full=false;continue;}
            if(prefix=="A")++native_names[row.name];
            if(!unique.emplace(row.key,&row).second)ambiguous.insert(row.key);
        }
        // A native name is registry-wide, even when keys, sections or
        // story IDs differ. Hide every aliased row rather than publishing
        // competing identities as authoritative NPCs.
        if(prefix=="A")for(const auto& item:unique){
            const auto& name=item.second->name;
            if(name.empty()||name=="unknown"||native_names[name]!=1)ambiguous.insert(item.first);
        }
        duplicates=static_cast<unsigned>(ambiguous.size());
        for(const auto& key:ambiguous)unique.erase(key);
        // Ambiguity is uncertainty, not a despawn. Forget the binding for
        // that key so a later unique observation cannot inherit its ID.
        for(const auto& key:ambiguous){
            auto it=entries.find(key);
            if(it!=entries.end()){life("ambiguous",it->second);entries.erase(it);}
        }
        complete=full&&ambiguous.empty()&&observations.size()<=limit;
        bool reliable_absence=complete;
        if(prefix=="A")for(const auto& name:native_names)
            if(name.first=="unknown"||name.first.empty()||name.second!=1)reliable_absence=false;
        for(auto it=entries.begin();it!=entries.end();){
            auto& e=it->second;
            auto current=unique.find(it->first);
            if(current!=unique.end()){
                // A story key alone is insufficient to identify a native
                // object when its engine name has changed. Retire the old
                // observation ID without inferring death or resurrection.
                if(prefix=="A"&&e.row.name!=current->second->name){
                    life("identity_changed",e);push("identity_changed",e.id);
                    it=entries.erase(it);continue;
                }
                if(e.visible&&changed(e.row,*current->second))push("changed",e.id);
                const auto old=e.row;
                const bool was_visible=e.visible;
                e.row=*current->second;e.visible=true;e.absent=0;
                if(!was_visible)life("reobserved",e);
                if(old.alive!=e.row.alive)life(e.row.alive?"alive_observed":"death_observed",e);
                if(old.online!=e.row.online)life(e.row.online?"online":"offline",e);
                if(old.team!=e.row.team)life("team_changed",e);
                if(old.native_community!=e.row.native_community)life("community_observed",e);
                if(old.native_task!=e.row.native_task)life("site_task_observed",e);
                if(old.squad!=e.row.squad)life("squad_changed",e);
                if(old.site!=e.row.site)life("site_changed",e);
                if(old.map!=e.row.map)life("map_changed",e);
                else if(old.graph!=e.row.graph)life("graph_changed",e);
                unique.erase(current);++it;continue;
            }
            if(e.visible)life("missing",e);
            e.visible=false;
            if(reliable_absence){
                if(++e.absent>=2){
                    // Two complete observations no longer contain this key.
                    // This is NOT a native destruction notification.
                    push("not_observed",e.id);life("not_observed",e);it=entries.erase(it);continue;
                }
            }else e.absent=0;
            ++it;
        }
        for(const auto& item:unique){
            if(entries.size()>=limit){overflow=true;complete=false;break;}
            Entry e;e.id=next_id++;e.row=*item.second;e.visible=true;
            const auto id=e.id;
            life(baseline?"baseline":"observed",e);
            entries.emplace(item.first,std::move(e));
            if(!baseline)push("observed",id);
        }
        observe_sites();observe_factions();
    }
    // Read-only, epoch/revision checked lifecycle view. Includes retained
    // unobserved entries so incomplete scans cannot be mistaken for death.
    std::string npc_info()const{
        if(!available())return "NPCINFO 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" 0 - 0 0 0 0 0 1 0";
        unsigned retained=0,visible=0;
        for(const auto& item:entries)if(npc(item.second)){++retained;if(item.second.visible)++visible;}
        std::ostringstream s;
        s<<"NPCINFO 1 "<<epoch<<' '<<revision<<' '<<owner<<' '
         <<(scope.empty()?"-":scope)<<' '<<complete<<' '<<visible<<' '<<retained<<' '
         <<duplicates<<' '<<overflow<<' '<<(npc_events.empty()?npc_next:npc_events.front().seq)<<' '<<npc_next-1;
        return s.str();
    }
    std::string npc_page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(!available())return "ERR npc_unavailable";
        if(e!=epoch||r!=revision)return "ERR npc_revision";
        if(!count||count>npc_page_limit)return "ERR npc_page";
        unsigned total=0,i=0,n=0;
        for(const auto& item:entries)if(npc(item.second))++total;
        if(offset>total)return "ERR npc_page";
        std::ostringstream rows;
        for(const auto& item:entries){
            const auto& v=item.second;if(!npc(v))continue;
            if(i++<offset)continue;if(n>=count)break;
            const auto& a=v.row;
            rows<<" | A"<<v.id<<' '<<a.kind<<' '<<a.section<<' '<<a.name<<' '<<a.map<<' '
                <<a.story<<' '<<a.graph<<' '<<a.online<<' '<<a.alive<<' '<<v.visible<<' '<<v.absent;
            ++n;
        }
        return "NPCPAGE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(offset)+" "+std::to_string(n)+" "+std::to_string(total)+rows.str();
    }
    std::string npc_history(uint64_t e,uint64_t after,unsigned count)const{
        if(!available())return "ERR npc_unavailable";
        if(e!=epoch||after>=npc_next)return "ERR npc_revision";
        if(!count||count>npc_page_limit)return "ERR npc_page";
        if(!npc_events.empty()&&after<npc_events.front().seq-1)return "ERR npc_history_gap";
        std::ostringstream rows;unsigned n=0;uint64_t cursor=after;
        for(const auto& v:npc_events)if(v.seq>after&&n<count){
            ++n;cursor=v.seq;
            rows<<" | "<<v.seq<<' '<<v.type<<" A"<<v.id<<' '<<v.map<<' '<<v.graph<<' '<<v.online<<' '<<v.alive;
        }
        return "NPCEVENTS 1 "+std::to_string(epoch)+" "+std::to_string(cursor)+" "+
            std::to_string(npc_next-1)+" "+std::to_string(n)+rows.str();
    }
    // Shared view reuses the A stream IDs and its existing epoch/revision.
    // Counts describe the sampled catalogue, not unsampled population.
    std::string shared_info()const{
        if(prefix!="A"||!available())return "ERR alife_unavailable";
        unsigned online=0,offline=0,dead=0,squads=0,missing=0;
        for(const auto& item:entries){
            const auto& e=item.second;
            if(!e.visible){++missing;continue;}
            if(e.row.kind=="squad"){++squads;continue;}
            if(!npc(e))continue;
            if(!e.row.alive)++dead;
            else if(e.row.online)++online;
            else ++offline;
        }
        std::ostringstream s;
        s<<"ALIFESHARED 1 "<<epoch<<' '<<revision<<' '<<owner<<' '<<scope<<' '<<complete
         <<' '<<online<<' '<<offline<<' '<<dead<<' '<<squads<<' '<<missing<<' '<<entries.size()
         <<' '<<duplicates<<' '<<overflow;
        return s.str();
    }
    std::string shared_page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(prefix!="A"||!available())return "ERR alife_unavailable";
        if(e!=epoch||r!=revision)return "ERR alife_revision";
        if(!count||count>npc_page_limit||offset>entries.size())return "ERR alife_page";
        // Only report an observed squad link where the named squad is
        // uniquely represented in the entire current visible sample.
        // Partial coverage cannot establish actual authoritative membership.
        std::map<std::string,std::pair<unsigned,const Entry*>> groups;
        std::map<std::string,unsigned> names;
        for(const auto& item:entries)if(item.second.visible)++names[item.second.row.name];
        for(const auto& item:entries){
            const auto& v=item.second;
            if(v.visible&&v.row.kind=="squad"){auto& g=groups[v.row.name];++g.first;g.second=&v;}
        }
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& item:entries){
            const auto& v=item.second;const auto& a=v.row;
            if(i++<offset)continue;if(n>=count)break;
            uint64_t squad_id=0;
            if(!duplicates&&v.visible&&npc(v)&&a.squad!="-"){
                const auto found=groups.find(a.squad);
                if(found!=groups.end()&&found->second.first==1&&names[a.name]==1&&names[a.squad]==1&&a.name!="unknown"&&a.squad!="unknown"){
                    const auto* group=found->second.second;
                    if(group->row.map==a.map&&(group->row.team==255||group->row.team==a.team))squad_id=group->id;
                }
            }
            rows<<" | A"<<v.id<<' '<<a.kind<<' '<<a.section<<' '<<a.name<<' '<<a.map<<' '
                <<a.story<<' '<<a.graph<<' '<<a.team<<' '<<a.online<<' '<<a.alive<<' '
                <<a.members<<' '<<a.site<<' '<<a.squad<<' '<<(squad_id?"A"+std::to_string(squad_id):"-")
                <<' '<<v.visible<<' '<<v.absent;
            ++n;
        }
        return "ALIFEPAGE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(offset)+" "+std::to_string(n)+" "+std::to_string(entries.size())+rows.str();
    }
    // Same A IDs, one read-only projection of the current census. The
    // declared native roster size and the observed links are separate.
    struct Squad {
        const Entry* group=nullptr;
        std::vector<const Entry*> members;
        bool ambiguous=false;
        const char* status(bool full)const{
            if(!group->visible)return "unobserved";
            if(ambiguous)return "ambiguous";
            if(!full||members.size()!=group->row.members)return "partial";
            return "aligned";
        }
    };
    std::map<uint64_t,Squad> squads()const{
        std::map<uint64_t,Squad> result;
        std::map<std::string,std::vector<uint64_t>> by_name;
        std::map<std::string,unsigned> names;
        for(const auto& item:entries)if(item.second.visible)++names[item.second.row.name];
        for(const auto& item:entries){
            const auto& e=item.second;
            if(e.row.kind!="squad")continue;
            result[e.id].group=&e;
            if(e.visible)by_name[e.row.name].push_back(e.id);
        }
        for(const auto& n:by_name)if(n.second.size()!=1||names[n.first]!=1||n.first=="unknown")
            for(auto id:n.second)result.at(id).ambiguous=true;
        for(const auto& item:entries){
            const auto& e=item.second;
            if(!e.visible||!npc(e)||e.row.squad=="-"||duplicates)continue;
            const auto found=by_name.find(e.row.squad);
            if(found==by_name.end()||found->second.size()!=1)continue;
            auto& g=result.at(found->second.front());
            // Different levels can be observed while a group is switching.
            // Retain the uncertainty rather than guessing membership.
            if(names[e.row.name]!=1||e.row.name=="unknown"||g.group->row.map!=e.row.map||
               (g.group->row.team!=255&&g.group->row.team!=e.row.team)){
                g.ambiguous=true;continue;
            }
            g.members.push_back(&e);
        }
        if(duplicates)for(auto& item:result)item.second.ambiguous=true;
        return result;
    }
    std::string squad_info()const{
        if(prefix!="A"||!available())return "ERR squad_unavailable";
        const auto groups=squads();
        unsigned visible=0,aligned=0,partial=0,ambiguous=0,linked=0;
        for(const auto& item:groups){
            const auto& g=item.second;
            if(!g.group->visible)continue;
            ++visible;linked+=static_cast<unsigned>(g.members.size());
            const std::string status=g.status(complete&&!overflow);
            if(status=="aligned")++aligned;
            else if(status=="ambiguous")++ambiguous;
            else ++partial;
        }
        std::ostringstream s;
        s<<"SQUADINFO 1 "<<epoch<<' '<<revision<<' '<<owner<<' '<<scope<<' '<<(complete&&!overflow)
         <<' '<<visible<<' '<<groups.size()<<' '<<aligned<<' '<<partial<<' '<<ambiguous<<' '<<linked;
        return s.str();
    }
    std::string squad_page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(prefix!="A"||!available())return "ERR squad_unavailable";
        if(e!=epoch||r!=revision)return "ERR squad_revision";
        const auto groups=squads();
        if(!count||count>32||offset>groups.size())return "ERR squad_page";
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& item:groups){
            if(i++<offset)continue;if(n>=count)break;
            const auto& g=item.second;const auto& a=g.group->row;
            unsigned live=0,online=0;
            for(const auto* m:g.members)if(m->row.alive){++live;if(m->row.online)++online;}
            rows<<" | A"<<item.first<<' '<<a.name<<' '<<a.section<<' '<<a.map<<' '<<a.graph<<' '<<a.team
                <<' '<<a.online<<' '<<a.members<<' '<<g.members.size()<<' '<<live<<' '<<online
                <<' '<<g.status(complete&&!overflow);
            ++n;
        }
        return "SQUADPAGE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(offset)+" "+std::to_string(n)+" "+std::to_string(groups.size())+rows.str();
    }
    std::string squad_members(uint64_t e,uint64_t r,uint64_t id,unsigned offset,unsigned count)const{
        if(prefix!="A"||!available())return "ERR squad_unavailable";
        if(e!=epoch||r!=revision)return "ERR squad_revision";
        const auto groups=squads();const auto it=groups.find(id);
        if(it==groups.end())return "ERR squad_unknown";
        const auto& g=it->second;
        if(!g.group->visible||g.ambiguous)return "ERR squad_uncertain";
        if(!count||count>32||offset>g.members.size())return "ERR squad_page";
        std::ostringstream rows;unsigned n=0;
        for(std::size_t i=offset;i<g.members.size()&&n<count;++i){
            const auto& m=*g.members[i];const auto& a=m.row;
            rows<<" | A"<<m.id<<' '<<a.kind<<' '<<a.name<<' '<<a.map<<' '<<a.graph<<' '
                <<a.team<<' '<<a.online<<' '<<a.alive;
            ++n;
        }
        return "SQUADMEMBERS 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" A"+
            std::to_string(id)+" "+std::to_string(offset)+" "+std::to_string(n)+" "+
            std::to_string(g.members.size())+" "+g.status(complete&&!overflow)+rows.str();
    }
    // Read-only, revision-bound views of observed affiliation. Never
    // advertise ownership, hostility, reinforcements or empty bases.
    // Native community is distinct from s_team. Reached means the engine's
    // smart-terrain task flag is set; it is not proof of base ownership.
    std::string faction_page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(prefix!="A"||!available())return "ERR faction_unavailable";
        if(e!=epoch||r!=revision)return "ERR faction_revision";
        struct Counts {unsigned alive=0,dead=0,assigned=0,reached=0;};
        using Key=std::tuple<std::string,std::string,int>;
        std::map<Key,Counts> factions;
        std::map<std::string,unsigned> names;
        for(const auto& item:entries)if(item.second.visible)++names[item.second.row.name];
        bool reliable=complete&&!overflow&&!duplicates;
        unsigned unknown=0;
        for(const auto& item:entries){
            const auto& v=item.second;const auto& a=v.row;
            if(!v.visible||a.kind!="npc")continue;
            if(a.name=="unknown"||names[a.name]!=1){reliable=false;continue;}
            if(a.native_community<0){++unknown;continue;}
            if(a.site=="unknown")reliable=false;
            auto& c=factions[{a.map,a.site,a.native_community}];
            if(a.alive){
                ++c.alive;
                if(a.native_task==1)++c.assigned;
                if(a.native_task==2)++c.reached;
            }else ++c.dead;
        }
        if(!count||count>32||offset>factions.size())return "ERR faction_page";
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& item:factions){
            if(i++<offset)continue;if(n>=count)break;
            const auto& key=item.first;const auto& c=item.second;
            rows<<" | "<<std::get<0>(key)<<' '<<std::get<1>(key)<<' '<<std::get<2>(key)
                <<' '<<c.alive<<' '<<c.dead<<' '<<c.assigned<<' '<<c.reached;
            ++n;
        }
        return "FACTIONPAGE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            (reliable&&!unknown?"complete":"sampled")+" "+std::to_string(unknown)+" "+
            std::to_string(offset)+" "+std::to_string(n)+" "+std::to_string(factions.size())+rows.str();
    }
    // These are observations of affiliation, never actual control of a base.
    std::string faction_info()const{
        if(prefix!="A"||!available())return "ERR faction_unavailable";
        return "FACTIONINFO 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(owner)+" "+scope+" "+(faction_ready?"confirmed":"uncertain")+" "+
            std::to_string(faction_ready?faction_stable.size():0)+" "+std::to_string(faction_next-1);
    }
    std::string faction_stable_page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(prefix!="A"||!available())return "ERR faction_unavailable";
        if(e!=epoch||r!=revision)return "ERR faction_revision";
        if(!faction_ready)return "ERR faction_uncertain";
        if(!count||count>32||offset>faction_stable.size())return "ERR faction_page";
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& row:faction_stable){
            if(i++<offset)continue;if(n>=count)break;
            rows<<" | "<<std::get<0>(row.first)<<' '<<std::get<1>(row.first)<<' '<<
                std::get<2>(row.first)<<' '<<row.second.size();
            ++n;
        }
        return "FACTIONSTABLE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(offset)+" "+std::to_string(n)+" "+std::to_string(faction_stable.size())+rows.str();
    }
    std::string faction_history(uint64_t e,uint64_t after,unsigned count)const{
        if(prefix!="A"||!available())return "ERR faction_unavailable";
        if(e!=epoch||after>=faction_next)return "ERR faction_revision";
        if(!count||count>32)return "ERR faction_page";
        if(!faction_events.empty()&&after<faction_events.front().seq-1)return "ERR faction_history_gap";
        std::ostringstream rows;unsigned n=0;uint64_t cursor=after;
        for(const auto& v:faction_events)if(v.seq>after&&n<count){
            ++n;cursor=v.seq;
            rows<<" | "<<v.seq<<' '<<v.revision<<' '<<std::get<0>(v.site)<<' '<<
                std::get<1>(v.site)<<' '<<std::get<2>(v.site)<<' '<<
                v.before<<' '<<v.after<<' '<<v.joined<<' '<<v.left;
        }
        return "FACTIONEVENTS 1 "+std::to_string(epoch)+" "+std::to_string(cursor)+" "+
            std::to_string(faction_next-1)+" "+std::to_string(n)+rows.str();
    }
    std::string territory_info()const{
        if(prefix!="A"||!available())return "ERR territory_unavailable";
        return "TERRITORYINFO 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(owner)+" "+scope+" "+(site_ready?"confirmed":"uncertain")+" "+
            std::to_string(site_ready?site_stable.size():0)+" "+std::to_string(site_next-1);
    }
    std::string territory_page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(prefix!="A"||!available())return "ERR territory_unavailable";
        if(e!=epoch||r!=revision)return "ERR territory_revision";
        if(!site_ready)return "ERR territory_uncertain";
        if(!count||count>32||offset>site_stable.size())return "ERR territory_page";
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& site:site_stable){
            if(i++<offset)continue;if(n>=count)break;
            rows<<" | "<<site.first.first<<' '<<site.first.second<<' '<<presence(site.second)<<' '
                <<population(site.second)<<' '<<site.second.size();
            for(const auto& team:site.second)rows<<' '<<team.first<<':'<<team.second.size();
            ++n;
        }
        return "TERRITORYPAGE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(offset)+" "+std::to_string(n)+" "+std::to_string(site_stable.size())+rows.str();
    }
    // Even when the original 128-row census is incomplete, allow a
    // separately labelled sample. It cannot change confirmed event history.
    std::string territory_sample(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(prefix!="A"||!available())return "ERR territory_unavailable";
        if(e!=epoch||r!=revision)return "ERR territory_revision";
        bool trustworthy=false;const auto sample=sampled_sites(trustworthy);
        if(!count||count>32||offset>sample.size())return "ERR territory_page";
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& site:sample){
            if(i++<offset)continue;if(n>=count)break;
            rows<<" | "<<site.first.first<<' '<<site.first.second<<' '
                <<population(site.second)<<' '<<site.second.size();
            for(const auto& team:site.second)rows<<' '<<team.first<<':'<<team.second.size();
            ++n;
        }
        return "TERRITORYSAMPLE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            (trustworthy?"sampled":"ambiguous")+" "+std::to_string(offset)+" "+
            std::to_string(n)+" "+std::to_string(sample.size())+rows.str();
    }
    std::string territory_history(uint64_t e,uint64_t after,unsigned count)const{
        if(prefix!="A"||!available())return "ERR territory_unavailable";
        if(e!=epoch||after>=site_next)return "ERR territory_revision";
        if(!count||count>32)return "ERR territory_page";
        if(!site_events.empty()&&after<site_events.front().seq-1)return "ERR territory_history_gap";
        std::ostringstream rows;unsigned n=0;uint64_t cursor=after;
        for(const auto& event:site_events)if(event.seq>after&&n<count){
            ++n;cursor=event.seq;
            rows<<" | "<<event.seq<<' '<<event.revision<<' '<<event.site.first<<' '<<event.site.second<<' '
                <<event.type<<' '<<event.before<<' '<<event.after;
        }
        return "TERRITORYEVENTS 1 "+std::to_string(epoch)+" "+std::to_string(cursor)+" "+
            std::to_string(site_next-1)+" "+std::to_string(n)+rows.str();
    }
    std::string info()const{
        if(!available())return "UAINFO 1 "+prefix+" "+std::to_string(epoch)+" "+std::to_string(revision)+" 0 - 0 0 0 0 0";
        unsigned visible=0;
        for(const auto& item:entries)if(item.second.visible)++visible;
        std::ostringstream s;
        s<<"UAINFO 1 "<<prefix<<' '<<epoch<<' '<<revision<<' '<<owner<<' '
         <<(scope.empty()?"-":scope)<<' '<<complete<<' '<<visible<<' '<<entries.size()
         <<' '<<duplicates<<' '<<overflow;
        return s.str();
    }
    std::string page(uint64_t expected_epoch,uint64_t expected_revision,unsigned offset,unsigned count)const{
        if(!available())return "ERR ua_unavailable";
        if(expected_epoch!=epoch||expected_revision!=revision)return "ERR ua_revision";
        if(!count||count>page_limit)return "ERR ua_page";
        unsigned visible=0;
        for(const auto& item:entries)if(item.second.visible)++visible;
        if(offset>visible)return "ERR ua_page";
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& item:entries){
            const auto& e=item.second;if(!e.visible)continue;
            if(i++<offset)continue;
            if(n>=count)break;
            const auto& r=e.row;
            rows<<" | "<<prefix<<e.id<<' '<<r.kind<<' '<<r.section<<' '<<r.name<<' '
                <<r.map<<' '<<r.story<<' '<<r.graph<<' '<<r.online<<' '<<r.alive<<' '
                <<r.members<<' '<<r.state;
            ++n;
        }
        return "UAPAGE 1 "+prefix+" "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(offset)+" "+std::to_string(n)+" "+std::to_string(visible)+rows.str();
    }
    std::string history(uint64_t expected_epoch,uint64_t after)const{
        if(!available())return "ERR ua_unavailable";
        if(expected_epoch!=epoch||after>=next_event)return "ERR ua_revision";
        if(!events.empty()&&after<events.front().seq-1&&after!=0)return "ERR ua_history_gap";
        std::ostringstream rows;unsigned n=0;
        for(const auto& e:events)if(e.seq>after){
            ++n;rows<<" | "<<e.seq<<' '<<e.type<<' '<<prefix<<e.id;
        }
        return "UAEVENTS 1 "+prefix+" "+std::to_string(epoch)+" "+
            std::to_string(next_event-1)+" "+std::to_string(n)+rows.str();
    }
};
// Reuse already validated input and all original clear/expiry paths.
// IDs are unique by stream prefix for the life of this server process.
class ZoneStore : public csce_zone::Store {
public:
    Stream registry{"A",csce_zone::row_limit,5};
    void clear(){registry.suspend();csce_zone::Store::clear();}
    std::string submit(unsigned id,unsigned host,const std::string& scope,std::istream& in){
        const auto result=csce_zone::Store::submit(id,host,scope,in);
        if(result=="OK ZONEPUT"){
            std::vector<Observation> rows;rows.reserve(census.rows.size());
            for(const auto& r:census.rows)rows.push_back(from(r));
            registry.ingest(owner,census.scope,census.guid0,census.guid1,census.complete,rows,at);
        }
        return result;
    }
    std::string view(unsigned host,Clock::time_point now=Clock::now()){
        registry.expire(host,now);return csce_zone::Store::view(host,now);
    }
};
class DynamicStore : public csce_dynamic::Store {
public:
    Stream registry{"D",csce_dynamic::limit,4};
    csce_objects::Reservations reservations;
    void clear(){reservations.clear();registry.clear();csce_dynamic::Store::clear();}
    std::string submit(unsigned id,unsigned host,const std::string& map,std::istream& in){
        const auto result=csce_dynamic::Store::submit(id,host,map,in);
        if(result=="OK DYNPUT"){
            std::vector<Observation> rows;rows.reserve(current.rows.size());
            for(const auto& r:current.rows)rows.push_back(from(r,current.map));
            registry.ingest(owner,current.map,0,0,current.complete,rows,at);
            reservations.observe(owner,revision,current,at);
        }
        return result;
    }
    std::string view(unsigned host,const std::string& map){
        registry.expire(host);return csce_dynamic::Store::view(host,map);
    }
};
}
