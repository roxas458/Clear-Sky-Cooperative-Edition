// Dedicated native game UI: reuse OpenXRay windows and fonts, not a desktop HWND.
// A single original CST texture supplies all tinted rectangles. No replacement
// of original game XML, textures or menu resources.
#ifdef _WIN32
static u32 cst_panel_color(unsigned rgb,unsigned alpha=255){
    return color_rgba((rgb>>16)&255,(rgb>>8)&255,rgb&255,alpha);
}
static void cst_panel_rect(CUIWindow* item,const cst_native::PanelRect& rect){
    item->SetWndPos(Fvector2().set(rect.x,rect.y));
    item->SetWndSize(Fvector2().set(rect.w,rect.h));
}
static CUIStatic* cst_panel_item(CUIWindow* parent,CGameFont* font,bool fill,unsigned rgb){
    auto* item=xr_new<CUIStatic>("CST panel");
    item->SetAutoDelete(true);
    item->SetFont(font);
    item->SetTextComplexMode(false);
    item->SetEllipsis(true);
    item->SetTextAlignment(CGameFont::alLeft);
    item->SetVTextAlignment(valCenter);
    item->SetTextOffset(10.f,0.f);
    item->SetTextColor(cst_panel_color(0xd9ddce));
    item->TextureOff();
    if(fill){
        item->CreateShader("cst\\menu_fill");
        item->SetStretchTexture(true);
        item->SetTextureColor(cst_panel_color(rgb));
        item->TextureOn();
    }
    parent->AttachChild(item);item->Show(true);item->Enable(false);
    return item;
}
bool CUIMMShniaga::CstPanelOpen(){
    if(m_cst_panel)return true;
    if(m_cst_buttons.size()!=8||!GetParent()||!FS.exist("$game_textures$","cst\\menu_fill.dds"))return false;
    Frect parent;GetParent()->GetAbsoluteRect(parent);
    const float left=(std::max)(0.f,parent.x1),top=(std::max)(0.f,parent.y1);
    const float right=(std::min)(float(UI_BASE_WIDTH),parent.x2),bottom=(std::min)(float(UI_BASE_HEIGHT),parent.y2);
    m_cst_panel_available.set(right-left,bottom-top);
    cst_native::PanelLayout layout;
    if(!cst_native::panel_layout(m_cst_panel_available.x,m_cst_panel_available.y,8,layout))return false;
    auto* font=m_cst_buttons.front()->GetFont();if(!font)return false;
    m_cst_old_pos=GetWndPos();m_cst_old_size=GetWndSize();m_cst_old_alignment=GetAlignment();
    m_cst_old_row_size=m_cst_buttons.front()->GetWndSize();
    m_cst_old_row_color=m_cst_buttons.front()->GetTextColor();
    m_cst_old_view_shown=m_view->IsShown();m_cst_old_view_enabled=m_view->IsEnabled();
    m_cst_old_shniaga_shown=m_shniaga->IsShown();m_cst_old_shniaga_enabled=m_shniaga->IsEnabled();
    m_cst_old_mag=m_magnifier->GetWndPos();
    m_view->Clear();m_view->Show(false);m_shniaga->Show(false);
    m_sound->whell_Stop();m_flags.set(fl_MovingStoped,TRUE);
    m_magnifier->SetWndPos(Fvector2().set(float(UI_BASE_WIDTH)+100.f,m_cst_old_mag.y));
    SetAlignment(waNone);
    SetWndPos(Fvector2().set(left-parent.x1+layout.outer.x,top-parent.y1+layout.outer.y));
    SetWndSize(Fvector2().set(layout.outer.w,layout.outer.h));
    m_cst_panel=xr_new<CUIWindow>("CST native cooperative panel");
    m_cst_panel->SetAutoDelete(false);AttachChild(m_cst_panel);m_cst_panel->Show(true);
    cst_panel_rect(m_cst_panel,{0,0,layout.outer.w,layout.outer.h});
    m_cst_backdrop=cst_panel_item(m_cst_panel,font,true,0x151a17);
    m_cst_header_bg=cst_panel_item(m_cst_panel,font,true,0x2a352b);
    m_cst_detail_bg=cst_panel_item(m_cst_panel,font,true,0x222922);
    m_cst_title=cst_panel_item(m_cst_panel,font,false,0);
    m_cst_subtitle=cst_panel_item(m_cst_panel,font,false,0);
    m_cst_footer=cst_panel_item(m_cst_panel,font,false,0);
    for(auto& card:m_cst_cards)card=cst_panel_item(m_cst_panel,font,true,0x303a30);
    for(auto& detail:m_cst_details)detail=cst_panel_item(m_cst_panel,font,false,0);
    for(auto* item:m_cst_buttons){
        item->SetAutoDelete(false);item->SetTextAlignment(CGameFont::alLeft);
        item->SetTextOffset(12.f,0.f);item->SetEllipsis(true);
        m_cst_panel->AttachChild(item);item->Show(false);
    }
    // Prioritize the active cooperative page over unrelated menu widgets.
    // Do not steal an existing modal editor's keyboard capture.
    if(auto* parent=GetParent();parent&&!parent->GetKeyboardCapturer())
        parent->SetKeyboardCapture(this,true);
    return true;
}
void CUIMMShniaga::CstPanelClose(){
    if(!m_cst_panel)return;
    if(auto* parent=GetParent();parent&&parent->GetKeyboardCapturer()==this)
        parent->SetKeyboardCapture(this,false);
    for(auto* item:m_cst_buttons){
        if(item->GetParent()==m_cst_panel)m_cst_panel->DetachChild(item);
        item->SetTextAlignment(CGameFont::alCenter);item->SetTextOffset(0,0);
        item->SetWndSize(m_cst_old_row_size);item->SetTextColor(m_cst_old_row_color);item->SetEllipsis(false);item->Show(true);
    }
    DetachChild(m_cst_panel);xr_delete(m_cst_panel);
    SetAlignment(m_cst_old_alignment);SetWndPos(m_cst_old_pos);SetWndSize(m_cst_old_size);
    m_view->SetVisible(m_cst_old_view_shown);m_view->Enable(m_cst_old_view_enabled);
    m_shniaga->SetVisible(m_cst_old_shniaga_shown);m_shniaga->Enable(m_cst_old_shniaga_enabled);
    m_magnifier->SetWndPos(m_cst_old_mag);
}
// Only called for an explicit committed profile transition, on the UI
// thread. Keep the normal engine shutdown; never terminate the process.
void CUIMMShniaga::CstPrepareShutdown(){
    if(m_cst_shutdown_requested)return;
    m_cst_shutdown_requested=true;
    cst_shutdown::write("CST menu quiesce begin");
    CstRoomStop();CstStopProbe();
    CstPanelClose();
    m_cst_edit=-1;m_cst_start=false;m_cst_abandoned=true;
    m_view->Clear();
    m_selected=nullptr;m_selected_btn=-1;m_page=epi_none;
    Show(false);Enable(false);
    cst_shutdown::write("CST menu quiesce complete");
}
void CUIMMShniaga::CstPanelLayout(){
    if(!m_cst_panel)return;
    cst_native::PanelLayout l;
    if(!cst_native::panel_layout(m_cst_panel_available.x,m_cst_panel_available.y,m_cst_rows.size(),l))return;
    cst_panel_rect(m_cst_backdrop,{0,0,l.outer.w,l.outer.h});
    cst_panel_rect(m_cst_header_bg,l.header);
    cst_panel_rect(m_cst_title,{l.header.x+4,l.header.y+4,l.header.w-8,28});
    cst_panel_rect(m_cst_subtitle,{l.header.x+4,l.header.y+32,l.header.w-8,27});
    cst_panel_rect(m_cst_detail_bg,l.right);
    cst_panel_rect(m_cst_footer,l.footer);
    for(std::size_t i=0;i<8;++i){
        const bool active=i<l.rows.size();
        m_cst_cards[i]->SetVisible(active);m_cst_buttons[i]->Show(active);
        if(active){cst_panel_rect(m_cst_cards[i],l.rows[i]);cst_panel_rect(m_cst_buttons[i],l.rows[i]);}
    }
    for(std::size_t i=0;i<6;++i)
        cst_panel_rect(m_cst_details[i],{l.right.x+6,l.right.y+8+float(i)*36,l.right.w-12,32});
}
void CUIMMShniaga::CstPanelRefresh(){
    if(!m_cst_panel||m_page!=epi_cst)return;
    m_cst_title->SetText(cst_native::page_title(m_cst_page));
    m_cst_title->SetTextColor(cst_panel_color(0xe4e9d7));
    m_cst_subtitle->SetText("CLEAR SKY TOGETHER  /  EXPERIMENTAL");
    m_cst_subtitle->SetTextColor(cst_panel_color(0xb7c3a9));
    m_cst_footer->SetText(m_cst_edit>=0?"TYPE / CTRL+V   |   ENTER OR TAB: CONFIRM   |   ESC: CANCEL":"CLICK TO EDIT   /   UP-DOWN: SELECT   /   ENTER: ACCEPT");
    m_cst_footer->SetTextColor(cst_panel_color(0xb7c3a9));
    for(std::size_t i=0;i<m_cst_rows.size()&&i<8;++i){
        const auto style=cst_native::row_style(m_cst_rows[i].action);
        unsigned bg=0x303a30,fg=0xd9ddce;
        if(style==cst_native::RowStyle::Primary){bg=0x43523b;fg=0xe6efd8;}
        if(style==cst_native::RowStyle::Muted){bg=0x252d27;fg=0xb2b9ae;}
        if(style==cst_native::RowStyle::Warning){bg=0x584232;fg=0xf0d6b8;}
        if(static_cast<int>(i)==m_selected_btn){bg=0x697b4f;fg=0xffffff;}
        if(static_cast<int>(i)==m_cst_edit){bg=0x566044;fg=0xffffff;}
        m_cst_cards[i]->SetTextureColor(cst_panel_color(bg));
        m_cst_buttons[i]->SetTextColor(cst_panel_color(fg));
    }
    std::vector<std::string> details;
    switch(m_cst_page){
    case CstPageId::Home:details={"COOPERATIVE CAMPAIGN","Create a private server","or join a saved address.","Original campaign preserved.","Up to four players.","Experimental world sync."};break;
    case CstPageId::Create:details={"NEW CAMPAIGN","Campaign: "+m_cst_campaign,"Host: "+m_cst_name,"Address: "+m_cst_ip,"Slots: "+std::to_string(m_cst_slots),"Use a new ID; old saves are kept."};break;
    case CstPageId::Continue:details={"SAVED CAMPAIGN","Campaign: "+m_cst_campaign,"Address: "+m_cst_ip,"Select a saved campaign.","Shared checkpoint loads if available.","The original saves stay separate."};break;
    case CstPageId::Join:details={"DIRECT CONNECTION","Address: "+m_cst_ip,"Player: "+m_cst_guest_name,"NPC/world sync: automatic","Native replication enabled on join.","Join an idle or active campaign."};break;
    case CstPageId::Campaigns:details={"CAMPAIGN LIBRARY","Local named campaigns","Select a campaign to continue.","No save is loaded automatically."};break;
    case CstPageId::Servers:case CstPageId::ServerDetails:{
        std::string ip=m_cst_detail;
        if(m_cst_page==CstPageId::Servers&&m_selected_btn>=0&&static_cast<std::size_t>(m_selected_btn)<m_cst_rows.size()){
            const auto row=m_cst_rows[m_selected_btn];
            if(row.action==CstAction::Entry&&row.index<m_cst_entries.size())ip=m_cst_entries[row.index];
        }
        details={"SERVER INFORMATION"};
        if(const auto* v=CstServer(ip)){
            details.push_back("Address: "+v->ip);
            details.push_back("Campaign: "+(v->campaign.empty()?"-":v->campaign));
            details.push_back("Map: "+(v->map.empty()?"-":v->map));
            details.push_back(v->slots?"Players: "+std::to_string(v->players)+"/"+std::to_string(v->slots)+"   Ping: "+std::to_string(v->ms)+" ms":"No gameplay data");
            details.push_back(cst_native::server_state(v->code));
        }else{details.push_back(ip.empty()?"Select a saved server.":"Address: "+ip);details.push_back(m_cst_probe?"Checking server...":"Refresh for current status.");details.push_back("Trusted addresses only.");}
        break;}
    case CstPageId::PreLobby:{
        const auto& v=m_cst_room_view;
        unsigned ready=0;for(const auto& m:v.members)if(m.ready)++ready;
        details={"TEAM STATUS","Players: "+std::to_string(v.members.size())+"/"+std::to_string(v.slots),
            "Ready: "+std::to_string(ready)+"/"+std::to_string(v.members.size()),
            v.released?"Session released":"Waiting for team",
            v.self&&v.self==v.host?"You are the host":"Guest session",
            cst_lobby_message(m_cst_room_message)};
        break;}
    case CstPageId::JoinSettings:details={"WORLD SYNCHRONIZATION","NPC/world sync is automatic.","Replication is experimental.","Use disposable profiles.","No manual activation required."};break;
    case CstPageId::StopLocal:details={"STOP LOCAL SERVER","Only this installation.","All players must leave.","No force termination.","Saved campaign stays on disk."};break;
    case CstPageId::Session:details={"ISOLATED GAME PROFILE",cst_runtime::controller().status(),::cst_boot_status(),"Save and leave the level first.","Server stops after all players leave."};break;
    case CstPageId::Deactivate:details={"DISCONNECT NETWORK","No level may be loaded.","Network cannot auto-reconnect.","Current save profile is retained.","Return to menu to change profile."};break;
    case CstPageId::ReturnSolo:details={"CONFIRM RETURN","The engine will restart.","Original profile restored.","No automatic save or server stop."};break;
    }
    if(!m_cst_status.empty()){
        if(details.size()>=6)details[5]=cst_lobby_message(m_cst_status);
        else details.push_back(cst_lobby_message(m_cst_status));
    }
    for(std::size_t i=0;i<6;++i){
        m_cst_details[i]->SetText(i<details.size()?details[i].c_str():"");
        m_cst_details[i]->SetTextColor(cst_panel_color(i==0?0xd4e3ba:0xc2cbbd));
    }
}
bool CUIMMShniaga::CstPanelMouse(EUIMessages action){
    if(m_page!=epi_cst||!m_cst_panel)return false;
    if(action==WINDOW_LBUTTON_DOWN){
        const auto cursor=UI().GetUICursor().GetCursorPosition();
        for(std::size_t i=0;i<m_cst_rows.size()&&i<8;++i){
            Frect r;m_cst_buttons[i]->GetAbsoluteRect(r);
            if(r.in(cursor.x,cursor.y)){
                SelectBtn(static_cast<int>(i));CstClick();break;
            }
        }
    }
    return true;
}
#endif
