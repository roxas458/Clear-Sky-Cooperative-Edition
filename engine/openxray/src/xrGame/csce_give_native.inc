// Runs on the native game thread. The bridge only exchanges copies of text.
using GiveExchange=int(*)(const char*,char*,unsigned);
GiveExchange give_exchange=nullptr;
std::chrono::steady_clock::time_point next_give{};
std::string give_receipt;
uint64_t give_incarnation=0;
csce_delivery::DebitAttempt give_debit_attempt;

bool give_debit(CLevel& level,CActor& actor,const csce_delivery::Work& work){
    auto& cursor=actor.cst_give_cursor;
    const auto id=static_cast<u16>(work.entry.native);
    auto* object=level.Objects.net_Find(id);
    auto* entity=level.Server->ID_to_entity(id);
    if(cursor.pending&&cursor.object!=id)return false;
    if(!object&&!entity)return cursor.pending==work.serial&&cursor.object==id;
    if(!entity||!object)return false;
    auto* item=smart_cast<CInventoryItem*>(object);
    csce_delivery::Item observed;
    if(!item||!cst_give_item(level,actor,*item,observed)||!(observed==work.entry.item))return false;
    // Keep checking registry visibility, but do not queue another
    // destruction while the original engine operation is still pending.
    if(!give_debit_attempt.claim(work.scope,work.incarnation,work.serial,id))return false;
    cursor.pending=work.serial;cursor.object=id;
    item->object().DestroyObject();
    return false;
}
bool give_credit(CLevel& level,CActor& actor,const csce_delivery::Work& work,const std::string& marker){
    auto& cursor=actor.cst_give_cursor;
    auto* parent=level.Server->ID_to_entity(actor.ID());
    if(!parent)return false;
    u16 id=u16(-1);
    for(const auto child:parent->children){
        auto* entity=level.Server->ID_to_entity(child);
        if(!entity||entity->ID_Parent!=actor.ID()||!entity->name_replace()||
           marker!=entity->name_replace())continue;
        if(id!=u16(-1)||!entity->s_name.c_str()||work.entry.item.section!=entity->s_name.c_str())return false;
        id=child;
    }
    if(id==u16(-1)){
        if(cursor.pending||actor.inventory().m_all.size()>=csce_native_inventory::limit)return false;
        const auto vertex=actor.ai_location().level_vertex_id();
        if(!ai().get_level_graph()||!ai().level_graph().valid_vertex_id(vertex))return false;
        cursor.pending=work.serial;
        cursor.object=cst_give_spawn(level,work.entry.item,marker.c_str(),actor.Position(),vertex,actor.ID());
        // Process_spawn returns null only before an object has been registered.
        if(cursor.object==u16(-1))cursor.pending=0;
        return false;
    }
    if(cursor.pending&&cursor.object!=id)return false;
    cursor.pending=work.serial;cursor.object=id;
    auto* object=level.Objects.net_Find(id);
    auto* item=smart_cast<CInventoryItem*>(object);
    csce_delivery::Item observed;
    if(!item||!cst_give_item(level,actor,*item,observed)||observed.section!=work.entry.item.section||
       observed.name!=marker)return false;
    // Some CEatableItem classes derive condition from portions during spawn.
    // Restore the exact captured value on this uniquely marked owned item.
    if(observed.bits!=work.entry.item.bits){
        item->SetCondition(work.entry.item.condition());
        auto* entity=smart_cast<CSE_ALifeInventoryItem*>(level.Server->ID_to_entity(id));
        if(entity)entity->m_fCondition=work.entry.item.condition();
        return false;
    }
    return true;
}
void give_finished(csce_delivery::Cursor& cursor){
    Msg("[CSCE item transfer] confirmed serial=%u object=%u",cursor.pending,cursor.object);
    cursor.last=cursor.pending;cursor.pending=0;cursor.object=65535;cursor.observed=false;
    give_receipt.clear();
}
void give_frame(CLevel& level,CActor& actor,std::chrono::steady_clock::time_point now){
    if(!give_exchange||now<next_give||!world_role||!world_role()||!inv_scan_submit||
       !csce_runtime::controller().managed()||!cst_profile_verified()||!level.Server||
       !level.game_configured||!IsGameTypeSingle()||!actor.Local()||!actor.g_Alive()||
       level.CurrentControlEntity()!=&actor||actor.IsTalking()||actor.IsTrading()||stash_busy())return;
    next_give=now+std::chrono::seconds(1);
    const auto incarnation=actor.cst_incarnation();
    auto& cursor=actor.cst_give_cursor;
    if(!incarnation||!cursor.valid())return;
    if(incarnation!=give_incarnation){
        give_incarnation=incarnation;give_receipt.clear();give_debit_attempt={};
    }
    const std::string identity=std::to_string(actor.ID())+" "+std::to_string(incarnation)+" ";
    const auto poll="NATIVEGIVEWORK "+identity+std::to_string(cursor.scope)+" "+
        std::to_string(cursor.slot)+" "+std::to_string(cursor.last);
    const auto& request=give_receipt.empty()?poll:give_receipt;
    char response[513]{};
    if(give_exchange(request.c_str(),response,sizeof(response))<=0)return;
    const std::string reply(response);
    if(!give_receipt.empty()&&reply=="ACK "+give_receipt&&cursor.pending&&cursor.observed){
        give_finished(cursor);return;
    }
    if(reply.rfind("ERR ",0)==0){give_receipt.clear();return;}
    csce_delivery::Work work;
    if(!csce_delivery::Work::decode(reply,work)||work.actor!=actor.ID()||work.incarnation!=incarnation||
       (cursor.scope&&(cursor.scope!=work.scope||cursor.slot!=work.slot))||
       work.serial<=cursor.last||(cursor.pending&&cursor.pending!=work.serial))return;
    cursor.scope=work.scope;cursor.slot=work.slot;
    const auto marker=csce_delivery::marker(work.scope,work.serial);
    const bool observed=cursor.observed||(work.debit?give_debit(level,actor,work):give_credit(level,actor,work,marker));
    if(observed){
        cursor.observed=true;
        if(work.recorded){give_finished(cursor);return;}
        give_receipt="NATIVEGIVERECEIPT "+identity+std::to_string(cursor.scope)+" "+
            std::to_string(cursor.slot)+" "+std::to_string(work.serial)+" "+std::to_string(cursor.object)+
            " "+(work.debit?work.entry.item.name:marker);
    }
}
