#pragma once
#include <array>
#include <chrono>
namespace csce_netopt {
// WORLD carries live NPC observations. Prefer it only when already due
// and the oldest competing bulk job has waited less than this window.
// This changes selection, not the existing send intervals or RPC budget.
inline constexpr auto npc_priority_window=std::chrono::milliseconds(100);
template<class Time>
int choose_npc_bulk(Time now,const std::array<Time,3>& due){
    int oldest=-1;
    for(int i=0;i<3;++i)
        if(due[i]<=now&&(oldest<0||due[i]<due[oldest]))oldest=i;
    if(oldest>0&&due[0]<=now&&now-due[oldest]<npc_priority_window)return 0;
    return oldest;
}
}
