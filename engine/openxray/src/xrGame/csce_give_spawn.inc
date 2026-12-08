// The server registers the parent link and allocates an ID synchronously.
// The corresponding client inventory object can appear on a later frame.
#include "csce_give_delivery.hpp"
#include "xrServer.h"
u16 cst_give_spawn(CLevel& level,const csce_delivery::Item& payload,const char* marker,
    const Fvector& position,u32 vertex,u16 parent){
    if(!level.Server||!level.game_configured||!level.game||level.game->Type()!=eGameIDSingle||
       !ai().get_alife()||!ai().get_level_graph()||!ai().level_graph().valid_vertex_id(vertex)||
       !level.Server->ID_to_entity(parent)||!payload.valid()||!pSettings||
       !pSettings->section_exist(payload.section.c_str()))return u16(-1);
    auto* entity=level.spawn_item(payload.section.c_str(),position,vertex,parent,true);
    if(!entity)return u16(-1);
    auto* item=smart_cast<CSE_ALifeInventoryItem*>(entity);
    if(!item){F_entity_Destroy(entity);return u16(-1);}
    entity->set_name_replace(marker);
    item->m_fCondition=payload.condition();
    NET_Packet packet;
    entity->Spawn_Write(packet,TRUE);
    F_entity_Destroy(entity);
    ClientID sender;sender.set(0xffff);
    u16 type;packet.r_begin(type);
    if(type!=M_SPAWN)return u16(-1);
    auto* registered=level.Server->Process_spawn(packet,sender);
    return registered?registered->ID:u16(-1);
}
