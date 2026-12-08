// Feed a temporary goal to the current native level path. Remember the most
// recent goal requested by local AI so a disconnect does not strand the NPC.
#include "csce_ai_authority.hpp"
#include "csce_npc_motion.hpp"

bool CMovementManager::cst_follow(u32 vertex,const Fvector* exact)
{
    m_cst_pending_vertex=u32(-1);
    const bool building=wait_for_distributed_computation();
    const char* reason=nullptr;
    if(!enabled())reason="disabled";
    else if(m_path_type!=MovementManager::ePathTypeLevelPath&&
        !(exact&&(m_path_type==MovementManager::ePathTypeNoPath||
           m_path_type==MovementManager::ePathTypePatrolPath||
           m_path_type==MovementManager::ePathTypeGamePath)))reason="path_type";
    else if(!exact&&building)reason="distributed_pending";
    else if(!object().cst_can_follow())reason="native_guard";
    else if(!ai().get_level_graph()||!ai().level_graph().valid_vertex_id(vertex))reason="invalid_vertex";
    else if(!restrictions().accessible(vertex))reason="inaccessible";
    else if(exact&&(!std::isfinite(exact->x)||!std::isfinite(exact->y)||!std::isfinite(exact->z)||
        !ai().level_graph().inside(vertex,*exact)||!restrictions().accessible(*exact)))reason="inaccessible_exact";
    if(reason){
        // Bounded across all NPCs, not one unbounded line per snapshot.
        static u32 last_report=0;
        const u32 now=Device.dwTimeGlobal;
        if(!last_report||now-last_report>=1000){
            last_report=now;
            Msg("[CSCE NPC route reject] native=%u vertex=%u reason=%s",
                unsigned(object().ID()),unsigned(vertex),reason);
        }
        return false;
    }
    if(building){
        // An identical live request only renews its observation. A new point
        // must wait until the native builder no longer owns the path.
        const auto now=Device.dwTimeGlobal;
        const auto epoch=csce_ai_authority::current();
        const auto deadline=now+csce_ai_authority::route_lease_ms;
        if(m_path_type==MovementManager::ePathTypeLevelPath&&m_cst_vertex==vertex&&m_cst_exact&&
           (m_cst_epoch==epoch||m_cst_epoch+1==epoch)&&csce_ai_authority::time_valid(m_cst_until,now)&&
           !csce_ai_authority::precise_goal_changed(exact->x-m_cst_goal.x,
               exact->y-m_cst_goal.y,exact->z-m_cst_goal.z)&&
           ai().level_graph().inside(vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal)){
            // Sub-10cm jitter must not invalidate an in-flight native
            // builder. Keep the last checked point until a real change.
            m_cst_epoch=epoch;m_cst_until=deadline;
            return true;
        }
        m_cst_pending_vertex=vertex;m_cst_pending_goal=*exact;
        m_cst_pending_epoch=epoch;m_cst_pending_until=deadline;
        // A small same-cell change may finish the existing native path
        // calculation before the newer checked target is installed.
        // Keep only the original deadline, never extend the old goal.
        const bool retain=m_path_type==MovementManager::ePathTypeLevelPath&&
            m_cst_vertex==vertex&&m_cst_exact&&
            (m_cst_epoch==epoch||m_cst_epoch+1==epoch)&&
            csce_ai_authority::time_valid(m_cst_until,now)&&
            csce_ai_authority::position_aligned(exact->x-m_cst_goal.x,
                exact->y-m_cst_goal.y,exact->z-m_cst_goal.z,false)&&
            ai().level_graph().inside(vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal);
        if(retain)m_cst_epoch=epoch;
        else m_cst_until=now;
        return false;
    }
    if (m_cst_vertex == u32(-1)||m_path_type!=MovementManager::ePathTypeLevelPath||
        level_dest_vertex_id()!=m_cst_vertex){
        m_cst_local_path=m_path_type;
        m_cst_local_vertex = level_dest_vertex_id();
        m_cst_local_detail=detail().dest_position();
        m_cst_saved_detail=true;
    }
    if (!ai().level_graph().valid_vertex_id(m_cst_local_vertex) ||
        !restrictions().accessible(m_cst_local_vertex))
        m_cst_local_vertex=u32(-1); // no stale destination to restore
    // A small same-cell update renews a live checked point without
    // shifting the goal after every new snapshot. Never retain it across
    // a path ownership change, an expired lease or an inaccessible point.
    const auto epoch=csce_ai_authority::current();
    const bool retain_exact=exact&&m_cst_exact&&
        m_path_type==MovementManager::ePathTypeLevelPath&&
        level_dest_vertex_id()==m_cst_vertex&&
        csce_npc_motion::retain_goal(m_cst_vertex==vertex,
            (m_cst_epoch==epoch||m_cst_epoch+1==epoch)&&
                csce_ai_authority::time_valid(m_cst_until,Device.dwTimeGlobal),
            ai().level_graph().inside(vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal),
            exact->x-m_cst_goal.x,exact->y-m_cst_goal.y,exact->z-m_cst_goal.z);
    m_cst_vertex = vertex;
    m_cst_exact=exact!=nullptr;
    if(exact){
        if(!retain_exact)m_cst_goal=*exact;
        set_path_type(MovementManager::ePathTypeLevelPath);
    }
    object().cst_clear_idle();
    m_cst_epoch = csce_ai_authority::current();
    m_cst_until = Device.dwTimeGlobal + csce_ai_authority::route_lease_ms;
    // A repeated host sample renews the lease without rebuilding the path.
    if(csce_ai_authority::destination_changed(level_dest_vertex_id(),vertex))
        level_path().set_dest_vertex(vertex);
    m_path_actuality = m_path_actuality && level_path().actual();
    return true;
}

bool CMovementManager::cst_follow_active() const{
    if(m_cst_vertex==u32(-1)||!csce_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal)||
       m_path_type!=MovementManager::ePathTypeLevelPath||!enabled()||!object().cst_can_follow())return false;
    const auto* graph=ai().get_level_graph();
    return graph&&graph->valid_vertex_id(m_cst_vertex)&&restrictions().accessible(m_cst_vertex)&&
        (!m_cst_exact||(graph->inside(m_cst_vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal)));
}

void CMovementManager::cst_expire_follow()
{
    if(wait_for_distributed_computation())return;
    if(m_cst_pending_vertex!=u32(-1)){
        const auto vertex=m_cst_pending_vertex;
        m_cst_pending_vertex=u32(-1);
        if(csce_ai_authority::valid(m_cst_pending_epoch,m_cst_pending_until,Device.dwTimeGlobal)&&
           cst_follow(vertex,&m_cst_pending_goal))
            m_cst_until=m_cst_pending_until; // expiry belongs to the original observation
    }
    if (m_cst_vertex == u32(-1)) return;
    if(cst_follow_active())return;
    const bool restore = m_path_type==MovementManager::ePathTypeLevelPath && level_dest_vertex_id()==m_cst_vertex;
    m_cst_vertex = u32(-1);
    m_cst_epoch = 0;
    m_cst_exact=false;
    const bool saved_detail=m_cst_saved_detail;
    m_cst_saved_detail=false;
    if (restore && object().cst_can_follow() && ai().get_level_graph() && ai().level_graph().valid_vertex_id(m_cst_local_vertex) && restrictions().accessible(m_cst_local_vertex)) {
        level_path().set_dest_vertex(m_cst_local_vertex);
        const auto& graph=ai().level_graph();
        if(saved_detail&&graph.inside(m_cst_local_vertex,m_cst_local_detail)&&
            restrictions().accessible(m_cst_local_detail))
            detail().set_dest_position(m_cst_local_detail);
        else{
            const auto center=graph.vertex_position(m_cst_local_vertex);
            if(restrictions().accessible(center))detail().set_dest_position(center);
        }
        m_path_actuality = false;
    }else if(restore&&m_cst_local_path==MovementManager::ePathTypeLevelPath&&
        object().cst_can_follow()&&ai().get_level_graph()){
        const auto vertex=object().ai_location().level_vertex_id();
        const auto& at=object().Position();
        const auto& graph=ai().level_graph();
        if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,at)&&
           restrictions().accessible(vertex)&&restrictions().accessible(at)){
            level_path().set_dest_vertex(vertex);
            detail().set_dest_position(at);
            m_path_actuality=false;
        }
    }
    if(restore)set_path_type(m_cst_local_path);
}

const Fvector* CMovementManager::cst_exact_goal() const
{
    return m_cst_exact&&cst_follow_active()?&m_cst_goal:nullptr;
}

void CMovementManager::cst_cancel_follow()
{
    m_cst_pending_vertex=u32(-1);
    m_cst_until=Device.dwTimeGlobal;
    cst_expire_follow();
}
