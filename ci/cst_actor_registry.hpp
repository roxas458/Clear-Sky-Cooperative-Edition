#pragma once
// Server-owned logical bindings, not remote X-Ray actor creation.
// A native object ID is scoped to one client's engine instance.
#include <chrono>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
namespace cst_actor_registry {
using Clock=std::chrono::steady_clock;
constexpr unsigned limit=4, invalid_native_id=65535;
constexpr uint64_t max_incarnation=9007199254740991ULL;
inline bool valid(unsigned native,uint64_t incarnation){
    return native<invalid_native_id&&incarnation&&incarnation<=max_incarnation;
}
struct Actor {
    unsigned connection=0,participant=0,native=0;
    uint64_t incarnation=0,binding=0;
    std::string map;
    unsigned alive=0;
    Clock::time_point at{};
};
class Registry {
    std::map<unsigned,Actor> actors;
    uint64_t next=1;
public:
    bool observe(unsigned connection,unsigned participant,unsigned native,uint64_t incarnation,
        const std::string& map,unsigned alive,Clock::time_point now=Clock::now()){
        if(!connection||!valid(native,incarnation)||map.empty()||alive>1)return false;
        auto it=actors.find(connection);
        if(it!=actors.end()&&incarnation<it->second.incarnation)return false;
        if(it==actors.end()&&actors.size()>=limit)return false;
        const bool same=it!=actors.end()&&it->second.native==native&&
            it->second.incarnation==incarnation&&it->second.map==map&&it->second.participant==participant;
        if(!same&&next==UINT64_MAX)return false;
        const auto binding=same?it->second.binding:next++;
        actors[connection]={connection,participant,native,incarnation,binding,map,alive,now};
        return true;
    }
    void remove(unsigned connection){actors.erase(connection);}
    const Actor* current(unsigned connection,Clock::time_point now=Clock::now())const{
        auto i=actors.find(connection);
        return i==actors.end()||now-i->second.at>std::chrono::seconds(3)?nullptr:&i->second;
    }
    std::string snapshot(Clock::time_point now=Clock::now())const{
        std::ostringstream rows;unsigned n=0;
        for(const auto& item:actors){
            const auto* a=current(item.first,now);if(!a)continue;
            ++n;rows<<" | "<<a->connection<<' '<<a->participant<<' '<<a->binding<<' '
                <<a->native<<' '<<a->incarnation<<' '<<a->map<<' '<<a->alive;
        }
        return "ACTORREAD 1 "+std::to_string(n)+rows.str();
    }
};
}
