#pragma once
#include "Actor.h"
#include "Inventory.h"
#include "eatable_item.h"
#include "csce_give_delivery.hpp"
#include "xrServer.h"
#include "xrServer_Objects_ALife_Items.h"

inline bool cst_give_item(CLevel& level,CActor& actor,CInventoryItem& item,csce_delivery::Item& result){
    auto& object=item.object();
    const auto section=object.cNameSect(),name=object.cName();
    if(!level.Server||!section.c_str()||!name.c_str()||object.ID()==u16(-1)||
       object.H_Parent()!=&actor||!object.Local()||object.getDestroy()||object.GetTmpPreDestroy()||
       object.story_id()!=ALife::_STORY_ID(-1)||item.IsQuestItem()||item.has_any_upgrades()||
       !item.Useful()||item.m_pInventory!=&actor.inventory()||item.CurrPlace()!=eItemPlaceRuck||
       actor.inventory().ActiveItem()==&item)return false;
    const auto& bag=actor.inventory().m_ruck;
    if(std::find(bag.begin(),bag.end(),&item)==bag.end())return false;
    auto* food=smart_cast<CEatableItem*>(&item);
    auto* server=level.Server->ID_to_entity(object.ID());
    if(!food||food->GetMaxUses()!=1||food->GetRemainingUses()!=1||!server||
       server->ID_Parent!=actor.ID()||!server->name_replace()||
       !server->s_name.c_str()||xr_strcmp(server->s_name.c_str(),section.c_str())||
       xr_strcmp(server->name_replace(),name.c_str())||!server->children.empty())return false;
    result={section.c_str(),name.c_str(),0};
    result.condition(item.GetCondition());
    return result.valid();
}
