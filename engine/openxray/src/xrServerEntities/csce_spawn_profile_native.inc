// Included at the end of xrServer_Objects_ALife_Monsters.cpp in game builds.
// The local XML definition, not an arbitrary network path, determines visuals.
#include "../xrGame/csce_npc_detail.hpp"
bool CSE_ALifeTraderAbstract::cst_apply_spawn_profile(const csce_detail::Detail& d){
    auto* stalker=smart_cast<CSE_ALifeHumanStalker*>(base());
    if(!stalker||stalker->m_bOnline||!stalker->g_Alive()||
       stalker->m_story_id!=ALife::_STORY_ID(-1)||
       stalker->m_spawn_story_id!=ALife::_SPAWN_STORY_ID(-1)||
       stalker->ID_Parent!=u16(-1)||!ai().get_alife()||
       !d.present||!d.extended||d.story||d.flags||!csce_detail::valid(d)||
       !d.profile.present||d.display_name.empty()||
       !stalker->name_replace()||d.name!=stalker->name_replace()||
       !stalker->s_name.c_str()||d.section!=stalker->s_name.c_str()||
       !m_sCharacterProfile.size()||d.profile.template_id!=m_sCharacterProfile.c_str()||
       !m_SpecificCharacter.size()||m_community_index!=d.profile.community||
       stalker->s_squad!=d.squad||stalker->s_group!=d.subgroup)return false;
    const auto& p=d.profile;
    const shared_str target(p.specific_id.c_str());
    if(!CSpecificCharacter::GetById(target,true)||
       !CSpecificCharacter::GetById(m_SpecificCharacter,true)||
       !CCharacterInfo::GetById(m_sCharacterProfile,true))return false;
    CCharacterInfo templ;templ.Load(m_sCharacterProfile);
    CSpecificCharacter chosen,old;
    chosen.Load(target);old.Load(m_SpecificCharacter);
    auto equal_text=[](LPCSTR a,LPCSTR b){return std::string(a?a:"")==std::string(b?b:"");};
    const auto normalize=[](LPCSTR a){return a&&*a?csce_detail::normalize_model(a):std::string("-");};
    auto* visual=smart_cast<CSE_Visual*>(base());
    if(!visual||d.model=="-"||normalize(chosen.Visual())!=d.model||
       chosen.Community().index()!=p.community||chosen.Community().team()!=stalker->s_team||
       !equal_text(chosen.IconName().c_str()?chosen.IconName().c_str():"-",p.icon.c_str())||
       !equal_text(chosen.sound_voice_prefix()&&*chosen.sound_voice_prefix()?chosen.sound_voice_prefix():"-",p.voice.c_str())||
       !FS.path_exist("$game_meshes$")||!FS.exist("$game_meshes$",d.model.c_str()))return false;
    if(target!=m_SpecificCharacter){
        // Only ordinary compatible variants of the same native template.
        // Never change a fixed profile, scripted model, supplies, or dialogue setup.
        if(templ.data()->m_CharacterId.size()||chosen.data()->m_bNoRandom||
           normalize(visual->get_visual())!=normalize(old.Visual())||
           !equal_text(old.SupplySpawn(),chosen.SupplySpawn())||
           !equal_text(old.NpcConfigSect(),chosen.NpcConfigSect())||
           old.terrain_sect()!=chosen.terrain_sect()||
           old.data()->m_StartDialog!=chosen.data()->m_StartDialog||
           old.data()->m_ActorDialogs!=chosen.data()->m_ActorDialogs||
           old.MoneyDef().inf_money!=chosen.MoneyDef().inf_money)return false;
        bool class_ok=!templ.data()->m_Class.size();
        for(const auto& cls:chosen.data()->m_Classes)if(cls==templ.data()->m_Class)class_ok=true;
        if(!class_ok)return false;
        const auto rank_delta=std::int64_t(chosen.Rank())-templ.data()->m_Rank;
        const auto rep_delta=std::int64_t(chosen.Reputation())-templ.data()->m_Reputation;
        if(!chosen.data()->m_bDefaultForCommunity&&
           ((templ.data()->m_Rank!=NO_RANK&&(rank_delta<=-10||rank_delta>=10))||
            (templ.data()->m_Reputation!=NO_REPUTATION&&(rep_delta<=-10||rep_delta>=10))))return false;
        const u32 saved_money=m_dwMoney;
        set_specific_character(target);
        m_dwMoney=saved_money;
    }else if(normalize(visual->get_visual())!=d.model)return false;
    m_character_name=d.display_name.c_str();
    m_rank=p.rank;m_reputation=p.reputation;
    return true;
}

 // Validate an ordinary human before the native factory allocates an ID.
 // Do not load remote paths or change the shared XML definition.
bool CSE_ALifeTraderAbstract::cst_prepare_human_replica(const csce_detail::Detail& d,unsigned team){
    auto* human=smart_cast<CSE_ALifeHumanStalker*>(base());
    if(!human||human->m_bOnline||!human->g_Alive()||!human->m_bDirectControl||
       !human->can_save()||!ai().get_alife()||
       human->m_story_id!=ALife::_STORY_ID(-1)||
       human->m_spawn_story_id!=ALife::_SPAWN_STORY_ID(-1)||
       human->m_group_id!=ALife::_OBJECT_ID(-1)||
       human->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)||
       !human->children.empty()||!human->used_ai_locations()||
       !human->move_offline()||!human->interactive()||
       !d.present||!d.extended||d.story||d.flags||!csce_detail::valid(d)||
       !d.profile.present||d.display_name.empty()||d.model=="-"||
       m_SpecificCharacter.size()||!m_sCharacterProfile.size()||
       d.profile.template_id!=m_sCharacterProfile.c_str())return false;
    const auto& p=d.profile;
    const shared_str target(p.specific_id.c_str());
    if(!CSpecificCharacter::GetById(target,true)||
       !CCharacterInfo::GetById(m_sCharacterProfile,true))return false;
    CCharacterInfo templ;templ.Load(m_sCharacterProfile);
    CSpecificCharacter chosen;chosen.Load(target);
    // Fixed/unique profiles are not safe to duplicate.
    if(templ.data()->m_CharacterId.size()||chosen.data()->m_bNoRandom||
       chosen.Community().index()!=p.community||chosen.Community().team()!=team||
       !chosen.Visual()||csce_detail::normalize_model(chosen.Visual())!=d.model||
       !FS.path_exist("$game_meshes$")||!FS.exist("$game_meshes$",d.model.c_str()))return false;
    const char* icon=chosen.IconName().c_str();
    const char* voice=chosen.sound_voice_prefix();
    if(p.icon!=(icon&&*icon?icon:"-")||p.voice!=(voice&&*voice?voice:"-"))return false;
    bool class_ok=!templ.data()->m_Class.size();
    for(const auto& cls:chosen.data()->m_Classes)if(cls==templ.data()->m_Class)class_ok=true;
    if(!class_ok)return false;
    const auto rank_delta=std::int64_t(chosen.Rank())-templ.data()->m_Rank;
    const auto rep_delta=std::int64_t(chosen.Reputation())-templ.data()->m_Reputation;
    if(!chosen.data()->m_bDefaultForCommunity&&
       ((templ.data()->m_Rank!=NO_RANK&&(rank_delta<=-10||rank_delta>=10))||
        (templ.data()->m_Reputation!=NO_REPUTATION&&(rep_delta<=-10||rep_delta>=10))))return false;
    // The factory owns the value until synchronous registration and supplies
    // finish. No native pointer or override is persisted in a save.
    cst_replica_profile=&d;
    human->s_squad=static_cast<u8>(d.squad);
    human->s_group=static_cast<u8>(d.subgroup);
    return true;
}
