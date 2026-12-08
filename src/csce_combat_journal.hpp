#pragma once
// Observed fictional game state, not hit attribution or damage requests.
// Call under the server world mutex; only accepted host snapshots feed it.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include "csce_npc_detail.hpp"
#include "csce_combat_view.hpp"
namespace csce_combat {
using Clock=std::chrono::steady_clock;
constexpr unsigned max_rows=2048,max_events=64,max_page=16;
struct Sample{
    unsigned id=0,alive=0,hp=0;
    std::string kind,section,name,model,group;
};
struct Event{
    uint64_t seq=0,revision=0;
    Sample sample;
    unsigned previous_hp=0,previous_alive=0;
    std::string type;
};
class Journal{
    unsigned owner=0;
    uint64_t epoch=0,revision=0,sequence=0;
    std::string map;
    Clock::time_point at{};
    std::map<std::string,Sample> previous;
    std::deque<Event> history;
    void append(const Sample& old,const Sample& now,const char* type){
        history.push_back({++sequence,revision,now,old.hp,old.alive,type});
        if(history.size()>max_events)history.pop_front();
    }
    static void write_event(std::ostream& s,const Event& event){
        const auto& a=event.sample;
        s<<" | "<<event.seq<<' '<<event.revision<<' '<<event.type<<' '<<a.id<<' '
         <<a.kind<<' '<<a.section<<' '<<a.name<<' '<<event.previous_hp<<' '<<a.hp<<' '
         <<event.previous_alive<<' '<<a.alive;
    }
public:
    void clear(){
        if(owner)++epoch;
        owner=0;revision=sequence=0;map.clear();at={};previous.clear();history.clear();
    }
    void expire(unsigned host,const std::string& scope,Clock::time_point now=Clock::now()){
        if(owner&&(owner!=host||scope!=map||now<at||now-at>std::chrono::seconds(5)))clear();
    }
    template<class Rows> void observe(unsigned host,const std::string& scope,const Rows& rows,Clock::time_point now=Clock::now()){
        expire(host,scope,now);
        if(!host||scope.empty()||scope=="-"||!csce_detail::token(scope)||rows.size()>max_rows){clear();return;}
        if(!owner){++epoch;owner=host;map=scope;}
        ++revision;at=now;
        std::map<std::string,Sample> next;
        std::set<std::string> duplicate;
        for(const auto& item:rows){
            const auto& e=item.second;const auto& d=e.detail;
            if((e.kind!="npc"&&e.kind!="mutant")||e.level!=scope||!d.present||
               d.section=="-"||d.name=="-"||!csce_detail::valid(d))continue;
            // Count ambiguity even for story, dead or otherwise excluded rows.
            const auto key=e.kind+"|"+d.section+"|"+d.name;
            Sample s{static_cast<unsigned>(item.first),e.alive,
                     static_cast<unsigned>(std::lround(d.health*1000.f)),
                     e.kind,d.section,d.name,d.model,e.group};
            if(!next.emplace(key,s).second)duplicate.insert(key);
            if(!d.extended||d.story||d.flags||d.model=="-"||e.alive>1||!item.first)duplicate.insert(key);
        }
        for(const auto& key:duplicate)next.erase(key);
        for(const auto& item:next){
            const auto i=previous.find(item.first);
            if(i==previous.end())continue; // first observation, not an event
            const auto& a=i->second;const auto& b=item.second;
            if(a.id!=b.id||a.model!=b.model||a.group!=b.group)continue;
            if(a.alive&&!b.alive)append(a,b,"life_ended");
            else if(!a.alive&&b.alive)append(a,b,"alive_observed");
            else if(a.alive&&b.alive&&a.hp!=b.hp)append(a,b,"health_changed");
        }
        previous=std::move(next);
    }
    std::string info()const{
        if(!owner)return "ERR combat_unavailable";
        const auto first=history.empty()?sequence+1:history.front().seq;
        return "COMBATINFO 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(owner)+" "+map+" "+std::to_string(first)+" "+
            std::to_string(sequence)+" "+std::to_string(history.size());
    }
    // Atomic latest-window view avoids a read/revision race between INFO
    // and PAGE when the host publishes more snapshots during a UI refresh.
    std::string recent()const{
        if(!owner)return "ERR combat_unavailable";
        const auto count=history.size()<csce_combat_view::latest_limit?history.size():csce_combat_view::latest_limit;
        std::ostringstream s;
        s<<"COMBATRECENT 1 "<<epoch<<' '<<revision<<' '<<owner<<' '<<map<<' '<<sequence<<' '<<count;
        for(std::size_t i=history.size()-count;i<history.size();++i)write_event(s,history[i]);
        const auto result=s.str();
        return result.size()<csce_combat_view::capacity?result:"ERR combat_capacity";
    }
    std::string page(uint64_t e,uint64_t r,uint64_t after,unsigned count)const{
        if(!owner)return "ERR combat_unavailable";
        if(e!=epoch||r!=revision)return "ERR combat_revision";
        if(!count||count>max_page||after>sequence)return "ERR combat_page";
        if(!history.empty()&&after<history.front().seq-1)return "ERR combat_gap";
        std::ostringstream s;unsigned n=0;
        for(const auto& event:history){
            if(event.seq<=after)continue;
            if(n>=count)break;
            write_event(s,event);++n;
        }
        return "COMBATPAGE 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            std::to_string(after)+" "+std::to_string(n)+s.str();
    }
};
}
