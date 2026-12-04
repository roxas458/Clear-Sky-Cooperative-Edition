#ifndef CST_STORY_HPP_INCLUDED
#define CST_STORY_HPP_INCLUDED
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <sstream>
#include <vector>
#include <utility>
namespace cst_story {
using Clock=std::chrono::steady_clock;
constexpr unsigned task_limit=24, objective_limit=128, event_limit=12;
constexpr size_t capacity=16384;
inline bool token(const std::string& s){return !s.empty()&&s.size()<=80&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;}
inline bool end(std::istream& s){return bool((s>>std::ws).eof());}
inline bool states(const std::string& s){return !s.empty()&&s.size()<=objective_limit&&s.find_first_not_of("012x")==std::string::npos;}
struct Task {
    unsigned type=0,active=0;
    std::string goals;
    bool operator==(const Task& t)const{return type==t.type&&active==t.active&&goals==t.goals;}
};
struct Journal {
    std::string map,active="-";
    bool complete=false;
    std::map<std::string,Task> tasks;
    bool operator==(const Journal& j)const{return map==j.map&&active==j.active&&complete==j.complete&&tasks==j.tasks;}
};
inline bool valid(const Journal& j){
    if(!token(j.map)||!token(j.active)||j.tasks.size()>task_limit)return false;
    size_t total=0;
    for(const auto& row:j.tasks){
        const auto& t=row.second;
        if(!token(row.first)||row.first=="-"||t.type>2||!states(t.goals)||t.active>=t.goals.size())return false;
        total+=t.goals.size();if(total>objective_limit)return false;
    }
    if(j.active!="-"){
        auto i=j.tasks.find(j.active);
        if(i==j.tasks.end()||i->second.type!=0||i->second.goals[0]!='1')return false;
    }
    return true;
}
inline void write(std::ostream& out,const Journal& j){
    out<<j.map<<' '<<(j.complete?1:0)<<' '<<j.active<<' '<<j.tasks.size();
    for(const auto& row:j.tasks)out<<' '<<row.first<<' '<<row.second.type<<' '<<row.second.active<<' '<<row.second.goals;
}
inline bool read(std::istream& in,Journal& output){
    Journal j;unsigned complete,n;
    if(!(in>>j.map>>complete>>j.active>>n)||complete>1||n>task_limit)return false;
    j.complete=complete!=0;
    for(unsigned i=0;i<n;++i){std::string key;Task t;
        if(!(in>>key>>t.type>>t.active>>t.goals)||!j.tasks.emplace(key,std::move(t)).second)return false;}
    if(!valid(j))return false;
    output=std::move(j);return true;
}
inline bool aligned(const Journal& host,const Journal& guest){
    if(host.map!=guest.map||host.active=="-"||host.active!=guest.active)return false;
    auto h=host.tasks.find(host.active),g=guest.tasks.find(guest.active);
    return h!=host.tasks.end()&&g!=guest.tasks.end()&&h->second==g->second&&
        h->second.goals.find('x')==std::string::npos;
}
inline std::string scan(const Journal& j){
    if(!valid(j))return {};
    std::ostringstream s;s<<"STORYSCAN ";write(s,j);return s.str();
}
struct Event {uint64_t seq;std::string task,kind,before,after;};
struct Member {Journal journal;bool ready=false;Clock::time_point at{};};
struct Snapshot {
    uint64_t revision=0;unsigned host=0,total=0;
    std::map<unsigned,Member> members;
    std::deque<Event> events;
};
inline bool parse(const std::string& wire,Snapshot& output){
    if(wire.size()>=capacity)return false;
    std::istringstream in(wire);Snapshot s;std::string op;unsigned n,e;
    if(!(in>>op>>s.revision>>s.host>>s.total>>n)||op!="STORY"||s.total>4||n>s.total)return false;
    for(unsigned i=0;i<n;++i){unsigned id,ready;Member m;
        if(!(in>>op>>id>>ready)||op!="P"||!id||ready>1||!read(in,m.journal))return false;
        m.ready=ready!=0;if(!s.members.emplace(id,std::move(m)).second)return false;}
    if(!(in>>e)||e>event_limit)return false;
    for(unsigned i=0;i<e;++i){Event v;
        if(!(in>>op>>v.seq>>v.task>>v.kind>>v.before>>v.after)||op!="E"||!v.seq||!token(v.task)||
           (v.kind!="map"&&v.kind!="active"&&v.kind!="task"&&v.kind!="new")||
           !token(v.before)||!token(v.after))return false;
        s.events.push_back(std::move(v));}
    if(!end(in))return false;
    output=std::move(s);return true;
}
struct Store {
    uint64_t revision=1,next_event=1;
    std::map<unsigned,Member> members;
    std::deque<Event> events;
    void reset_ready(){for(auto& x:members)x.second.ready=false;}
    void event(const std::string& task,const std::string& kind,const std::string& before,const std::string& after){
        // Event summaries only; current full objective states live in snapshots.
        events.push_back({next_event++,task,kind,before,after});
        if(events.size()>event_limit)events.pop_front();
    }
    void remove(unsigned id){if(members.erase(id)){reset_ready();++revision;}}
    void joined(){reset_ready();++revision;}
    void host_changed(){members.clear();events.clear();++revision;}
    void sweep(Clock::time_point now=Clock::now()){
        bool changed=false;for(auto i=members.begin();i!=members.end();){
            if(now<i->second.at||now-i->second.at>std::chrono::seconds(4)){i=members.erase(i);changed=true;}else ++i;}
        if(changed){reset_ready();++revision;}
    }
    std::string submit(unsigned id,unsigned host,const std::string& map,std::istream& in){
        Journal j;if(!read(in,j)||!end(in)||j.map!=map)return "ERR invalid_story";
        sweep();auto i=members.find(id);
        if(i!=members.end()&&i->second.journal==j){i->second.at=Clock::now();return "OK STORYSCAN";}
        if(id==host){
            if(i!=members.end()){
                const auto& old=i->second.journal;
                if(old.map!=j.map)event("-","map",old.map,j.map);
                if(old.active!=j.active)event("-","active",old.active,j.active);
                for(const auto& row:j.tasks){
                    auto p=old.tasks.find(row.first);
                    if(p==old.tasks.end())event(row.first,"new","-",std::string(1,row.second.goals[0]));
                    else if(!(p->second==row.second))event(row.first,"task",std::string(1,p->second.goals[0]),std::string(1,row.second.goals[0]));
                }
            }else if(j.active!="-")event("-","active","-",j.active);
        }
        members[id]=Member{std::move(j),false,Clock::now()};reset_ready();++revision;
        return "OK STORYSCAN";
    }
    std::string mark(unsigned id,unsigned host,std::istream& in){
        sweep();uint64_t rev;unsigned ready;
        if(!(in>>rev>>ready)||ready>1||!end(in))return "ERR invalid_ready";
        if(rev!=revision)return "ERR stale_story";
        auto me=members.find(id),h=members.find(host);
        if(me==members.end()||h==members.end())return "ERR story_unavailable";
        if(ready&&!aligned(h->second.journal,me->second.journal))return "ERR story_not_aligned";
        if(me->second.ready!=(ready!=0)){me->second.ready=ready!=0;++revision;}
        return "OK STORYREADY";
    }
    std::string view(unsigned host,unsigned total){
        sweep();std::ostringstream s;s<<"STORY "<<revision<<' '<<host<<' '<<total<<' '<<members.size();
        for(const auto& row:members){s<<" P "<<row.first<<' '<<(row.second.ready?1:0)<<' ';write(s,row.second.journal);}
        s<<' '<<events.size();for(const auto& e:events)s<<" E "<<e.seq<<' '<<e.task<<' '<<e.kind<<' '<<e.before<<' '<<e.after;
        return s.str();
    }
};
}
#endif
