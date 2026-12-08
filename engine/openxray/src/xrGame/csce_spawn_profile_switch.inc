// Included in alife_switch_manager.cpp. Only the opt-in guest profile
// catalogue can supply a grant. No remote ID is used to find a local object.
static void cst_before_native_online(CSE_ALifeDynamicObject* object,const CALifeObjectRegistry& registry,
    const std::string& scope){
    auto* human=smart_cast<CSE_ALifeHumanStalker*>(object);
    if(!human||human->m_bOnline||!human->g_Alive()||!human->name_replace()||
       !human->s_name.c_str()||registry.object(human->ID,true)!=object)return;
    const auto grant=csce_spawn_profile::catalogue.find(scope,human->s_name.c_str(),human->name_replace());
    if(!grant.owner)return;
    // Native names must be unique in the current entire local registry.
    unsigned matches=0;
    for(const auto& item:registry.objects()){
        auto* e=item.second;
        if(e&&e->name_replace()&&grant.entity.detail.name==e->name_replace()&&++matches>1)return;
    }
    if(matches!=1||!csce_spawn_profile::catalogue.current(grant))return;
    if(human->cst_apply_spawn_profile(grant.entity.detail))
        Msg("[CSCE] Applied host profile before online spawn: %s",human->name_replace());
}
