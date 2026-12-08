    // Native menu uses the existing bridge: it never starts a second connection.
    cst_native_ui::Panel native_panel;
    std::string native_notice;
    cst_native_ui::Context native_context(cst_party::Snapshot& roster){
        cst_native_ui::Context c;
        c.configured=!env("CST_IP").empty()&&!env("CST_NAME").empty();
        if(!c.configured||!world_role||!world_role()||!party_read)return c;
        char buf[cst_party::capacity]{};
        if(party_read(buf,sizeof(buf))<=0||!cst_party::parse(buf,roster))return c;
        c.connected=true;c.self=roster.self;c.host=roster.host;
        for(const auto& m:roster.members)if(m.id==roster.self)c.loaded=m.map!="-";
        return c;
    }
    bool native_key(int k){
        if(k<0||k>6)return false;
        cst_party::Snapshot roster;
        const auto c=native_context(roster);
        cst_native_ui::Action action;
        const auto key=static_cast<cst_native_ui::Key>(k);
        if(key==cst_native_ui::Key::Toggle||key==cst_native_ui::Key::Next||key==cst_native_ui::Key::Previous)
            native_notice.clear();
        if(!native_panel.key(key,c,action))return false;
        if(action==cst_native_ui::Action::Ready||action==cst_native_ui::Action::Unready){
            story_console(action==cst_native_ui::Action::Ready?"ready":"unready");
            native_notice="Readiness handler called; verify status in game.";
        }else if(action==cst_native_ui::Action::Fetch){
            campaign_command("fetch");
            native_notice="Fetch handler called; check transfer status.";
        }
        return true;
    }
    void native_close(){native_panel.close();native_notice.clear();}
    void native_draw(){
        if(Device.IsAnselActive||!pSettings||!pSettings->section_exist("hud_font_medium"))return;
        if(!font)font.reset(new CGameFont("hud_font_medium"));
        const float x=Device.dwWidth*.54f;
        const float width=Device.dwWidth*.43f;
        const float step=std::max(16.f,Device.dwHeight*.028f);
        float y=Device.dwHeight*(native_panel.open?.14f:.88f);
        const auto row=[&](std::string text,u32 color=0xffd5ddc0){
            if(y+step>Device.dwHeight*.98f)return;
            text=cst_native_ui::safe_text(std::move(text));
            while(text.size()>1&&font->SizeOf_(text.c_str())>width)text.pop_back();
            font->SetColor(color);font->Out(x,y,"%s",text.c_str());y+=step;
        };
        if(!native_panel.open){
            row("F9  |  Clear Sky Together",0xff9ee7ff);
            font->OnRender();return;
        }
        cst_party::Snapshot roster;
        const auto c=native_context(roster);
        native_panel.reconcile(c);
        using cst_native_ui::Page;
        row("CLEAR SKY TOGETHER 0.23.0",0xff9ee7ff);
        row(std::string("[ < ]  ")+cst_native_ui::page_name(native_panel.page)+"  [ > ]",0xffb7d99b);
        row("Left/Right: tabs   Esc/F9: close");
        switch(native_panel.page){
        case Page::Session:
            row(c.connected?(c.self==c.host?"Online | HOST":"Online | GUEST"):
                (c.configured?"Waiting for connection / loaded map":"Single player / CST not configured"));
            if(c.configured){
                row("Player: "+env("CST_NAME"));
                row("Server: "+env("CST_IP")+":"+env("CST_PORT"));
            }
            row("Host/Join: use CST_LAUNCHER.exe");
            row("Load a save to activate the bridge.");
            row("Reconnect is handled by the bridge.");
            break;
        case Page::Team:
            if(!c.connected){row("No current roster");break;}
            row("Players: "+std::to_string(roster.members.size())+"/4");
            for(const auto& m:roster.members){
                row(cst_party::display(m,roster.host)+(m.id==roster.self?" [YOU]":""));
                row("  "+m.map+(m.health<0?" | stats unavailable":
                    " | HP "+std::to_string(m.health)+"% | ST "+std::to_string(m.power)+"%"));
            }
            break;
        case Page::Campaign:
            row(c.connected?"Last gameplay campaign report:":"Campaign unavailable");
            if(c.connected)row(story_hud.empty()?"Waiting for journal":story_hud);
            row("R: Ready   U: Not ready");
            row("Server validates journal alignment.");
            if(!native_panel.usable(c))row("Load a map and connect first.");
            break;
        case Page::Checkpoint:{
            char cp[160]{};
            row(c.connected?"Transfer status:":"No connected session");
            if(c.connected&&checkpoint_status&&checkpoint_status(cp,sizeof(cp))>0)row(cp);
            else row("Unavailable");
            row("Host publishes an existing named save.");
            row("Enter: fetch the published checkpoint.");
            if(native_panel.confirm){
                row("Enter again to confirm; Esc cancels.",0xffffd18a);
                row("A new save is downloaded, not loaded.");
            }
            row("Use original Load Game after receipt.");
            if(!native_panel.usable(c))row("Load a map and connect first.");
            break;
        }
        case Page::Network:{
            char stats[512]{};
            row(c.connected?"Network metrics (this connection)":"Network unavailable");
            if(c.connected&&net_stats&&net_stats(stats,sizeof(stats))>0)
                for(const auto& token:cst_native_ui::tokens(stats))row(token);
            row("RPC time includes server work.");
            row("Bytes exclude VPN packet overhead.");
            break;
        }
        case Page::Display:
            row(std::string("Gameplay HUD: ")+cst_native_ui::hud_name(native_panel.hud));
            row("Enter: Compact / Full / Hidden");
            row("Applies to CST overlay only.");
            row("Original game HUD is unchanged.");
            break;
        default:break;
        }
        if(!native_notice.empty())row(native_notice,0xffffd18a);
        font->OnRender();
    }
