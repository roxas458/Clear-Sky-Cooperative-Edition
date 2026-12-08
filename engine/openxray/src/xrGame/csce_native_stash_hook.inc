// Included inside the Windows CST hook class, after inventory transport fields.
// Every native action requires a server ticket and an explicit player command.
// The native stash is deliberately separate from the historical virtual ledger.
enum class StashPhase { idle, put_request, take_request, removing, spawning, finishing };
StashPhase stash_phase=StashPhase::idle;
csce_stash::Id stash_ticket=0,stash_serial=0;
unsigned stash_object=0;
bool stash_ground=false,stash_success=false;
std::string stash_section,stash_marker,stash_map,stash_hud;
std::chrono::steady_clock::time_point stash_deadline{};
void stash_reset(){
    stash_phase=StashPhase::idle;stash_ticket=stash_serial=0;stash_object=0;
    stash_ground=stash_success=false;stash_section.clear();stash_marker.clear();
    stash_map.clear();stash_hud.clear();stash_deadline={};
}
bool stash_busy()const{return stash_phase!=StashPhase::idle;}
bool stash_context(CActor& actor)const{
    return inv_enabled&&inv_request&&inv_reply&&world_role&&world_role()&&
        IsGameTypeSingle()&&actor.g_Alive()&&Level().CurrentControlEntity()==&actor&&
        !actor.IsTalking()&&!actor.IsTrading();
}
bool stash_item_ok(CInventoryItem& item)const{
    auto& object=item.object();
    const auto section=object.cNameSect();
    auto* food=smart_cast<CEatableItem*>(&item);
    const float condition=item.GetCondition();
    return section.c_str()&&csce_stash::allowed(section.c_str())&&
        food&&food->GetMaxUses()==1&&food->GetRemainingUses()==1&&
        std::isfinite(condition)&&condition>=.999f&&condition<=1.f&&
        !item.IsQuestItem()&&item.Useful()&&object.Local()&&
        !object.getDestroy()&&!object.GetTmpPreDestroy()&&object.ID()!=u16(-1);
}
CInventoryItem* stash_find(CLevel& level,CActor& actor,unsigned wire_id,bool ground){
    if(!wire_id||wire_id>65535)return nullptr;
    auto* object=level.Objects.net_Find(u16(wire_id-1));
    auto* item=smart_cast<CInventoryItem*>(object);
    if(!item||!stash_item_ok(*item))return nullptr;
    if(ground){
        if(!world_role||world_role()!=2||object->H_Parent()||item->m_pInventory||
           object->Position().distance_to_sqr(actor.Position())>6.25f)return nullptr;
    }else{
        const auto& bag=actor.inventory().m_ruck;
        if(object->H_Parent()!=&actor||item->m_pInventory!=&actor.inventory()||
           std::find(bag.begin(),bag.end(),item)==bag.end())return nullptr;
    }
    return item;
}
void stash_command(const char* args){
    const std::string command=args?args:"";
    if(command.empty()||command=="help"){
        Msg("[CSCE stash] Experimental native shared stash (full single-use bread/bandage/medkit only).");
        Msg("[CSCE stash] list | pack | ground | put <local_id> | groundput <local_id> | take <serial>");
        Msg("[CSCE stash] Use backed-up test profiles. Loading, map change, disconnect or uncertain transfer freezes the session.");
        return;
    }
    if(!g_pGameLevel){Msg("[CSCE stash] Load a level first");return;}
    auto& level=Level();
    auto* actor=smart_cast<CActor*>(level.CurrentEntity());
    if(!actor||!stash_context(*actor)){Msg("[CSCE stash] Inventory mode and active player required");return;}
    if(stash_busy()){Msg("[CSCE stash] Previous native transfer pending");return;}
    if(command=="list"){
        if(!inv_request("NINVREAD"))Msg("[CSCE stash] Previous inventory request pending");
        return;
    }
    if(command=="pack"||command=="ground"){
        const bool ground=command=="ground";
        if(ground&&world_role()!=2){Msg("[CSCE stash] Only host may deposit native ground items");return;}
        unsigned shown=0;
        for(u32 i=0;i<level.Objects.o_count()&&shown<128;++i){
            auto* object=level.Objects.o_get_by_iterator(i);
            if(!object||object->ID()==u16(-1))continue;
            const unsigned id=unsigned(object->ID())+1;
            if(auto* item=stash_find(level,*actor,id,ground)){
                Msg("[CSCE stash] %u %s",id,item->object().cNameSect().c_str());++shown;
            }
        }
        Msg("[CSCE stash] Eligible items shown: %u",shown);return;
    }
    std::istringstream input(command);std::string op;
    csce_stash::Id id=0;
    if(!(input>>op)||!csce_stash::read_id(input,id)||!csce_stash::end(input)||
       (op!="put"&&op!="groundput"&&op!="take")){
        Msg("[CSCE stash] Invalid command; see cst_stash help");return;
    }
    const auto now=std::chrono::steady_clock::now();
    if(op=="take"){
        // No automatic spawning: only a specific selected serial.
        const std::string request="NINVTAKE "+std::to_string(id);
        if(!inv_request(request.c_str())){Msg("[CSCE stash] Inventory transport busy");return;}
        stash_phase=StashPhase::take_request;stash_serial=id;
    }else{
        const bool ground=op=="groundput";
        if(id>65535){Msg("[CSCE stash] Invalid local item id");return;}
        auto* item=stash_find(level,*actor,unsigned(id),ground);
        if(!item){Msg("[CSCE stash] Item not eligible or no longer nearby/in rucksack");return;}
        const std::string section=item->object().cNameSect().c_str();
        const std::string request="NINVPUT "+section;
        if(!inv_request(request.c_str())){Msg("[CSCE stash] Inventory transport busy");return;}
        stash_phase=StashPhase::put_request;stash_object=unsigned(id);
        stash_ground=ground;stash_section=section;
    }
    stash_map=level.name().c_str();stash_deadline=now+std::chrono::seconds(12);
    stash_hud=" | Native stash: pending";
}
void stash_finish(bool success){
    if(!stash_ticket||!inv_request)return;
    const auto request=std::string(success?"NINVACK ":"NINVFAIL ")+std::to_string(stash_ticket);
    if(inv_request(request.c_str())){
        stash_phase=StashPhase::finishing;stash_success=success;
        stash_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(6);
    }
}
bool stash_reply(CLevel& level,CActor& actor,const char* map,const std::string& response){
    if(response.rfind("NSTASH ",0)==0){
        std::istringstream input(response);std::string row;
        while(std::getline(input,row,'|'))Msg("[CSCE stash] %s",row.c_str());
        stash_hud=response.find(" FROZEN ")!=std::string::npos?" | Native stash: frozen":" | Native stash: ready";
        return true;
    }
    if(!stash_busy()){
        // Stale transaction replies must never authorize a native action.
        if(response.rfind("NINVTX ",0)==0||response.rfind("NINVOK ",0)==0){
            Msg("[CSCE stash] Stale ticket ignored; restart the test session after checking saves");return true;
        }
        return false;
    }
    if(response.rfind("ERR ",0)==0){
        Msg("[CSCE stash] %s",response.c_str());
        stash_reset();stash_hud=" | Native stash: check status";return true;
    }
    if(stash_phase==StashPhase::finishing){
        std::istringstream input(response);std::string tag;csce_stash::Id id=0;
        if(input>>tag&&tag=="NINVOK"&&csce_stash::read_id(input,id)&&
           id==stash_ticket&&csce_stash::end(input)&&stash_success)
            Msg("[CSCE stash] Native transfer committed");
        else Msg("[CSCE stash] Uncertain completion; do not retry automatically");
        stash_reset();return true;
    }
    if(stash_phase!=StashPhase::put_request&&stash_phase!=StashPhase::take_request)return true;
    std::istringstream input(response);std::string tag,op,section;csce_stash::Id id=0,serial=0;
    if(!(input>>tag)||tag!="NINVTX"||!csce_stash::read_id(input,id)||
       !(input>>op)||!csce_stash::read_id(input,serial)||!(input>>section)||
       !csce_stash::allowed(section)||!csce_stash::end(input)){
        Msg("[CSCE stash] Invalid ticket; no native action performed");stash_reset();return true;
    }
    stash_ticket=id;
    if(!stash_context(actor)||stash_map!=map||
       std::chrono::steady_clock::now()>stash_deadline){
        stash_finish(false);return true;
    }
    if(stash_phase==StashPhase::put_request){
        auto* item=stash_find(level,actor,stash_object,stash_ground);
        if(op!="put"||serial!=id||section!=stash_section||!item||
           section!=item->object().cNameSect().c_str()){
            stash_finish(false);return true;
        }
        // Use the ordinary engine destruction event; wait for removal from
        // the native object registry before the server may credit the stash.
        stash_phase=StashPhase::removing;
        stash_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(6);
        item->object().DestroyObject();
    }else{
        if(op!="take"||serial!=stash_serial){stash_finish(false);return true;}
        stash_section=section;stash_marker="cst_stash_"+std::to_string(stash_ticket);
        for(u32 i=0;i<level.Objects.o_count();++i){
            auto* o=level.Objects.o_get_by_iterator(i);
            if(o&&o->cName().c_str()&&stash_marker==o->cName().c_str()){
                stash_finish(false);return true;
            }
        }
        // The server already debited this exact serial; send one native
        // spawn request, not a local inventory count adjustment.
        stash_phase=StashPhase::spawning;
        stash_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(6);
        if(!cst_spawn_stash_item(level,section.c_str(),actor.Position(),
                actor.ai_location().level_vertex_id(),actor.ID(),stash_marker.c_str()))
            stash_finish(false);
    }
    return true;
}
void stash_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now){
    if(!stash_busy())return;
    if(stash_map!=map||!stash_context(actor)){
        // HIDE/reset invalidates the server ticket. Never replay a native action.
        stash_reset();return;
    }
    if(stash_phase==StashPhase::removing){
        if(!level.Objects.net_Find(u16(stash_object-1))){stash_finish(true);return;}
        if(now>=stash_deadline)stash_finish(false);
    }else if(stash_phase==StashPhase::spawning){
        unsigned matches=0;
        for(const auto* raw:actor.inventory().m_all){
            auto* item=const_cast<CInventoryItem*>(raw);
            if(!item)continue;
            auto& o=item->object();
            if(o.cName().c_str()&&stash_marker==o.cName().c_str()&&
                stash_section==o.cNameSect().c_str()&&o.H_Parent()==&actor&&stash_item_ok(*item))++matches;
        }
        if(matches==1){stash_finish(true);return;}
        if(matches>1||now>=stash_deadline)stash_finish(false);
    }else if(now>=stash_deadline){
        Msg("[CSCE stash] Timed out; no automatic retry. Check list and test-session saves.");
        stash_reset();stash_hud=" | Native stash: check status";
    }
}
