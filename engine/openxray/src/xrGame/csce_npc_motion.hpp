#pragma once
#include <cmath>
namespace csce_npc_motion {
// Visual convergence hysteresis for checked exact human navigation goals.
// A moving NPC finishes the approach; an idle NPC ignores small target jitter.
inline bool reached(float dx,float dy,float dz,bool was_moving){
    const float d2=dx*dx+dy*dy+dz*dz;
    const float tolerance=was_moving?.12f:.24f;
    return std::isfinite(d2)&&d2<tolerance*tolerance;
}
// Do not skip path work before a moving NPC can reach its stop radius.
inline bool path_settled(float dx,float dy,float dz){
    return reached(dx,dy,dz,true);
}
// A new vertex, an expired lease or an inaccessible old point must always
// be handled by the normal checked native path acquisition.
inline bool retain_goal(bool same_vertex,bool live,bool old_accessible,
                        float dx,float dy,float dz){
    const float d2=dx*dx+dy*dy+dz*dz;
    return same_vertex&&live&&old_accessible&&std::isfinite(d2)&&d2<.1f*.1f;
}
}
