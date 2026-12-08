#pragma once
#include "csce_party.hpp"
#include <chrono>
#include <mutex>
namespace csce_peer_markers {
using Clock=std::chrono::steady_clock;
struct Marker {
    unsigned connection=0;
    std::string name,map;
    float x=0,y=0,z=0;
};
inline std::vector<Marker> select(const csce_party::Snapshot& snapshot){
    std::vector<Marker> out;
    if(!csce_party::valid(snapshot))return out;
    for(const auto& m:snapshot.members)
        if(m.id!=snapshot.self&&m.map!="-"&&m.alive)
            out.push_back({m.id,m.name,m.map,m.x,m.y,m.z});
    return out;
}
// Only network roster state, never an engine object ID. A stale snapshot
// must not leave a persistent map pin when the level or session stops.
class Cache {
    mutable std::mutex mutex_;
    std::vector<Marker> markers_;
    Clock::time_point at_{};
    bool active_=false;
public:
    void clear(){
        std::lock_guard<std::mutex> l(mutex_);
        active_=false;markers_.clear();at_={};
    }
    void publish(const csce_party::Snapshot& snapshot,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> l(mutex_);
        if(!csce_party::valid(snapshot)){markers_.clear();active_=false;at_={};return;}
        markers_=select(snapshot);at_=now;active_=true;
    }
    std::vector<Marker> read(Clock::time_point now=Clock::now())const{
        std::lock_guard<std::mutex> l(mutex_);
        if(!active_||now<at_||now-at_>std::chrono::milliseconds(750))return {};
        return markers_;
    }
};
inline Cache cache;
}
