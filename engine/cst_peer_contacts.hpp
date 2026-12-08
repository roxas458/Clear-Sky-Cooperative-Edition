#pragma once
#include "cst_native_player_lifetime.hpp"
#include "cst_player_presence.hpp"
// Fictional game contact only. This never reports damage, touches a local
// object pointer or sends a native hit event for a client-only peer.
namespace cst_peer_contacts {
struct Hit { cst_native_player::Peer peer{}; float distance=0; };
inline bool first(const std::vector<cst_native_player::Contact>& rows,
    cst_presence::Vec origin,cst_presence::Vec direction,float limit,Hit& result,
    cst_native_player::Fresh::Clock::time_point now=cst_native_player::Fresh::Clock::now()){
    if(!std::isfinite(limit)||limit<=0.f||!cst_presence::finite(origin)||!cst_presence::finite(direction))return false;
    bool found=false;float nearest=limit;
    for(const auto& row:rows){
        if(!cst_native_player::valid(row.peer)||!row.fresh.current(now)||
            !cst_native_player::valid_transform(row.transform))continue;
        float hit=0;
        if(cst_presence::aim(origin,direction,{row.transform.x,row.transform.y,row.transform.z},row.motion,nearest,hit)&&
            hit>0.f&&hit<nearest){
            nearest=hit;result={row.peer,hit};found=true;
        }
    }
    return found;
}
}
