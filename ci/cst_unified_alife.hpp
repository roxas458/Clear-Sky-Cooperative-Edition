#pragma once
// Server catalogue of validated host observations, not native entity ownership.
// No remote spawn, deletion, teleport or script mutations are authorized here.
#include "cst_zone_census.hpp"
#include "cst_dynamic_world.hpp"
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
namespace cst_unified {
using Clock=std::chrono::steady_clock;
constexpr unsigned page_limit=128,event_limit=128;
struct Observation {
    std::string key,kind,section,name,map;
    uint64_t story=0;
    unsigned graph=0,online=0,alive=0,members=0,state=0;
};
inline Observation from(const cst_zone::Row& r){
    return {cst_zone::key(r),r.kind,r.section,r.name,r.level,r.story,
        r.graph,r.online,r.alive,r.members,0};
}
inline Observation from(const cst_dynamic::Row& r,const std::string& map){
    return {cst_dynamic::key(r),r.kind,r.section,r.name,map,r.story,
        0,1,1,r.count,r.state};
}
inline bool changed(const Observation& a,const Observation& b){
    return a.map!=b.map||a.graph!=b.graph||a.online!=b.online||
        a.alive!=b.alive||a.members!=b.members||a.state!=b.state;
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
class Stream {
    std::string prefix,scope;
    unsigned limit,ttl,owner=0;
    uint64_t guid0=0,guid1=0,epoch=0,revision=0,next_id=1,next_event=1;
    Clock::time_point at{};
    bool complete=false,overflow=false;
    unsigned duplicates=0;
    std::map<std::string,Entry> entries;
    std::deque<Event> events;
    std::deque<NpcEvent> npc_events;
    uint64_t npc_next=1;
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
        owner=0;scope.clear();guid0=guid1=0;at={};complete=false;overflow=false;
        duplicates=0;entries.clear();events.clear();npc_events.clear();npc_next=1;
    }
    void expire(unsigned host,Clock::time_point now=Clock::now()){
        if(owner&&(owner!=host||now-at>std::chrono::seconds(ttl)))clear();
    }
    void ingest(unsigned host,const std::string& map,uint64_t g0,uint64_t g1,bool full,
                const std::vector<Observation>& observations,Clock::time_point now=Clock::now()){
        if(!host||map.empty())return;
        expire(host,now);
        if(owner&&(scope!=map||guid0!=g0||guid1!=g1))clear();
        const bool baseline=!owner;
        if(baseline){++epoch;owner=host;scope=map;guid0=g0;guid1=g1;}
        at=now;++revision;duplicates=0;overflow=false;
        std::map<std::string,const Observation*> unique;
        std::set<std::string> ambiguous;
        for(const auto& row:observations){
            if(row.key.empty()){full=false;continue;}
            if(!unique.emplace(row.key,&row).second)ambiguous.insert(row.key);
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
        for(auto it=entries.begin();it!=entries.end();){
            auto& e=it->second;
            auto current=unique.find(it->first);
            if(current!=unique.end()){
                if(e.visible&&changed(e.row,*current->second))push("changed",e.id);
                const auto old=e.row;
                const bool was_visible=e.visible;
                e.row=*current->second;e.visible=true;e.absent=0;
                if(!was_visible)life("reobserved",e);
                if(old.alive!=e.row.alive)life(e.row.alive?"alive_observed":"death_observed",e);
                if(old.online!=e.row.online)life(e.row.online?"online":"offline",e);
                if(old.map!=e.row.map)life("map_changed",e);
                else if(old.graph!=e.row.graph)life("graph_changed",e);
                unique.erase(current);++it;continue;
            }
            if(e.visible)life("missing",e);
            e.visible=false;
            if(complete){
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
    }
    // Read-only, epoch/revision checked lifecycle view. Includes retained
    // unobserved entries so incomplete scans cannot be mistaken for death.
    std::string npc_info()const{
        unsigned retained=0,visible=0;
        for(const auto& item:entries)if(npc(item.second)){++retained;if(item.second.visible)++visible;}
        std::ostringstream s;
        s<<"NPCINFO 1 "<<epoch<<' '<<revision<<' '<<owner<<' '
         <<(scope.empty()?"-":scope)<<' '<<complete<<' '<<visible<<' '<<retained<<' '
         <<duplicates<<' '<<overflow<<' '<<(npc_events.empty()?npc_next:npc_events.front().seq)<<' '<<npc_next-1;
        return s.str();
    }
    std::string npc_page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(!owner)return "ERR npc_unavailable";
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
        if(!owner)return "ERR npc_unavailable";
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
    std::string info()const{
        unsigned visible=0;
        for(const auto& item:entries)if(item.second.visible)++visible;
        std::ostringstream s;
        s<<"UAINFO 1 "<<prefix<<' '<<epoch<<' '<<revision<<' '<<owner<<' '
         <<(scope.empty()?"-":scope)<<' '<<complete<<' '<<visible<<' '<<entries.size()
         <<' '<<duplicates<<' '<<overflow;
        return s.str();
    }
    std::string page(uint64_t expected_epoch,uint64_t expected_revision,unsigned offset,unsigned count)const{
        if(!owner)return "ERR ua_unavailable";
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
        if(!owner)return "ERR ua_unavailable";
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
class ZoneStore : public cst_zone::Store {
public:
    Stream registry{"A",cst_zone::row_limit,5};
    void clear(){registry.clear();cst_zone::Store::clear();}
    std::string submit(unsigned id,unsigned host,const std::string& scope,std::istream& in){
        const auto result=cst_zone::Store::submit(id,host,scope,in);
        if(result=="OK ZONEPUT"){
            std::vector<Observation> rows;rows.reserve(census.rows.size());
            for(const auto& r:census.rows)rows.push_back(from(r));
            registry.ingest(owner,census.scope,census.guid0,census.guid1,census.complete,rows,at);
        }
        return result;
    }
    std::string view(unsigned host,Clock::time_point now=Clock::now()){
        registry.expire(host,now);return cst_zone::Store::view(host,now);
    }
};
class DynamicStore : public cst_dynamic::Store {
public:
    Stream registry{"D",cst_dynamic::limit,4};
    void clear(){registry.clear();cst_dynamic::Store::clear();}
    std::string submit(unsigned id,unsigned host,const std::string& map,std::istream& in){
        const auto result=cst_dynamic::Store::submit(id,host,map,in);
        if(result=="OK DYNPUT"){
            std::vector<Observation> rows;rows.reserve(current.rows.size());
            for(const auto& r:current.rows)rows.push_back(from(r,current.map));
            registry.ingest(owner,current.map,0,0,current.complete,rows,at);
        }
        return result;
    }
    std::string view(unsigned host,const std::string& map){
        registry.expire(host);return cst_dynamic::Store::view(host,map);
    }
};
}
