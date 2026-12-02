#pragma once
#include <atomic>
#include <cstdint>
namespace cst_ai_authority {
// The network frame invalidates previous native-menu grants before
// processing a fresh accepted snapshot. No engine pointers cross threads.
// Zero is reserved for historical, time-limited local lab leases.
inline std::atomic<uint64_t> generation{1};
inline uint64_t current(){return generation.load(std::memory_order_acquire);}
inline void revoke(){generation.fetch_add(1,std::memory_order_acq_rel);}
inline bool time_valid(uint32_t deadline,uint32_t now){
    const uint32_t delta=deadline-now;
    return deadline&&delta&&delta<0x80000000u;
}
inline bool valid(uint64_t grant,uint32_t deadline,uint32_t now){
    return time_valid(deadline,now)&&(!grant||grant==current());
}
inline bool settled(float old_x,float old_y,float old_z,float x,float y,float z){
    const float dx=x-old_x,dy=y-old_y,dz=z-old_z;
    return dx*dx+dy*dy+dz*dz<=.25f;
}
}
