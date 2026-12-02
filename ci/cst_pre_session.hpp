#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <mutex>
#include <map>
#include <utility>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace cst_pre {
using Clock=std::chrono::steady_clock;
constexpr unsigned max_slots=4;
constexpr std::size_t capacity=1024;
constexpr auto lease_duration=std::chrono::seconds(12);
inline bool name_ok(const std::string& n){
    return !n.empty()&&n.size()<=48&&n.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline std::string canonical(std::string n){for(auto& ch:n)if(ch>='A'&&ch<='Z')ch=char(ch-'A'+'a');return n;}
inline bool number(const std::string& s,uint64_t& v){
    if(s.empty()||s.size()>20)return false;
    v=0;for(char ch:s){if(ch<'0'||ch>'9')return false;
        unsigned d=unsigned(ch-'0');if(v>((std::numeric_limits<uint64_t>::max)()-d)/10)return false;v=v*10+d;}
    return true;
}
struct Member {unsigned id=0;std::string name;bool ready=false;bool entered=false;};
struct View {
    uint64_t revision=0;unsigned self=0,host=0,slots=0;bool released=false;
    std::vector<Member> members;
    const Member* member(unsigned id)const{for(const auto& m:members)if(m.id==id)return &m;return nullptr;}
    bool can_start()const{
        if(released||!member(host)||members.empty())return false;
        for(const auto& m:members)if(!m.ready)return false;return true;
    }
};
inline bool valid(const View& v){
    if(!v.revision||!v.self||!v.slots||v.slots>max_slots||v.members.empty()||v.members.size()>v.slots)return false;
    std::set<unsigned> ids;std::set<std::string> names;
    for(const auto& m:v.members){
        if(!m.id||!ids.insert(m.id).second||!name_ok(m.name)||!names.insert(canonical(m.name)).second||
           (m.entered&&!v.released)||(v.released&&!m.ready))return false;
    }
    return v.member(v.self)&&(!v.host||v.member(v.host));
}
inline std::string encode(const View& v){
    if(!valid(v))return "ERR pre_state";
    std::ostringstream s;s<<"PRELOBBY 1 "<<v.revision<<' '<<v.self<<' '<<v.host<<' '<<unsigned(v.released)<<' '<<v.slots<<' '<<v.members.size();
    for(const auto& m:v.members)s<<' '<<m.id<<' '<<m.name<<' '<<unsigned(m.ready)<<' '<<unsigned(m.entered);
    return s.str();
}
inline bool decode(const std::string& text,View& out){
    if(text.empty()||text.size()>=capacity)return false;
    std::istringstream in(text);View v;std::string tag,ver,rev,extra;unsigned release,n;
    if(!(in>>tag>>ver>>rev>>v.self>>v.host>>release>>v.slots>>n)||tag!="PRELOBBY"||ver!="1"||
       !number(rev,v.revision)||release>1||!n||n>max_slots)return false;
    v.released=release!=0;
    for(unsigned i=0;i<n;++i){Member m;unsigned r,e;
        if(!(in>>m.id>>m.name>>r>>e)||r>1||e>1)return false;
        m.ready=r!=0;m.entered=e!=0;v.members.push_back(std::move(m));}
    if(in>>extra||!valid(v))return false;out=std::move(v);return true;
}
// Separate control plane: no game ID, no save mutation, no map required.
class Room {
    std::mutex mutex;
    View state;
    std::string owner;
    unsigned next=1;
    Clock::time_point released_at{};
    std::map<unsigned,Clock::time_point> seen;
    std::set<unsigned> committed;
    void advance(){if(++state.revision==0)state.revision=1;}
    void reset_ready(){state.released=false;released_at={};committed.clear();for(auto& m:state.members){m.ready=false;m.entered=false;}advance();}
    void remove_locked(unsigned id){
        auto it=std::find_if(state.members.begin(),state.members.end(),[&](const auto& m){return m.id==id;});
        if(it==state.members.end())return;
        const bool handed_off=committed.erase(id)!=0;
        seen.erase(id);
        state.members.erase(it);if(state.host==id)state.host=0;
        if(state.members.empty()||!state.released||!handed_off)reset_ready();else advance();
    }
    void expire(Clock::time_point now){
        if(state.released&&now-released_at>std::chrono::seconds(60))reset_ready();
        std::vector<unsigned> stale;
        for(const auto& entry:seen)if(now-entry.second>lease_duration)stale.push_back(entry.first);
        for(unsigned id:stale)remove_locked(id);
    }
    View view(unsigned id)const{auto v=state;v.self=id;return v;}
public:
    void configure(std::string host,unsigned slots){
        std::lock_guard<std::mutex> l(mutex);owner=std::move(host);state={};
        state.slots=name_ok(owner)&&slots&&slots<=max_slots?slots:0;next=1;seen.clear();committed.clear();released_at={};advance();
    }
    std::string join(unsigned& id,const std::string& name,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        if(id||!state.slots||!name_ok(name))return "ERR pre_join";
        if(state.released)return "ERR pre_released";
        if(state.members.size()>=state.slots||(!state.host&&name!=owner&&state.members.size()+1>=state.slots))return "ERR pre_full";
        for(const auto& m:state.members)if(canonical(m.name)==canonical(name))return "ERR pre_name";
        if(canonical(name)==canonical(owner)&&name!=owner)return "ERR pre_name";
        if(!next)return "ERR pre_id";
        state.members.push_back({next,name,false,false});id=next++;seen[id]=now;
        if(name==owner)state.host=id;
        reset_ready();return encode(view(id));
    }
    void leave(unsigned id){
        if(!id)return;std::lock_guard<std::mutex> l(mutex);
        remove_locked(id);
    }
    std::string request(unsigned id,const std::string& line,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        auto it=std::find_if(state.members.begin(),state.members.end(),[&](const auto& m){return m.id==id;});
        if(it==state.members.end())return "ERR pre_member";
        // Only a valid read or accepted request extends the connection lease.
        std::istringstream in(line);std::string op,rev,extra;
        if(!(in>>op))return "ERR pre_arguments";
        if(op=="PREREAD"){
            if(in>>extra)return "ERR pre_arguments";
            seen[id]=now;return encode(view(id));
        }
        if(op=="PREABORT"){
            if(in>>extra)return "ERR pre_arguments";
            if(it->entered)reset_ready();
            seen[id]=now;return encode(view(id));
        }
        uint64_t expected=0;
        if(!(in>>rev)||!number(rev,expected))return "ERR pre_arguments";
        if(op=="PREREADY"){
            std::string desired;if(!(in>>desired)||(desired!="0"&&desired!="1")||(in>>extra))return "ERR pre_arguments";
            if(expected!=state.revision)return "ERR pre_revision";
            if(state.released)return "ERR pre_released";
            if(it->ready!=(desired=="1")){it->ready=desired=="1";advance();}
        }else{
            if(in>>extra)return "ERR pre_arguments";
            if(expected!=state.revision)return "ERR pre_revision";
            if(op=="PRESTART"){
                if(id!=state.host)return "ERR host_only";
                if(!state.can_start())return "ERR pre_not_ready";
                state.released=true;released_at=now;advance();
            }else if(op=="PREENTER"){
                if(!state.released)return "ERR pre_not_released";
                if(!it->entered){it->entered=true;advance();}
            }else if(op=="PRECOMMIT"){
                if(!state.released||!it->entered)return "ERR pre_not_prepared";
                if(committed.insert(id).second)advance();
            }else return "ERR pre_arguments";
        }
        seen[id]=now;return encode(view(id));
    }
};
struct Connection {
    Room& room;unsigned id=0;std::string name;
    Clock::time_point window=Clock::now();unsigned credit=12;
    explicit Connection(Room& r):room(r){}
    ~Connection(){room.leave(id);}
    Connection(const Connection&)=delete;Connection& operator=(const Connection&)=delete;
    bool allow(Clock::time_point now=Clock::now()){
        if(now-window>=std::chrono::seconds(1)){window=now;credit=12;}
        if(!credit)return false;--credit;return true;
    }
};
}
