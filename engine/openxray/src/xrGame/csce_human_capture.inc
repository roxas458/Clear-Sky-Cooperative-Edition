// Included in the scheduler-side census code. Never randomize a host profile.
static void cst_capture_human(CSE_ALifeMonsterAbstract* creature,csce_zone::Row& r){
    auto* h=smart_cast<CSE_ALifeHumanStalker*>(creature);
    if(!h||h->m_bOnline||!h->g_Alive()||h->m_tSpawnID!=u16(-1)||
       h->m_story_id!=ALife::_STORY_ID(-1)||h->m_spawn_story_id!=ALife::_SPAWN_STORY_ID(-1)||
       h->ID_Parent!=u16(-1)||h->m_group_id!=ALife::_OBJECT_ID(-1)||
       h->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)||!h->m_bDirectControl||
       !h->used_ai_locations()||!h->interactive()||!h->move_offline()||!h->can_save()||
       !h->m_sCharacterProfile.size()||!h->m_SpecificCharacter.size()||
       !CSpecificCharacter::GetById(h->m_SpecificCharacter,true))return;
    auto* visual=smart_cast<CSE_Visual*>(h);
    if(!visual||!visual->get_visual())return;
    CSpecificCharacter chosen;chosen.Load(h->m_SpecificCharacter);
    if(!chosen.Visual()||csce_detail::normalize_model(chosen.Visual())!=
        csce_detail::normalize_model(visual->get_visual()))return;
    auto& d=r.appearance;auto& p=d.profile;
    d.present=d.extended=p.present=true;d.section=r.section;d.name=r.name;
    d.model=csce_detail::normalize_model(visual->get_visual());
    d.squad=h->s_squad;d.subgroup=h->s_group;d.display_name=h->m_character_name.c_str();
    p.template_id=h->m_sCharacterProfile.c_str();p.specific_id=h->m_SpecificCharacter.c_str();
    const char* icon=h->m_icon_name.c_str();const char* voice=chosen.sound_voice_prefix();
    p.icon=icon&&*icon?icon:"-";p.voice=voice&&*voice?voice:"-";
    // Character rank belongs to the serialized trader profile, not the
    // separate monster rank from the creature's configuration section.
    const auto& trader=static_cast<const CSE_ALifeTraderAbstract&>(*h);
    p.rank=trader.m_rank;p.reputation=trader.m_reputation;p.community=trader.m_community_index;
    if(!csce_zone::human_appearance(r))d={};
}
