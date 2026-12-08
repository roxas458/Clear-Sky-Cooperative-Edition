#pragma once
#include "csce_native_player_lifetime.hpp"
#include "csce_player_presence.hpp"
// Fictional game contact only. This never reports damage, touches a local
// object pointer or sends a native hit event for a client-only peer.
namespace csce_peer_contacts {
struct Hit { csce_native_player::Peer peer{}; float distance=0; };
inline bool first(const std::vector<csce_native_player::Contact>& rows,
    csce_presence::Vec origin,csce_presence::Vec direction,float limit,Hit& result,
    csce_native_player::Fresh::Clock::time_point now=csce_native_player::Fresh::Clock::now()){
    if(!std::isfinite(limit)||limit<=0.f||!csce_presence::finite(origin)||!csce_presence::finite(direction))return false;
    bool found=false;float nearest=limit;
    for(const auto& row:rows){
        if(!csce_native_player::valid(row.peer)||!row.fresh.current(now)||
            !csce_native_player::valid_transform(row.transform))continue;
        float hit=0;
        if(csce_presence::aim(origin,direction,{row.transform.x,row.transform.y,row.transform.z},row.motion,nearest,hit)&&
            hit>0.f&&hit<nearest){
            nearest=hit;result={row.peer,hit};found=true;
        }
    }
    return found;
}
}
