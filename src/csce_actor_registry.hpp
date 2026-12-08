#pragma once
// Server-owned logical bindings, not remote X-Ray actor creation.
// A native object ID is scoped to one client's engine instance.
#include <chrono>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include "csce_native_inventory.hpp"
#include "csce_player_equipment.hpp"
namespace csce_actor_registry {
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
    bool loaded=true;
    std::string appearance="-";
};
enum class Life { Loaded, Dead, Hidden, Stale };
inline const char* life_name(Life life){
    switch(life){
    case Life::Loaded:return "loaded";
    case Life::Dead:return "dead";
    case Life::Hidden:return "hidden";
    default:return "stale";
    }
}
inline Life life_of(const Actor& a,Clock::time_point now){
    if(!a.loaded)return Life::Hidden;
    if(now<a.at||now-a.at>std::chrono::seconds(3))return Life::Stale;
    return a.alive?Life::Loaded:Life::Dead;
}
class Registry {
    std::map<unsigned,Actor> actors;
    uint64_t next=1;
    csce_native_inventory::Store inventory_;
public:
    bool observe(unsigned connection,unsigned participant,unsigned native,uint64_t incarnation,
        const std::string& map,unsigned alive,Clock::time_point now=Clock::now()){
        if(!connection||!valid(native,incarnation)||map.empty()||alive>1)return false;
        auto it=actors.find(connection);
        if(it!=actors.end()){
            const auto& previous=it->second;
            if(incarnation<previous.incarnation||now<previous.at||
               participant!=previous.participant||
               (incarnation==previous.incarnation&&native!=previous.native))return false;
        }
        if(it==actors.end()&&actors.size()>=limit)return false;
        // An expired or hidden observation cannot resurrect an old binding.
        // Changes to life, map or native incarnation are distinct generations.
        const bool same=it!=actors.end()&&it->second.loaded&&
            now-it->second.at<=std::chrono::seconds(3)&&it->second.native==native&&
            it->second.incarnation==incarnation&&it->second.map==map&&
            it->second.participant==participant&&it->second.alive==alive;
        if(!same&&next>max_incarnation)return false;
        const auto binding=same?it->second.binding:next++;
        if(!same)inventory_.remove(connection);
        actors[connection]={connection,participant,native,incarnation,binding,map,alive,now,true};
        return true;
    }
    // Unloading keeps the last identity to reject out-of-order observations.
    // Disconnect forgets it; a different connection gets a fresh binding.
    void appearance(unsigned connection,const std::string& value){
        auto it=actors.find(connection);
        csce_equipment::Presentation parsed;
        if(it!=actors.end()&&csce_equipment::parse_presentation(value,parsed)&&
           (!parsed.actor.present||it->second.alive||!parsed.actor.health))
            it->second.appearance=value;
    }
    void hide(unsigned connection){
        inventory_.remove(connection);
        auto it=actors.find(connection);if(it!=actors.end())it->second.loaded=false;
    }
    void remove(unsigned connection){inventory_.remove(connection);actors.erase(connection);}
    std::string inventory_submit(unsigned connection,std::istream& in,Clock::time_point now=Clock::now()){
        const auto* actor=current(connection,now);
        csce_native_inventory::Snapshot s;
        if(!actor||!actor->alive||!csce_native_inventory::read(in,s)||
           s.native!=actor->native||s.incarnation!=actor->incarnation||s.map!=actor->map)
            return "ERR native_inventory_identity";
        if(!inventory_.put(connection,actor->binding,s,now))return "ERR native_inventory_invalid";
        return "OK NATIVEINV";
    }
    const csce_native_inventory::Record* inventory_record(unsigned connection,Clock::time_point now=Clock::now())const{
        const auto* actor=current(connection,now);
        return actor&&actor->alive?inventory_.current(connection,actor->binding,now):nullptr;
    }
    std::string state_view(unsigned requester,unsigned target,Clock::time_point now=Clock::now())const{
        const auto* self=current(requester,now);
        const auto* peer=current(target,now);
        if(!self||!peer||self->map!=peer->map)return "ERR native_state_unavailable";
        csce_equipment::Presentation parsed;
        if(!csce_equipment::parse_presentation(peer->appearance,parsed)||!parsed.actor.present)
            return "ERR native_state_unavailable";
        // Return a canonical observation, not an instruction to restore it.
        std::ostringstream s;s<<"NATIVESTATE 1 "<<peer->connection<<' '<<peer->participant
            <<' '<<peer->binding<<' '<<peer->incarnation<<' '<<peer->map<<' '<<peer->alive
            <<' '<<csce_equipment::actor_presentation("-","-",parsed.actor);
        return s.str();
    }
    std::string inventory_view(unsigned requester,unsigned target,Clock::time_point now=Clock::now())const{
        const auto* self=current(requester,now);
        const auto* peer=current(target,now);
        if(!self||!peer||!self->alive||!peer->alive||self->map!=peer->map)
            return "ERR native_inventory_unavailable";
        return inventory_.view(target,peer->binding,now);
    }
    const Actor* current(unsigned connection,Clock::time_point now=Clock::now())const{
        auto i=actors.find(connection);
        return i==actors.end()||!i->second.loaded||now<i->second.at||now-i->second.at>std::chrono::seconds(3)?nullptr:&i->second;
    }
    // Historical fields in hidden/stale rows are diagnostic only.
    // No position or native control data is carried by this view.
    std::string lifecycle(Clock::time_point now=Clock::now())const{
        std::ostringstream s;s<<"ACTORLIFE 1 "<<actors.size();
        for(const auto& item:actors){
            const auto& a=item.second;
            s<<" | "<<a.connection<<' '<<a.participant<<' '<<a.binding<<' '<<a.native<<' '
                <<a.incarnation<<' '<<a.map<<' '<<life_name(life_of(a,now));
        }
        return s.str();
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
