
// Inventory UI submits offers. Game-thread mutations and acknowledgements run in the level hook.
namespace {
constexpr u32 cst_give_offer_tag=0x43535410u,cst_give_inbox_tag=0x43535402u;
std::string cst_give_text(const char* english,const wchar_t* russian){
#ifdef _WIN32
    const auto language=StringTable().GetCurrentLanguage();
    if(language.c_str()&&(!xr_strcmp(language.c_str(),"rus")||!xr_strcmp(language.c_str(),"russian"))){
        const int length=WideCharToMultiByte(1251,0,russian,-1,nullptr,0,nullptr,nullptr);
        if(length>1){
            std::string result(static_cast<std::size_t>(length),'\0');
            if(WideCharToMultiByte(1251,0,russian,-1,&result[0],length,nullptr,nullptr)){
                result.pop_back();return result;
            }
        }
    }
#endif
    return english;
}
std::string cst_give_title(const std::string& section){
    if(csce_native_inventory::token(section)&&pSettings&&pSettings->section_exist(section.c_str())&&
       pSettings->line_exist(section.c_str(),"inv_name_short")){
        const auto key=pSettings->r_string(section.c_str(),"inv_name_short");
        if(key&&StringTable().has_translation(key))return StringTable().translate(key).c_str();
    }
    return section;
}
std::string cst_give_phase(const std::string& phase){
    if(phase=="offered"||phase=="pending")return cst_give_text("Awaiting reply",L"\u041e\u0436\u0438\u0434\u0430\u0435\u0442 \u043e\u0442\u0432\u0435\u0442\u0430");
    if(phase=="queued")return cst_give_text("Transfer in progress",L"\u0418\u0434\u0451\u0442 \u043f\u0435\u0440\u0435\u0434\u0430\u0447\u0430");
    if(phase=="delivered")return cst_give_text("Delivered",L"\u0414\u043e\u0441\u0442\u0430\u0432\u043b\u0435\u043d\u043e");
    if(phase=="approved")return cst_give_text("Legacy offer approved. No item moved.",L"\u041f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u0435 \u0441\u0442\u0430\u0440\u043e\u0433\u043e \u0444\u043e\u0440\u043c\u0430\u0442\u0430 \u043f\u0440\u0438\u043d\u044f\u0442\u043e \u0431\u0435\u0437 \u043f\u0435\u0440\u0435\u0434\u0430\u0447\u0438 \u043f\u0440\u0435\u0434\u043c\u0435\u0442\u0430.");
    if(phase=="declined")return cst_give_text("Declined",L"\u041e\u0442\u043a\u043b\u043e\u043d\u0435\u043d\u043e");
    if(phase=="cancelled")return cst_give_text("Cancelled",L"\u041e\u0442\u043c\u0435\u043d\u0435\u043d\u043e");
    if(phase=="expired")return cst_give_text("Offer expired",L"\u0421\u0440\u043e\u043a \u043f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u044f \u0438\u0441\u0442\u0451\u043a");
    return cst_give_text("Offer is no longer valid",L"\u041f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u0435 \u0443\u0442\u0440\u0430\u0442\u0438\u043b\u043e \u0441\u0438\u043b\u0443");
}
std::string cst_give_error(const std::string& reply){
    if(reply=="ERR native_give_clients_not_ready")return cst_give_text("Wait for both inventories to synchronize.",L"\u0414\u043e\u0436\u0434\u0438\u0442\u0435\u0441\u044c \u0441\u0438\u043d\u0445\u0440\u043e\u043d\u0438\u0437\u0430\u0446\u0438\u0438 \u043e\u0431\u043e\u0438\u0445 \u0438\u043d\u0432\u0435\u043d\u0442\u0430\u0440\u0435\u0439.");
    if(reply=="ERR native_give_inventory_full")return cst_give_text("Recipient inventory exceeds the transfer limit.",L"\u0412 \u0440\u044e\u043a\u0437\u0430\u043a\u0435 \u043f\u043e\u043b\u0443\u0447\u0430\u0442\u0435\u043b\u044f \u0441\u043b\u0438\u0448\u043a\u043e\u043c \u043c\u043d\u043e\u0433\u043e \u043f\u0440\u0435\u0434\u043c\u0435\u0442\u043e\u0432 \u0434\u043b\u044f \u043f\u0435\u0440\u0435\u0434\u0430\u0447\u0438.");
    if(reply=="ERR native_give_busy")return cst_give_text("A previous transfer is still in progress.",L"\u041f\u0440\u0435\u0434\u044b\u0434\u0443\u0449\u0430\u044f \u043f\u0435\u0440\u0435\u0434\u0430\u0447\u0430 \u0435\u0449\u0451 \u043d\u0435 \u0437\u0430\u0432\u0435\u0440\u0448\u0435\u043d\u0430.");
    if(reply=="ERR native_give_distance")return cst_give_text("Move closer to the recipient.",L"\u041f\u043e\u0434\u043e\u0439\u0434\u0438\u0442\u0435 \u0431\u043b\u0438\u0436\u0435 \u043a \u043f\u043e\u043b\u0443\u0447\u0430\u0442\u0435\u043b\u044e.");
    return cst_give_text("Item offer unavailable.",L"\u041f\u0435\u0440\u0435\u0434\u0430\u0447\u0430 \u043d\u0435\u0434\u043e\u0441\u0442\u0443\u043f\u043d\u0430.")+" ("+reply.substr(0,80)+")";
}
bool cst_give_submit_ui(const std::string& command,uint64_t& serial){
#ifdef _WIN32
    auto module=GetModuleHandleW(L"csce_bridge.dll");
    using Submit=int (*)(const char*,uint64_t*);
    auto submit=module?reinterpret_cast<Submit>(GetProcAddress(module,"cst_give_submit")):nullptr;
    return submit&&!command.empty()&&submit(command.c_str(),&serial)>0;
#else
    return false;
#endif
}
int cst_give_read_ui(uint64_t serial,char* output,unsigned capacity,unsigned& self){
#ifdef _WIN32
    auto module=GetModuleHandleW(L"csce_bridge.dll");
    using Read=int (*)(uint64_t,char*,unsigned,unsigned*);
    auto read=module?reinterpret_cast<Read>(GetProcAddress(module,"cst_give_read")):nullptr;
    return read?read(serial,output,capacity,&self):-1;
#else
    return -1;
#endif
}
// Copy identities and item observations while the menu is open. The order of
// nearby players may change before a click, even within the same frame.
struct CstGiveChoice {
    csce_give_client::Selection selection;
    std::string name;
};
std::vector<CstGiveChoice> cst_give_choices(CInventoryItem* item){
    if(!g_pGameLevel||!IsGameTypeSingle())return {};
    auto* actor=g_actor;
    if(!actor||!actor->g_Alive()||!Level().Server||!Level().game_configured||
       !item||item->IsQuestItem()||
       item->object().H_Parent()!=actor||item->object().getDestroy()||
       actor->inventory().ActiveItem()==item||actor->inventory().ItemFromSlot(OUTFIT_SLOT)==item)return {};
    csce_delivery::Item payload;
    if(!actor->cst_incarnation()||!actor->cst_give_cursor.valid()||
       !cst_give_item(Level(),*actor,*item,payload))return {};
    const auto& pos=actor->Position();
    const auto nearby=csce_native_player::recognition.nearby(
        reinterpret_cast<std::uintptr_t>(&Level()),{pos.x,pos.y,pos.z,0.f},3.f,
        [&](const csce_native_player::Presence& peer){
            const auto id=static_cast<u16>(peer.handle.id);
            auto* object=Level().Objects.net_Find(id);
            return object&&reinterpret_cast<std::uintptr_t>(object)==peer.handle.instance&&
                object!=actor&&!object->getDestroy()&&object->getVisible()&&
                !Level().Server->ID_to_entity(id)&&Level().Server->CstOwnsPeerId(id,peer.handle.ticket);
        });
    const auto section=item->object().cNameSect();const auto map=Level().name();
    const auto condition=item->GetCondition();
    if(!section.c_str()||!map.c_str()||!std::isfinite(condition)||condition<0.f||condition>1.f)return {};
    std::vector<CstGiveChoice> choices;
    for(const auto& match:nearby){
        const auto& peer=match.presence;
        csce_give_client::Selection selected{peer.peer.connection,actor->ID(),item->object().ID(),peer.peer.binding,map.c_str(),
            {section.c_str(),csce_equipment::quantize(condition),item->CurrPlace(),item->CurrSlot()},payload,actor->cst_incarnation()};
        if(selected.valid())choices.push_back({std::move(selected),peer.name});
    }
    return choices;
}
}
void CUIActorMenu::CstGiveAdd(PIItem item,bool& show){
    m_cst_give_choices.clear();
    if(m_cst_give_serial)return;
    for(const auto& choice:cst_give_choices(item)){
        const auto tag=cst_give_offer_tag+static_cast<u32>(m_cst_give_choices.size());
        const std::string label=cst_give_text("Give to ",L"\u041f\u0435\u0440\u0435\u0434\u0430\u0442\u044c \u0438\u0433\u0440\u043e\u043a\u0443 ")+choice.name+" (#"+std::to_string(choice.selection.target)+")";
        m_UIPropertiesBox->AddItem(label.c_str(),nullptr,tag);
        m_cst_give_choices.push_back(choice.selection);
    }
    if(!m_cst_give_choices.empty()){
        m_UIPropertiesBox->AddItem(cst_give_text("CST: Item offers (F8)",L"\u041f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u044f (F8)").c_str(),nullptr,cst_give_inbox_tag);
        show=true;
    }
}
void CUIActorMenu::CstGiveOffer(PIItem item,unsigned index){
    const auto displayed=std::move(m_cst_give_choices);
    m_cst_give_choices.clear();
    if(m_currMenuMode==mmInventory&&!m_cst_give_serial&&index<displayed.size()){
        for(const auto& choice:cst_give_choices(item)){
            if(choice.selection==displayed[index]&&
               cst_give_submit_ui(csce_give_client::select(choice.selection,true),m_cst_give_serial))return;
        }
    }
    CallMessageBoxOK(cst_give_text("CST: offer unavailable. Reopen item menu.",L"\u041f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u0435 \u043d\u0435\u0434\u043e\u0441\u0442\u0443\u043f\u043d\u043e. \u041e\u0442\u043a\u0440\u043e\u0439\u0442\u0435 \u043c\u0435\u043d\u044e \u043f\u0440\u0435\u0434\u043c\u0435\u0442\u0430 \u0441\u043d\u043e\u0432\u0430.").c_str());
}
bool CUIActorMenu::CstGiveInbox(){
    if(m_currMenuMode!=mmInventory||m_cst_give_serial||m_cst_give_decision.from)return false;
    return cst_give_submit_ui("NATIVEGIVEINBOX",m_cst_give_serial);
}
void CUIActorMenu::CstGivePoll(){
    if(m_currMenuMode!=mmInventory||!m_cst_give_serial)return;
    char output[4097]{};unsigned self=0;
    const int n=cst_give_read_ui(m_cst_give_serial,output,sizeof(output),self);
    if(!n)return;
    m_cst_give_serial=0;
    if(n<0){CallMessageBoxOK(cst_give_text("CST: offer request expired.",L"\u0421\u0440\u043e\u043a \u0437\u0430\u043f\u0440\u043e\u0441\u0430 \u0438\u0441\u0442\u0451\u043a.").c_str());return;}
    const std::string reply(output);
    csce_give_client::Row row;
    if(csce_give_client::state(reply,row)&&(row.from==self||row.to==self)){
        const std::string message=cst_give_title(row.section)+" - "+cst_give_phase(row.phase);
        CallMessageBoxOK(message.c_str());return;
    }
    std::vector<csce_give_client::Row> rows;
    if(!csce_give_client::inbox(reply,self,rows)){
        const std::string message=cst_give_error(reply);
        CallMessageBoxOK(message.c_str());return;
    }
    for(const auto& r:rows){
        if(r.to!=self||(r.phase!="pending"&&r.phase!="offered"))continue;
        if(!m_message_box_yes_no){CallMessageBoxOK(cst_give_text("CST: confirmation dialog unavailable.",L"\u041e\u043a\u043d\u043e \u043f\u043e\u0434\u0442\u0432\u0435\u0440\u0436\u0434\u0435\u043d\u0438\u044f \u043d\u0435\u0434\u043e\u0441\u0442\u0443\u043f\u043d\u043e.").c_str());return;}
        m_cst_give_decision=r;m_cst_give_incoming=true;
        const std::string prompt=cst_give_text("Accept ",L"\u041f\u0440\u0438\u043d\u044f\u0442\u044c ")+cst_give_title(r.section)+
            cst_give_text(" from player #",L" \u043e\u0442 \u0438\u0433\u0440\u043e\u043a\u0430 \u2116")+std::to_string(r.from)+"? "+
            (r.phase=="offered"?cst_give_text("The item will be transferred.",L"\u041f\u0440\u0435\u0434\u043c\u0435\u0442 \u043f\u0435\u0440\u0435\u0439\u0434\u0451\u0442 \u0432 \u0432\u0430\u0448 \u0438\u043d\u0432\u0435\u043d\u0442\u0430\u0440\u044c."):
                cst_give_text("Legacy offer only. No item moved.",L"\u0421\u0442\u0430\u0440\u044b\u0439 \u0444\u043e\u0440\u043c\u0430\u0442 \u043f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u044f \u0431\u0435\u0437 \u043f\u0435\u0440\u0435\u0434\u0430\u0447\u0438 \u043f\u0440\u0435\u0434\u043c\u0435\u0442\u0430."));
        CallMessageBoxYesNo(prompt.c_str());return;
    }
    for(const auto& r:rows){
        if(r.from!=self||(r.phase!="pending"&&r.phase!="offered"&&r.phase!="approved"))continue;
        if(!m_message_box_yes_no){CallMessageBoxOK(cst_give_text("CST: outgoing offer active.",L"\u041f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u0435 \u043e\u0436\u0438\u0434\u0430\u0435\u0442 \u043e\u0442\u0432\u0435\u0442\u0430.").c_str());return;}
        m_cst_give_decision=r;m_cst_give_incoming=false;
        const std::string prompt=cst_give_title(r.section)+". "+cst_give_text("Cancel offer?",L"\u041e\u0442\u043c\u0435\u043d\u0438\u0442\u044c \u043f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u0435?");
        CallMessageBoxYesNo(prompt.c_str());return;
    }
    for(const auto& r:rows){
        if(r.phase=="delivered"||r.phase=="queued"){
            const auto message=cst_give_title(r.section)+" - "+cst_give_phase(r.phase);
            CallMessageBoxOK(message.c_str());return;
        }
    }
    CallMessageBoxOK(cst_give_text("CST: no active item offers.",L"\u0410\u043a\u0442\u0438\u0432\u043d\u044b\u0445 \u043f\u0440\u0435\u0434\u043b\u043e\u0436\u0435\u043d\u0438\u0439 \u043d\u0435\u0442.").c_str());
}
bool CUIActorMenu::CstGiveDecision(bool yes){
    if(!m_cst_give_decision.from)return false;
    const auto r=m_cst_give_decision;const bool incoming=m_cst_give_incoming;
    m_cst_give_decision={};m_cst_give_incoming=false;
    if(m_currMenuMode!=mmInventory||(!incoming&&!yes))return true;
    const auto command=csce_give_client::decide(r,incoming?(yes?"accept":"decline"):"cancel");
    if(m_cst_give_serial||!cst_give_submit_ui(command,m_cst_give_serial))
        Msg("[CSCE item offer] decision not queued");
    return true;
}
void CUIActorMenu::CstGiveReset(){
    m_cst_give_choices.clear();m_cst_give_decision={};m_cst_give_serial=0;m_cst_give_incoming=false;
}
