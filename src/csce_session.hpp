#pragma once
// Portable 0.11 shared session state. All messages are bounded and validated.
// No engine pointers or object IDs are used for inventory ownership.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
namespace csce_sync {
using Clock=std::chrono::steady_clock;
constexpr unsigned item_limit=48, task_limit=32, player_limit=4;
constexpr size_t capacity=32768;
inline bool token(const std::string& s) {
    return !s.empty() && s.size()<=80 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool end(std::istringstream& s){s>>std::ws;return s.eof();}
inline bool range(float x,float low,float high){return std::isfinite(x)&&x>=low&&x<=high;}
struct Player {
    std::string map;
    float health=0,power=0,radiation=0,weight=0;
    unsigned money=0,count=0,complete=0;
    std::map<std::string,unsigned> items;
    unsigned task_count=0, tasks_complete=0;
    std::map<std::string,unsigned> tasks;
};
struct Environment {
    std::string map,weather;
    uint64_t time=0;
    float factor=1;
    unsigned fx=0;
};
inline void write_player(std::ostream& out,const Player& p) {
    out<<p.map<<' '<<p.health<<' '<<p.power<<' '<<p.radiation<<' '<<p.money<<' '<<p.count<<' '<<p.weight<<' '<<p.complete<<' '<<p.items.size();
    for(const auto& item:p.items) out<<' '<<item.first<<' '<<item.second;
    out<<' '<<p.task_count<<' '<<p.tasks_complete<<' '<<p.tasks.size();
    for(const auto& task:p.tasks) out<<' '<<task.first<<' '<<task.second;
}
inline bool read_player(std::istringstream& in,Player& p) {
    Player v;unsigned n;
    if(!(in>>v.map>>v.health>>v.power>>v.radiation>>v.money>>v.count>>v.weight>>v.complete>>n)||!token(v.map)||
       !range(v.health,0,1)||!range(v.power,0,1)||!range(v.radiation,0,1)||!range(v.weight,0,100000)||
       v.count>100000||v.complete>1||n>item_limit||(!v.complete&&n))return false;
    unsigned sum=0;
    for(unsigned i=0;i<n;++i){std::string key;unsigned amount;
        if(!(in>>key>>amount)||!token(key)||!amount||amount>100000||sum>100000-amount||!v.items.emplace(key,amount).second)return false;
        sum+=amount;
    }
    if(v.complete&&sum!=v.count)return false;
    unsigned tasks;
    if(!(in>>v.task_count>>v.tasks_complete>>tasks)||v.task_count>100000||v.tasks_complete>1||tasks>task_limit||(!v.tasks_complete&&tasks)||(v.tasks_complete&&tasks!=v.task_count))return false;
    for(unsigned i=0;i<tasks;++i){std::string key;unsigned state;if(!(in>>key>>state)||!token(key)||state>8||!v.tasks.emplace(key,state).second)return false;}
    if(!end(in))return false;
    p=std::move(v);return true;
}
inline void write_env(std::ostream& out,const Environment& e){out<<e.map<<' '<<e.time<<' '<<e.factor<<' '<<e.weather<<' '<<e.fx;}
inline bool read_env(std::istringstream& in,Environment& e){
    Environment v;std::string time;
    if(!(in>>v.map>>time>>v.factor>>v.weather>>v.fx)||!end(in)||!token(v.map)||!token(v.weather)||
       time.empty()||time.size()>16||time.find_first_not_of("0123456789")!=std::string::npos||
       !range(v.factor,0.01f,1000.f)||v.fx>1)return false;
    v.time=std::stoull(time);if(!v.time)return false;e=std::move(v);return true;
}
inline std::string update(const Player& p,const Environment* e=nullptr){
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(9)<<"COOPUPDATE ";write_player(out,p);
    if(e){out<<" | E ";write_env(out,*e);}return out.str();
}
inline bool parse_update(const std::string& payload,Player& p,Environment& e,bool& has_env){
    if(payload.empty()||payload.size()>=capacity||payload.back()=='|')return false;
    std::istringstream all(payload);std::string part,code;
    if(!std::getline(all,part,'|'))return false;
    std::istringstream row(part);row.imbue(std::locale::classic());
    if(!(row>>code)||code!="COOPUPDATE"||!read_player(row,p))return false;
    has_env=false;
    if(std::getline(all,part,'|')){
        std::istringstream er(part);er.imbue(std::locale::classic());
        if(!(er>>code)||code!="E"||!read_env(er,e)||e.map!=p.map||all.peek()!=EOF)return false;
        has_env=true;
    }
    return true;
}
struct Snapshot {
    uint64_t revision=0;unsigned host=0;
    bool has_env=false;Environment env;unsigned age_ms=0;
    std::map<unsigned,Player> players;
};
inline bool parse_snapshot(const std::string& s,Snapshot& result){
    if(s.size()>=capacity)return false;
    Snapshot v;std::istringstream all(s);std::string part,code;
    if(!std::getline(all,part,'|'))return false;
    std::istringstream head(part);head.imbue(std::locale::classic());
    if(!(head>>code>>v.revision>>v.host)||code!="COOP"||!end(head))return false;
    while(std::getline(all,part,'|')){
        std::istringstream row(part);row.imbue(std::locale::classic());
        if(!(row>>code))return false;
        if(code=="E"){
            if(v.has_env||!v.host||!(row>>v.age_ms)||v.age_ms>4000||!read_env(row,v.env))return false;
            v.has_env=true;
        }else if(code=="P"){
            unsigned id;Player p;
            if(!(row>>id)||!id||v.players.size()>=player_limit||!read_player(row,p)||!v.players.emplace(id,std::move(p)).second)return false;
        }else return false;
    }
    result=std::move(v);return true;
}
struct Session {
    uint64_t revision=0;unsigned owner=0;
    Environment env;Clock::time_point env_at{};
    std::map<unsigned,Player> players;
    std::map<unsigned,Clock::time_point> updated;
    void remove(unsigned id){if(players.erase(id))++revision;updated.erase(id);if(owner==id){owner=0;env={};env_at={};++revision;}}
    void host_changed(){owner=0;env={};env_at={};++revision;}
    std::string snapshot(unsigned host,Clock::time_point now=Clock::now())const{
        std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(9)<<"COOP "<<revision<<' '<<host;
        if(owner&&owner==host){
            auto age=std::chrono::duration_cast<std::chrono::milliseconds>(now-env_at).count();
            if(age>=0&&age<=4000){out<<" | E "<<age<<' ';write_env(out,env);}
        }
        for(const auto& row:players){auto age=now-updated.at(row.first);if(age<=std::chrono::seconds(4)){out<<" | P "<<row.first<<' ';write_player(out,row.second);}}
        return out.str();
    }
    std::string apply(unsigned id,unsigned host,const std::string& line,const std::string& map,Clock::time_point now=Clock::now()){
        Player p;Environment e;bool has=false;
        if(!id||!parse_update(line,p,e,has)||p.map!=map)return "ERR invalid_coop";
        if(has&&id!=host)return "ERR host_only";
        if(players.size()>=player_limit&&!players.count(id))return "ERR coop_full";
        players[id]=std::move(p);updated[id]=now;
        if(has){owner=id;env=std::move(e);env_at=now;}
        ++revision;return snapshot(host,now);
    }
};
// No backwards jumps: avoid replaying timers. Cap corrections to six game hours.
// This affects the actual local SP clock, so the engine must explicitly opt in.
inline bool clock_target(const Environment& e,unsigned age_ms,uint64_t local,uint64_t& target){
    if(age_ms>4000||!range(e.factor,.01f,1000.f)||!e.time||e.time>9999999999999999ULL)return false;
    target=e.time+static_cast<uint64_t>(age_ms*static_cast<double>(e.factor));
    return target>local && target-local>=10000 && target-local<=21600000;
}
}
