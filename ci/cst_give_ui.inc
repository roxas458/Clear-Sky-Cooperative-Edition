
// CST 0.77.0: the native inventory can negotiate an offer, never mutate an
// item or report successful delivery. Both peers must explicitly consent.
namespace {
constexpr u32 cst_give_offer_tag=0x43535401u,cst_give_inbox_tag=0x43535402u;
bool cst_give_submit_ui(const std::string& command,uint64_t& serial){
#ifdef _WIN32
    auto module=GetModuleHandleW(L"cst_bridge.dll");
    using Submit=int (*)(const char*,uint64_t*);
    auto submit=module?reinterpret_cast<Submit>(GetProcAddress(module,"cst_give_submit")):nullptr;
    return submit&&!command.empty()&&submit(command.c_str(),&serial)>0;
#else
    return false;
#endif
}
int cst_give_read_ui(uint64_t serial,char* output,unsigned capacity,unsigned& self){
#ifdef _WIN32
    auto module=GetModuleHandleW(L"cst_bridge.dll");
    using Read=int (*)(uint64_t,char*,unsigned,unsigned*);
    auto read=module?reinterpret_cast<Read>(GetProcAddress(module,"cst_give_read")):nullptr;
    return read?read(serial,output,capacity,&self):-1;
#else
    return -1;
#endif
}
bool cst_give_select_item(CInventoryItem* item,cst_give_client::Selection& selected,std::string& name){
    selected={};name.clear();
    auto* actor=Actor();
    if(!g_pGameLevel||!actor||!actor->g_Alive()||!Level().Server||!Level().game_configured||
       !IsGameTypeSingle()||!item||item->IsQuestItem()||
       item->object().H_Parent()!=actor||item->object().getDestroy()||
       actor->inventory().ActiveItem()==item||actor->inventory().ItemFromSlot(OUTFIT_SLOT)==item)return false;
    const auto& pos=actor->Position();
    const auto nearby=cst_native_player::recognition.nearby(
        reinterpret_cast<std::uintptr_t>(&Level()),{pos.x,pos.y,pos.z,0.f},3.f,
        [&](const cst_native_player::Presence& peer){
            const auto id=static_cast<u16>(peer.handle.id);
            auto* object=Level().Objects.net_Find(id);
            return object&&reinterpret_cast<std::uintptr_t>(object)==peer.handle.instance&&
                object!=actor&&!object->getDestroy()&&object->getVisible()&&
                !Level().Server->ID_to_entity(id)&&Level().Server->CstOwnsPeerId(id,peer.handle.ticket);
        });
    if(nearby.empty())return false;
    const auto& peer=nearby.front().presence;
    const auto section=item->object().cNameSect();const auto map=Level().name();
    const auto condition=item->GetCondition();
    if(!section.c_str()||!map.c_str()||!std::isfinite(condition)||condition<0.f||condition>1.f)return false;
    selected={peer.peer.connection,actor->ID(),item->object().ID(),peer.peer.binding,map.c_str(),
        {section.c_str(),cst_equipment::quantize(condition),item->CurrPlace(),item->CurrSlot()}};
    name=peer.name;return selected.valid();
}
}
void CUIActorMenu::CstGiveAdd(PIItem item,bool& show){
    m_cst_give_selection={};
    std::string name;
    if(!m_cst_give_serial&&cst_give_select_item(item,m_cst_give_selection,name)){
        const std::string label="CST: Offer to "+name;
        m_UIPropertiesBox->AddItem(label.c_str(),nullptr,cst_give_offer_tag);
        m_UIPropertiesBox->AddItem("CST: Item offers (F8)",nullptr,cst_give_inbox_tag);
        show=true;
    }
}
void CUIActorMenu::CstGiveOffer(PIItem item){
    cst_give_client::Selection current;std::string name;
    if(m_currMenuMode!=mmInventory||m_cst_give_serial||
       !cst_give_select_item(item,current,name)||!(current==m_cst_give_selection)||
       !cst_give_submit_ui(cst_give_client::select(current),m_cst_give_serial)){
        CallMessageBoxOK("CST: offer unavailable. Reopen item menu.");
    }
    m_cst_give_selection={};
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
    if(n<0){CallMessageBoxOK("CST: offer request expired.");return;}
    const std::string reply(output);
    cst_give_client::Row row;
    if(cst_give_client::state(reply,row)&&(row.from==self||row.to==self)){
        const std::string message="CST: "+row.section+" - "+row.phase+". No item moved.";
        CallMessageBoxOK(message.c_str());return;
    }
    std::vector<cst_give_client::Row> rows;
    if(!cst_give_client::inbox(reply,self,rows)){
        const std::string message=reply.rfind("ERR native_give_",0)==0?"CST: "+reply:"CST: offer response unavailable.";
        CallMessageBoxOK(message.c_str());return;
    }
    for(const auto& r:rows){
        if(r.to!=self||r.phase!="pending")continue;
        if(!m_message_box_yes_no){CallMessageBoxOK("CST: confirmation dialog unavailable.");return;}
        m_cst_give_decision=r;m_cst_give_incoming=true;
        const std::string prompt="CST: accept offer of "+r.section+" from player #"+std::to_string(r.from)+"? Item transfer not yet enabled.";
        CallMessageBoxYesNo(prompt.c_str());return;
    }
    for(const auto& r:rows){
        if(r.from!=self||(r.phase!="pending"&&r.phase!="approved"))continue;
        if(!m_message_box_yes_no){CallMessageBoxOK("CST: outgoing offer active.");return;}
        m_cst_give_decision=r;m_cst_give_incoming=false;
        const std::string prompt="CST: "+r.section+" ("+r.phase+"). Cancel offer?";
        CallMessageBoxYesNo(prompt.c_str());return;
    }
    CallMessageBoxOK("CST: no active item offers.");
}
bool CUIActorMenu::CstGiveDecision(bool yes){
    if(!m_cst_give_decision.from)return false;
    const auto r=m_cst_give_decision;const bool incoming=m_cst_give_incoming;
    m_cst_give_decision={};m_cst_give_incoming=false;
    if(m_currMenuMode!=mmInventory||(!incoming&&!yes))return true;
    const auto command=cst_give_client::decide(r,incoming?(yes?"accept":"decline"):"cancel");
    if(m_cst_give_serial||!cst_give_submit_ui(command,m_cst_give_serial))
        Msg("[CST item offer] decision not queued");
    return true;
}
void CUIActorMenu::CstGiveReset(){
    m_cst_give_selection={};m_cst_give_decision={};m_cst_give_serial=0;m_cst_give_incoming=false;
}
