#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <mutex>
#include <map>
#include <utility>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace csce_pre {
using Clock=std::chrono::steady_clock;
constexpr unsigned max_slots=4;
constexpr std::size_t capacity=1024;
constexpr auto lease_duration=std::chrono::seconds(12);
constexpr auto ticket_duration=std::chrono::seconds(120);
constexpr auto first_wait_duration=std::chrono::minutes(10);
inline bool ticket_ok(const std::string& s){
    return s.size()==64&&s.find_first_not_of("0123456789abcdef")==std::string::npos;
}
inline std::string new_ticket(){
    std::random_device random;const char hex[]="0123456789abcdef";std::string result;
    result.reserve(64);
    for(unsigned i=0;i<32;++i){const unsigned n=random()&255u;result+=hex[n>>4];result+=hex[n&15];}
    return result;
}
inline bool decode_ticket(const std::string& line,std::string& token){
    if(line.size()!=72||line.rfind("TICKET1 ",0)!=0)return false;
    auto v=line.substr(8);if(!ticket_ok(v))return false;
    token=std::move(v);return true;
}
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
    struct Ticket {unsigned member;std::string name,token;Clock::time_point expires;bool waiting=false,sealed=false;};
    std::map<std::string,Ticket> tickets;
    std::set<std::string> admitted;
    unsigned live_host=0;
    uint64_t live_revision=0;
    std::string live_name;
    Clock::time_point live_deadline{};
    void advance(){if(++state.revision==0)state.revision=1;}
    void reset_ready(){state.released=false;released_at={};committed.clear();for(auto& m:state.members){m.ready=false;m.entered=false;}advance();}
    void remove_locked(unsigned id){
        auto it=std::find_if(state.members.begin(),state.members.end(),[&](const auto& m){return m.id==id;});
        if(it==state.members.end())return;
        const bool handed_off=committed.erase(id)!=0;
        auto reservation=tickets.find(canonical(it->name));
        if(reservation!=tickets.end()&&reservation->second.member==id&&reservation->second.waiting&&!reservation->second.sealed)
            tickets.erase(reservation);
        seen.erase(id);
        state.members.erase(it);if(state.host==id)state.host=0;
        if(state.members.empty()||!state.released||!handed_off)reset_ready();else advance();
    }
    void expire(Clock::time_point now){
        for(auto it=tickets.begin();it!=tickets.end();){if(now>=it->second.expires)it=tickets.erase(it);else ++it;}
        // A live entrant cannot retain the room forever by polling PREREAD.
        if(live_host&&now>=live_deadline){
            tickets.erase(canonical(live_name));
            if(!state.members.empty())remove_locked(state.members.front().id);
        }
        if(!live_host&&state.released&&now-released_at>std::chrono::seconds(60))reset_ready();
        std::vector<unsigned> stale;
        for(const auto& entry:seen)if(now-entry.second>lease_duration)stale.push_back(entry.first);
        for(unsigned id:stale)remove_locked(id);
        if(state.members.empty()&&tickets.empty()){live_host=0;live_revision=0;live_name.clear();live_deadline={};}
    }
    View view(unsigned id)const{auto v=state;v.self=id;return v;}
public:
    void configure(std::string host,unsigned slots){
        std::lock_guard<std::mutex> l(mutex);owner=std::move(host);state={};
        state.slots=name_ok(owner)&&slots&&slots<=max_slots?slots:0;next=1;seen.clear();committed.clear();tickets.clear();admitted.clear();live_host=0;live_revision=0;live_name.clear();live_deadline={};released_at={};advance();
    }
    std::string join(unsigned& id,const std::string& name,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        if(id||!state.slots||!name_ok(name))return "ERR pre_join";
        if(!tickets.empty()||state.released)return "ERR pre_released";
        if(state.members.size()>=state.slots||(!state.host&&name!=owner&&state.members.size()+1>=state.slots))return "ERR pre_full";
        for(const auto& m:state.members)if(canonical(m.name)==canonical(name))return "ERR pre_name";
        if(canonical(name)==canonical(owner)&&name!=owner)return "ERR pre_name";
        if(!next)return "ERR pre_id";
        if(state.members.empty()&&tickets.empty())admitted.clear();
        state.members.push_back({next,name,false,false});id=next++;seen[id]=now;
        if(name==owner)state.host=id;
        reset_ready();return encode(view(id));
    }
    // One late entrant at a time; the existing idle lobby is never replaced.
    std::string join_live(unsigned& id,const std::string& name,unsigned host,uint64_t revision,
                          unsigned online,bool loaded,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        if(id||!state.slots||!name_ok(name)||canonical(name)==canonical(owner)||
           !host||!revision||!loaded||!online)return "ERR live_unavailable";
        if(online>=state.slots)return "ERR pre_full";
        if(!state.members.empty()||!tickets.empty()||state.released)return "ERR live_busy";
        if(!next)return "ERR pre_id";
        live_host=host;live_revision=revision;live_name=name;live_deadline=now+std::chrono::seconds(60);
        id=next++;state.members.push_back({id,name,true,false});state.host=0;
        state.released=true;released_at=now;seen[id]=now;advance();
        return encode(view(id));
    }
    bool live_context(const std::string& name,unsigned host,uint64_t revision,bool loaded,
                      Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        return live_name.empty()||canonical(name)!=canonical(live_name)||
            (loaded&&host==live_host&&revision==live_revision);
    }
    bool idle(Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        return state.members.empty()&&tickets.empty();
    }
    void leave(unsigned id){
        if(!id)return;std::lock_guard<std::mutex> l(mutex);
        remove_locked(id);
    }
    // The gameplay server calls these under its existing world mutex.
    // All PRE mutations that can issue a reservation also hold that mutex.
    // A ticket is valid only for its exact name and this server instance.
    std::string admission(const std::string& name,const std::string& token,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        const auto it=tickets.find(canonical(name));
        if(!token.empty()){
            if(it==tickets.end()||it->second.name!=name||it->second.token!=token||
               (it->second.waiting&&!it->second.sealed))return "ERR handoff_invalid";
            return {};
        }
        // A previously admitted participant can reconnect using the existing
        // access policy without competing for the other members' reservations.
        // While a live entrant is preparing, do not allow a legacy join to
        // consume the reserved capacity (including a previously admitted name).
        if(!live_name.empty())return name==owner?std::string{}:"ERR handoff_reserved";
        if(admitted.count(name))return {};
        if(!tickets.empty()||!state.members.empty())return "ERR handoff_reserved";
        return {};
    }
    // Only an already committed guest on the original control connection may
    // reserve a bounded first-start wait. Polls never extend the hard deadline.
    bool wait_first(unsigned id,const std::string& name,const std::string& token,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        auto t=tickets.find(canonical(name));const auto* member=state.member(id);
        if(live_host||name==owner||!member||!state.released||!member->entered||!committed.count(id)||
           t==tickets.end()||t->second.member!=id||t->second.name!=name||t->second.token!=token||
           t->second.waiting)return false;
        t->second.waiting=true;t->second.expires=now+first_wait_duration;
        seen[id]=now;return true;
    }
    bool seal_first(unsigned id,const std::string& name,const std::string& token,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        auto t=tickets.find(canonical(name));
        if(!state.member(id)||t==tickets.end()||t->second.member!=id||t->second.name!=name||
           t->second.token!=token||!t->second.waiting||t->second.sealed)return false;
        t->second.sealed=true;t->second.expires=now+ticket_duration;
        if(live_host)live_deadline=t->second.expires;
        seen[id]=now;return true;
    }
    bool authorize_transfer(unsigned id,const std::string& name,const std::string& token,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex);expire(now);
        const auto t=tickets.find(canonical(name));
        const auto* member=state.member(id);
        if(!member||t==tickets.end()||t->second.member!=id||t->second.name!=name||t->second.token!=token)return false;
        if(!t->second.waiting&&(!state.released||!member->entered||!committed.count(id)))return false;
        seen[id]=now;return true;
    }
    void consume(const std::string& name,const std::string& token){
        std::lock_guard<std::mutex> l(mutex);
        auto it=tickets.find(canonical(name));
        if(it!=tickets.end()&&it->second.name==name&&it->second.token==token){
            const auto member=it->second.member;
            admitted.insert(name);tickets.erase(it);
            // Retire the control identity even if its socket has not closed.
            remove_locked(member);
        }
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
            const auto t=tickets.find(canonical(it->name));
            if(t!=tickets.end()&&t->second.member==id)tickets.erase(t);
            if(it->entered)reset_ready();
            if(live_host)live_deadline=now;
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
            }else if(op=="PRETICKET"){
                if(!state.released||!it->entered||!committed.count(id))return "ERR pre_not_committed";
                const auto key=canonical(it->name);
                auto t=tickets.find(key);
                if(t!=tickets.end()){
                    if(t->second.member!=id)return "ERR handoff_reserved";
                    seen[id]=now;return "TICKET1 "+t->second.token;
                }
                if(tickets.size()>=state.slots)return "ERR handoff_reserved";
                std::string token;
                try{token=new_ticket();}catch(...){return "ERR handoff_unavailable";}
                for(const auto& row:tickets)if(row.second.token==token)return "ERR handoff_unavailable";
                tickets.emplace(key,Ticket{id,it->name,token,now+ticket_duration,live_host!=0,false});
                if(live_host)live_deadline=now+ticket_duration;
                seen[id]=now;return "TICKET1 "+token;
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
