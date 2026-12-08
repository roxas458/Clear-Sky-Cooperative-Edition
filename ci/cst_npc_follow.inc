// Feed a temporary goal to the current native level path. Remember the most
// recent goal requested by local AI so a disconnect does not strand the NPC.
bool CMovementManager::cst_follow(u32 vertex)
{
    if (!enabled() || m_path_type != MovementManager::ePathTypeLevelPath ||
        wait_for_distributed_computation() || !object().cst_can_follow() ||
        !ai().level_graph().valid_vertex_id(vertex) || !restrictions().accessible(vertex))
        return false;
    if (m_cst_vertex == u32(-1))
        m_cst_local_vertex = level_dest_vertex_id();
    if (!ai().level_graph().valid_vertex_id(m_cst_local_vertex) ||
        !restrictions().accessible(m_cst_local_vertex))
        return false;
    m_cst_vertex = vertex;
    m_cst_until = Device.dwTimeGlobal + 1500;
    level_path().set_dest_vertex(vertex);
    m_path_actuality = m_path_actuality && level_path().actual();
    return true;
}

void CMovementManager::cst_expire_follow()
{
    if (m_cst_vertex == u32(-1)) return;
    if (s32(m_cst_until-Device.dwTimeGlobal)>0 && m_path_type==MovementManager::ePathTypeLevelPath &&
        object().cst_can_follow() && restrictions().accessible(m_cst_vertex)) return;
    const bool restore = level_dest_vertex_id()==m_cst_vertex;
    m_cst_vertex = u32(-1);
    if (restore && ai().level_graph().valid_vertex_id(m_cst_local_vertex) && restrictions().accessible(m_cst_local_vertex)) {
        level_path().set_dest_vertex(m_cst_local_vertex);
        m_path_actuality = false;
    }
}
