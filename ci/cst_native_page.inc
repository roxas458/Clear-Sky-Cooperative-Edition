#ifdef _WIN32
void CUIMMShniaga::CstLabels(){
    if(m_cst_buttons.size()!=8)return;
    const char* modes[]={"Create campaign","Continue campaign","Join by IP"};
    auto row=[&](size_t i,const std::string& value){m_cst_buttons[i]->SetText(value.c_str());};
    row(0,std::string("Mode: ")+modes[m_cst_mode]);
    row(1,m_cst_mode==2?"Campaign: server": "Campaign: "+m_cst_campaign);
    row(2,m_cst_mode==1?"Player: campaign owner":"Player: "+m_cst_name);
    row(3,"IPv4: "+m_cst_ip);
    row(4,m_cst_mode==0?"Players: "+std::to_string(m_cst_slots):"Players: server");
    if(m_cst_edit>=1&&m_cst_edit<=3){
        std::string* value=m_cst_edit==1?&m_cst_campaign:m_cst_edit==2?&m_cst_name:&m_cst_ip;
        row(static_cast<size_t>(m_cst_edit),std::string("Edit: ")+*value+"_");
    }
    row(5,m_cst_status.empty()?"Check connection / campaign":m_cst_status);
    row(6,m_cst_check?"Checking...":"Start");
    row(7,"Back");
}
void CUIMMShniaga::CstShow(){
    if(g_pGameLevel||GEnv.isDedicatedServer||m_cst_buttons.empty())return;
    m_cst_edit=-1;m_cst_status.clear();
    m_page=epi_cst;
    m_view->Clear();
    for(auto* row:m_cst_buttons)m_view->AddWindow(row,false);
    CstLabels();m_selected=nullptr;m_selected_btn=-1;
    SelectBtn(0);
}
std::string CUIMMShniaga::CstArgs() const{
    auto token=[](const std::string& s){return !s.empty()&&s.size()<=48&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==std::string::npos;};
    if(!token(m_cst_ip)||!token(m_cst_campaign)||!token(m_cst_name))return {};
    return std::to_string(m_cst_mode)+" "+m_cst_ip+" "+m_cst_name+" "+m_cst_campaign+" "+std::to_string(m_cst_slots);
}
void CUIMMShniaga::CstClick(){
    if(m_cst_check)return;
    if(m_cst_edit>=0){m_cst_edit=-1;CstLabels();return;}
    const int row=m_selected_btn;
    if(row==7){ShowMain();return;}
    if(row==0){m_cst_mode=(m_cst_mode+1)%3;m_cst_name=m_cst_mode==2?"Guest":"Host";m_cst_status.clear();}
    else if((row==1&&m_cst_mode!=2)||(row==2&&m_cst_mode!=1)||row==3){
        m_cst_edit=row;m_cst_backup=row==1?m_cst_campaign:row==2?m_cst_name:m_cst_ip;
        m_cst_status="Type ASCII - Enter / Esc";
    }else if(row==4&&m_cst_mode==0){m_cst_slots=m_cst_slots%4+1;m_cst_status.clear();}
    else if(row==5||row==6){
        const auto args=CstArgs();
        if(args.empty()){m_cst_status="Invalid input";CstLabels();return;}
        m_cst_start=row==6;
        m_cst_check=cst_native_process("--native-check "+args);
        m_cst_status=m_cst_check?"Checking...":"Missing or failed CST helper";
    }
    CstLabels();
}
bool CUIMMShniaga::CstKey(int dik,EUIMessages action){
    if(m_page!=epi_cst||m_cst_edit<0)return false;
    if(action!=WINDOW_KEY_PRESSED)return true;
    auto& value=m_cst_edit==1?m_cst_campaign:m_cst_edit==2?m_cst_name:m_cst_ip;
    if(dik==SDL_SCANCODE_ESCAPE){value=m_cst_backup;m_cst_edit=-1;m_cst_status.clear();}
    else if(dik==SDL_SCANCODE_RETURN||dik==SDL_SCANCODE_KP_ENTER){m_cst_edit=-1;m_cst_status.clear();}
    else if(dik==SDL_SCANCODE_BACKSPACE){if(!value.empty())value.pop_back();}
    else if(dik==SDL_SCANCODE_DELETE)value.clear();
    else{
        const char c=cst_native_key(dik);
        const size_t limit=m_cst_edit==3?15:m_cst_edit==1?32:48;
        if(c&&value.size()<limit&&(m_cst_edit==3?(c=='.'||(c>='0'&&c<='9')):c!='.'))value+=c;
    }
    CstLabels();return true;
}
void CUIMMShniaga::CstPoll(){
    if(!m_cst_check||WaitForSingleObject(m_cst_check,0)!=WAIT_OBJECT_0)return;
    DWORD code=1;GetExitCodeProcess(m_cst_check,&code);CloseHandle(m_cst_check);m_cst_check=nullptr;
    m_cst_status=cst_native_error(code);
    if(!code&&m_cst_start&&m_page==epi_cst){
        const auto args=CstArgs();
        auto launch=args.empty()?nullptr:cst_native_process("--native-launch "+std::to_string(GetCurrentProcessId())+" "+args);
        if(launch){CloseHandle(launch);m_cst_status="Restarting in cooperative mode";CstLabels();Console->Execute("quit");return;}
        m_cst_status="Could not start cooperative mode";
    }
    m_cst_start=false;CstLabels();
}
#endif
