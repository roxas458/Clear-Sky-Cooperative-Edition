#pragma once
#include <atomic>
#include <cstdint>
#include <cmath>
#include <chrono>
#include <string>
namespace csce_ai_authority {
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
// Main-thread authority shared by native NPC frames and the offline census
// producer. The two streams have independent revisions; never compare them.
// The scheduler receives only already-gated mailbox requests.
class SessionAuthority {
public:
    using Clock=std::chrono::steady_clock;
    enum class Acceptance { Rejected, Continued, Changed };
private:
    unsigned owner_=0;
    uint64_t revision_=0;
    std::string scope_;
    Clock::time_point at_{};
public:
    bool clear(){
        const bool had=owner_!=0;
        owner_=0;revision_=0;scope_.clear();at_={};return had;
    }
    bool fresh(Clock::time_point now)const{
        return owner_&&now>=at_&&now-at_<=std::chrono::milliseconds(route_lease_ms);
    }
    const char* admission_reason(unsigned owner,const std::string& scope,Clock::time_point now)const{
        if(!owner_)return "first_observation";
        if(owner_!=owner||scope_!=scope)return "owner_or_map_changed";
        return fresh(now)?"continued":"lease_expired";
    }
    Acceptance accept(unsigned owner,uint64_t revision,const std::string& scope,
                      Clock::time_point now=Clock::now()){
        if(!owner||!revision||scope.empty()||scope=="-")return Acceptance::Rejected;
        const bool same=owner_==owner&&scope_==scope;
        if(same&&revision<=revision_)return Acceptance::Rejected;
        const bool changed=!same||!fresh(now);
        owner_=owner;revision_=revision;scope_=scope;at_=now;
        return changed?Acceptance::Changed:Acceptance::Continued;
    }
    Clock::time_point deadline()const{
        return owner_?at_+std::chrono::milliseconds(route_lease_ms):Clock::time_point{};
    }
    bool allows_offline(unsigned owner,const std::string& scope,
                        Clock::time_point now=Clock::now())const{
        return owner&&owner==owner_&&scope==scope_&&fresh(now);
    }
};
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
// A standing/walking NPC that is far behind a checked host point may
// use the native run gait until it gets close. No transform or speed override.
inline constexpr float catchup_enter_m=4.f,catchup_exit_m=2.f;
inline bool route_catchup(float dx,float dy,float dz,bool already_running){
    const float d2=dx*dx+dy*dy+dz*dz;
    const float threshold=already_running?catchup_exit_m:catchup_enter_m;
    return std::isfinite(d2)&&std::abs(dy)<=1.5f&&d2>=threshold*threshold;
}
inline bool precise_goal_changed(float dx,float dy,float dz){
    const float d2=dx*dx+dy*dy+dz*dz;
    return std::isfinite(d2)&&d2>=.1f*.1f;
}
// A detail target outside the current checked graph cell is not jitter,
// even if it is only a few centimetres from the latest host point.
inline bool detail_goal_changed(bool old_inside,bool old_accessible,
                                float dx,float dy,float dz){
    return !old_inside||!old_accessible||!std::isfinite(dx)||!std::isfinite(dy)||
        !std::isfinite(dz)||precise_goal_changed(dx,dy,dz);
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
