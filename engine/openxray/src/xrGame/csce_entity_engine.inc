// Included only in the A-Life update translation unit.
// This ledger is intentionally transient: loaded saves are not treated as
// owned replicas and cannot authorize withdrawal of existing game objects.
struct CstOwnedReplica {
    u16 id;
    const CSE_ALifeDynamicObject* address;
    std::string name,section;
};
static unsigned cst_entity_update(CALifeUpdateManager& manager,const CALifeObjectRegistry& registry,
    const csce_zone::Mailbox::Request& request,const csce_zone::Census& local,
    const std::vector<csce_zone::Row>& rows){
    static csce_entity::Tracker tracker;
    static std::map<std::string,CstOwnedReplica> owned;
    static uint64_t generation=0,authority=0,request_epoch=0;
    static csce_entity::CreationBudget budget;
    if(generation!=request.gen||(request.remote.owner&&authority!=request.remote.owner)){
        tracker.clear();owned.clear();generation=request.gen;authority=request.remote.owner;
    }
    // A temporary authorization interruption does not forget which
    // native replicas were already created in this registry.
    if(request_epoch!=request.epoch){tracker.invalidate();request_epoch=request.epoch;}
    if(!request.entities||!request.reconcile||request.role!=1){
        tracker.invalidate();return 0;
    }
    if(!request.remote.owner){tracker.invalidate();return 0;}
    if(!local.complete){tracker.update(local,request.remote,{});return 0;}
    std::set<std::string> keys,names;
    std::map<std::string,std::set<unsigned>> templates;
    for(const auto& row:rows)
        if(csce_entity::candidate(row,local.scope))templates[row.section].insert(row.team);
    for(const auto& item:registry.objects()){
        auto* o=item.second;if(o&&o->name_replace())names.insert(o->name_replace());
    }
    for(auto it=owned.begin();it!=owned.end();){
        auto* o=registry.object(it->second.id,true);
        if(!o||o!=it->second.address||!o->name_replace()||
           it->second.name!=o->name_replace()||it->second.section!=o->s_name.c_str()||
           o->m_tSpawnID!=u16(-1))it=owned.erase(it);
        else{keys.insert(it->first);++it;}
    }
    const auto decisions=tracker.update(local,request.remote,keys);
    for(const auto& key:decisions.retire_humans){
        const auto found=owned.find(key);
        if(found!=owned.end())
            Msg("[CSCE entity lifecycle] human retirement deferred name=%s native=%u reason=inventory_script_ownership",
                found->second.name.c_str(),unsigned(found->second.id));
    }
    const auto& graph=ai().game_graph();
    // At most one operation per scheduler pass, eight creations per rolling 30 seconds.
    for(const auto& key:decisions.withdraw){
        if(!csce_zone::mailbox.still_current(request))break;
        const auto it=owned.find(key);if(it==owned.end())continue;
        auto* o=registry.object(it->second.id,true);
        auto* m=smart_cast<CSE_ALifeMonsterAbstract*>(o);
        if(!o||o!=it->second.address||smart_cast<CSE_ALifeHumanStalker*>(o)||!cst_zone_free(m)||
           !graph.valid_vertex_id(o->m_tGraphID)||
           graph.header().level(graph.vertex(o->m_tGraphID)->level_id()).name().c_str()==local.scope)continue;
        Msg("[CSCE entity lifecycle] withdrawing owned offline replica name=%s native=%u",
            it->second.name.c_str(),unsigned(it->second.id));
        manager.release(o,true);owned.erase(it);tracker.mark_withdrawn(key);return 1;
    }
    if(!budget.available())return 0;
    for(const auto& item:decisions.create){
        if(!csce_zone::mailbox.still_current(request))break;
        const auto& r=item.second;
        // Humans carry a checked native profile. The factory validates the
        // installed XML, class, community and visual before registration.
        // Keep the existing local-template requirement for mutants.
        if(names.count(r.name)||(r.kind!="npc"&&(!templates.count(r.section)||!templates.at(r.section).count(r.team)))||
           !pSettings->section_exist(r.section.c_str())||
           !graph.valid_vertex_id(r.graph)||!graph.accessible(r.graph))continue;
        const auto* vertex=graph.vertex(r.graph);
        if(graph.header().level(vertex->level_id()).name().c_str()!=r.level||r.level==local.scope)continue;
        auto* abstract=manager.spawn_item(r.section.c_str(),vertex->level_point(),vertex->level_vertex_id(),
            static_cast<GameGraph::_GRAPH_ID>(r.graph),u16(-1),true,r.name.c_str(),r.team,
            r.kind=="npc"?&r.appearance:nullptr);
        auto* o=smart_cast<CSE_ALifeDynamicObject*>(abstract);
        if(!o)continue;
        // Factory already validated the type before native registration.
        // Track humans as well as mutants; only the latter can enter
        // physical withdrawal. Never adopt an existing native object.
        owned.emplace(item.first,CstOwnedReplica{o->ID,o,r.name,r.section});
        Msg("[CSCE entity lifecycle] created kind=%s section=%s name=%s native=%u level=%s",
            r.kind.c_str(),r.section.c_str(),r.name.c_str(),unsigned(o->ID),r.level.c_str());
        tracker.mark_created(item.first);budget.record();return 1;
    }
    return 0;
}
