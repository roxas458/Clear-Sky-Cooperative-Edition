#pragma once
#include <atomic>
#include <cstdint>
#include <cmath>
namespace cst_ai_authority {
// The network frame invalidates previous native-menu grants before
// processing a fresh accepted snapshot. No engine pointers cross threads.
// Zero is reserved for historical, time-limited local lab leases.
inline std::atomic<uint64_t> generation{1};
// Process-local instance serial, never a persistent save ID or a cross-peer ID.
inline std::atomic<uint64_t> instance_sequence{0};
inline uint64_t next_instance(){return instance_sequence.fetch_add(1,std::memory_order_relaxed)+1;}
// Leases are renewed only by freshly accepted host observations. A new
// snapshot still revokes every prior grant; the longer bound tolerates
// scheduling delay without retaining ownership through disconnects.
inline constexpr uint32_t route_lease_ms=2500;
inline constexpr uint32_t hold_lease_ms=2000;
// A goal remains meaningful even when the guest has reached it: dropping
// the route at the deadband restores the competing local AI destination.
inline bool route_candidate(float dx,float dy,float dz){
    const float d2=dx*dx+dy*dy+dz*dz;
    return std::isfinite(d2)&&d2<=6400.f&&std::abs(dy)<=3.f;
}
// Native human reconciliation uses the actual point inside the level
// graph cell. Keep the previous looser threshold for other entity types.
inline bool position_aligned(float dx,float dy,float dz,bool human){
    const float d2=dx*dx+dy*dy+dz*dz;
    const float tolerance=human?.25f:.45f;
    return std::isfinite(d2)&&d2<tolerance*tolerance;
}
inline bool precise_goal_changed(float dx,float dy,float dz){
    const float d2=dx*dx+dy*dy+dz*dz;
    return std::isfinite(d2)&&d2>=.1f*.1f;
}
inline bool destination_changed(uint32_t current_vertex,uint32_t target_vertex){
    return current_vertex!=target_vertex;
}
inline uint64_t current(){return generation.load(std::memory_order_acquire);}
inline void revoke(){generation.fetch_add(1,std::memory_order_acq_rel);}
inline bool time_valid(uint32_t deadline,uint32_t now){
    const uint32_t delta=deadline-now;
    return deadline&&delta&&delta<0x80000000u;
}
inline bool valid(uint64_t grant,uint32_t deadline,uint32_t now){
    return time_valid(deadline,now)&&(!grant||grant==current());
}
// Explicit ownership of ordinary native AI. A presentation-only grant
// must never suppress the native decision planner.
enum class Mode { Local, Route, Rest, Visual };
inline Mode mode(bool confirmed,bool ordinary,bool visual,bool aligned,bool stationary,bool route_possible){
    if(!confirmed)return Mode::Local;
    if(ordinary){
        if(aligned&&stationary)return Mode::Rest;
        if(route_possible)return Mode::Route;
        return Mode::Local;
    }
    return visual?Mode::Visual:Mode::Local;
}
inline bool planner_owned(bool ordinary_safe,bool route_live,bool idle_live){
    return ordinary_safe&&(route_live||idle_live);
}
inline bool settled(float old_x,float old_y,float old_z,float x,float y,float z){
    const float dx=x-old_x,dy=y-old_y,dz=z-old_z;
    return dx*dx+dy*dy+dz*dz<=.25f;
}
}
