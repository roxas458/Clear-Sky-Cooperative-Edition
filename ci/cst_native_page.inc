#ifdef _WIN32
using CstPageId=cst_native::Page;
using CstAction=cst_native::Action;

static HANDLE cst_return_event(){
    wchar_t name[128]={};
    const DWORD size=GetEnvironmentVariableW(L"CST_NATIVE_RETURN_EVENT",name,128);
    if(!size||size>=128)return nullptr;
    const std::wstring value(name,size);
    if(value.rfind(L"Local\\CST.Return.",0)!=0)return nullptr;
    return OpenEventW(EVENT_MODIFY_STATE,FALSE,value.c_str());
}
static bool cst_supervised_session(){
    HANDLE event=cst_return_event();
    if(!event)return false;
    CloseHandle(event);return true;
}

std::string& CUIMMShniaga::CstField(){
    if(m_cst_field==CstAction::Campaign)return m_cst_campaign;
    if(m_cst_field==CstAction::Address)return m_cst_ip;
    return m_cst_page==CstPageId::Join?m_cst_guest_name:m_cst_name;
}
// Keep wire errors unchanged, but give players actionable text in the menu.
static std::string cst_lobby_message(const std::string& message){
    if(message=="ERR another_server_running")return "Another local server is running";
    if(message=="ERR pre_requires_idle_named_campaign")return "Compatible named campaign required";
    if(message=="ERR live_unavailable")return "Active campaign needs a host, checkpoint and free seat";
    if(message=="ERR live_busy")return "Another player is joining - retry";
    if(message=="ERR live_changed")return "Host or checkpoint changed - retry";
    if(message=="ERR campaign_exists")return "Use Continue campaign";
    if(message=="ERR campaign_missing")return "Campaign not found";
    if(message=="ERR pre_full")return "Lobby is full";
    if(message=="ERR pre_name")return "Player name is already in use";
    if(message=="ERR pre_not_ready")return "Wait for all players to be ready";
    if(message=="ERR pre_revision")return "Lobby changed - try again";
    if(message=="ERR pre_member")return "Connection expired - retry";
    if(message=="ERR server_start")return "Server failed - check service logs";
    if(message=="ERR profile_preparation")return "Profile unavailable - check logs and retry";
    if(message=="ERR campaign_plan_changed")return "Campaign checkpoint changed - reopen lobby";
    if(message=="ERR checkpoint_transfer")return "Checkpoint transfer failed - reopen lobby";
    if(message=="ERR first_start_wait")return "First save wait ended - reopen lobby";
    if(message=="ERR missing_game_files")return "Missing game files";
    return message;
}
// Match the original localized button, rather than OS language.
// Wide literals are encoded into the same byte convention as the game UI.
static std::string cst_menu_encode(const wchar_t* value,UINT cp){
    if(!cp)return {};
    const int n=WideCharToMultiByte(cp,0,value,-1,nullptr,0,nullptr,nullptr);
    if(n<=1)return {};
    std::string result(static_cast<std::size_t>(n),'\0');
    if(!WideCharToMultiByte(cp,0,value,-1,&result[0],n,nullptr,nullptr))return {};
    result.pop_back();return result;
}
static UINT cst_menu_language(const xr_vector<CUIStatic*>& buttons){
    for(const auto* button:buttons){
        if(!button||!button->GetText())continue;
        const std::string text=button->GetText();
        for(const UINT cp:{UINT(CP_UTF8),UINT(1251)}){
            if(text==cst_menu_encode(L"\u041d\u043e\u0432\u0430\u044f \u0438\u0433\u0440\u0430",cp)||
               text==cst_menu_encode(L"\u041d\u041e\u0412\u0410\u042f \u0418\u0413\u0420\u0410",cp))return cp;
        }
    }
    return 0;
}
static std::string cst_menu_label(std::string label,UINT cp,CstAction action){
    if(!cp)return label;
    struct Translation {const char* en;const wchar_t* ru;};
    static const Translation exact[]={
        {"Create server",L"\u041d\u043e\u0432\u0430\u044f \u0438\u0433\u0440\u0430"},
        {"Continue campaign",L"\u041f\u0440\u043e\u0434\u043e\u043b\u0436\u0438\u0442\u044c \u0438\u0433\u0440\u0443"},
        {"Join by IP",L"\u041f\u043e\u0434\u043a\u043b\u044e\u0447\u0438\u0442\u044c\u0441\u044f \u043f\u043e IP"},
        {"Choose saved campaign",L"\u0412\u044b\u0431\u0440\u0430\u0442\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0435"},
        {"Find servers",L"\u0421\u043f\u0438\u0441\u043e\u043a \u0441\u0435\u0440\u0432\u0435\u0440\u043e\u0432"},
        {"Server browser",L"\u0421\u043f\u0438\u0441\u043e\u043a \u0441\u0435\u0440\u0432\u0435\u0440\u043e\u0432"},
        {"Advanced settings",L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438"},
        {"Stop local server",L"\u041e\u0441\u0442\u0430\u043d\u043e\u0432\u0438\u0442\u044c \u0441\u0435\u0440\u0432\u0435\u0440"},
        {"Pause network activation",L"\u041f\u0440\u0438\u043e\u0441\u0442\u0430\u043d\u043e\u0432\u0438\u0442\u044c \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435"},
        {"Resume network activation",L"\u0412\u043e\u0437\u043e\u0431\u043d\u043e\u0432\u0438\u0442\u044c \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435"},
        {"Disconnect network",L"\u041e\u0442\u043a\u043b\u044e\u0447\u0438\u0442\u044c\u0441\u044f"},
        {"Confirm disconnect",L"\u041f\u043e\u0434\u0442\u0432\u0435\u0440\u0434\u0438\u0442\u044c \u043e\u0442\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435"},
        {"Leave cooperative session",L"\u0412\u044b\u0439\u0442\u0438 \u0438\u0437 \u043a\u043e\u043e\u043f\u0435\u0440\u0430\u0442\u0438\u0432\u0430"},
        {"Confirm return to main menu",L"\u0412\u0435\u0440\u043d\u0443\u0442\u044c\u0441\u044f \u0432 \u0433\u043b\u0430\u0432\u043d\u043e\u0435 \u043c\u0435\u043d\u044e"},
        {"Checking local server...",L"\u041f\u0440\u043e\u0432\u0435\u0440\u043a\u0430 \u0441\u0435\u0440\u0432\u0435\u0440\u0430..."},
        {"Confirm stop (idle only)",L"\u041f\u043e\u0434\u0442\u0432\u0435\u0440\u0434\u0438\u0442\u044c \u043e\u0441\u0442\u0430\u043d\u043e\u0432\u043a\u0443"},
        {"Local server (saved)",L"\u041b\u043e\u043a\u0430\u043b\u044c\u043d\u044b\u0439 \u0441\u0435\u0440\u0432\u0435\u0440"},
        {"Remove saved IP",L"\u0423\u0434\u0430\u043b\u0438\u0442\u044c \u0430\u0434\u0440\u0435\u0441"},
        {"Save this IP",L"\u0421\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c \u0430\u0434\u0440\u0435\u0441"},
        {"Check connection",L"\u041f\u0440\u043e\u0432\u0435\u0440\u0438\u0442\u044c \u0441\u043e\u0435\u0434\u0438\u043d\u0435\u043d\u0438\u0435"},
        {"Check campaign",L"\u041f\u0440\u043e\u0432\u0435\u0440\u0438\u0442\u044c \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u044e"},
        {"World synchronization: automatic",L"\u0421\u0438\u043d\u0445\u0440\u043e\u043d\u0438\u0437\u0430\u0446\u0438\u044f \u043c\u0438\u0440\u0430: \u0430\u0432\u0442\u043e"},
        {"Connecting...",L"\u041f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435..."},
        {"Join lobby",L"\u0412\u043e\u0439\u0442\u0438 \u0432 \u043a\u043e\u043c\u043d\u0430\u0442\u0443"},
        {"Open lobby",L"\u0421\u043e\u0437\u0434\u0430\u0442\u044c \u043a\u043e\u043c\u043d\u0430\u0442\u0443"},
        {"Empty slot",L"\u0421\u0432\u043e\u0431\u043e\u0434\u043d\u043e\u0435 \u043c\u0435\u0441\u0442\u043e"},
        {"Disconnected",L"\u041d\u0435\u0442 \u0441\u043e\u0435\u0434\u0438\u043d\u0435\u043d\u0438\u044f"},
        {"Waiting for server...",L"\u041e\u0436\u0438\u0434\u0430\u043d\u0438\u0435 \u0441\u0435\u0440\u0432\u0435\u0440\u0430..."},
        {"Team released",L"\u041a\u043e\u043c\u043d\u0430\u0442\u0430 \u0433\u043e\u0442\u043e\u0432\u0430"},
        {"Mark not ready",L"\u041d\u0435 \u0433\u043e\u0442\u043e\u0432"},
        {"Mark ready",L"\u0413\u043e\u0442\u043e\u0432"},
        {"Session released",L"\u0421\u0435\u0441\u0441\u0438\u044f \u0433\u043e\u0442\u043e\u0432\u0430"},
        {"Start session",L"\u041d\u0430\u0447\u0430\u0442\u044c \u0438\u0433\u0440\u0443"},
        {"Waiting for readiness",L"\u041e\u0436\u0438\u0434\u0430\u043d\u0438\u0435 \u0438\u0433\u0440\u043e\u043a\u043e\u0432"},
        {"Waiting for host",L"\u041e\u0436\u0438\u0434\u0430\u043d\u0438\u0435 \u0445\u043e\u0441\u0442\u0430"},
        {"Retry connection",L"\u041f\u043e\u0432\u0442\u043e\u0440\u0438\u0442\u044c \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435"},
        {"Enter game",L"\u0412\u043e\u0439\u0442\u0438 \u0432 \u0438\u0433\u0440\u0443"},
        {"Enter after release",L"\u041e\u0436\u0438\u0434\u0430\u043d\u0438\u0435 \u0437\u0430\u043f\u0443\u0441\u043a\u0430"},
        {"Unavailable",L"\u041d\u0435\u0434\u043e\u0441\u0442\u0443\u043f\u043d\u043e"},
        {"Refreshing...",L"\u041e\u0431\u043d\u043e\u0432\u043b\u0435\u043d\u0438\u0435..."},
        {"Refresh servers",L"\u041e\u0431\u043d\u043e\u0432\u0438\u0442\u044c \u0441\u043f\u0438\u0441\u043e\u043a"},
        {"Checking...",L"\u041f\u0440\u043e\u0432\u0435\u0440\u043a\u0430..."},
        {"Not checked",L"\u041d\u0435 \u043f\u0440\u043e\u0432\u0435\u0440\u0435\u043d\u043e"},
        {"Select & join",L"\u0412\u044b\u0431\u0440\u0430\u0442\u044c \u0438 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0438\u0442\u044c\u0441\u044f"},
        {"Previous page",L"\u041f\u0440\u0435\u0434\u044b\u0434\u0443\u0449\u0430\u044f \u0441\u0442\u0440\u0430\u043d\u0438\u0446\u0430"},
        {"Next page",L"\u0421\u043b\u0435\u0434\u0443\u044e\u0449\u0430\u044f \u0441\u0442\u0440\u0430\u043d\u0438\u0446\u0430"},
        {"No entries - Back",L"\u041d\u0435\u0442 \u0437\u0430\u043f\u0438\u0441\u0435\u0439 - \u041d\u0430\u0437\u0430\u0434"},
        {"Back",L"\u041d\u0430\u0437\u0430\u0434"},
    };
    // Never translate a user-supplied campaign ID, address or player name.
    if(action==CstAction::Entry)return label;
    if(action!=CstAction::RoomMember)
        for(const auto& item:exact)if(label==item.en)return cst_menu_encode(item.ru,cp);
    static const Translation prefixes[]={
        {"Campaign: ",L"\u041a\u0430\u043c\u043f\u0430\u043d\u0438\u044f: "},
        {"Player: ",L"\u0418\u0433\u0440\u043e\u043a: "},
        {"Players: ",L"\u0418\u0433\u0440\u043e\u043a\u0438: "},
        {"Map: ",L"\u041b\u043e\u043a\u0430\u0446\u0438\u044f: "},
    };
    if(action==CstAction::Campaign||action==CstAction::Name||action==CstAction::Slots||
       action==CstAction::ServerCampaign||action==CstAction::ServerMap||action==CstAction::ServerPlayers){
        for(const auto& item:prefixes){
            const std::string key=item.en;
            if(label.compare(0,key.size(),key)==0){label.replace(0,key.size(),cst_menu_encode(item.ru,cp));break;}
        }
    }
    static const Translation suffixes[]={
        {"[Edit]",L"[\u0418\u0437\u043c\u0435\u043d\u0438\u0442\u044c]"},
        {"[Host]",L"[\u0425\u043e\u0441\u0442]"},
        {"[You]",L"[\u0412\u044b]"},
        {" - Entering",L" - \u0412\u0445\u043e\u0434\u0438\u0442"},
        {" - Ready",L" - \u0413\u043e\u0442\u043e\u0432"},
        {" - Waiting",L" - \u041e\u0436\u0438\u0434\u0430\u0435\u0442"},
    };
    if(action==CstAction::Campaign||action==CstAction::RoomMember)
        for(const auto& item:suffixes){
            const std::string key=item.en;
            // Only generated suffixes, not arbitrary interior user text.
            if(label.size()>=key.size()&&label.compare(label.size()-key.size(),key.size(),key)==0)
                label.replace(label.size()-key.size(),key.size(),cst_menu_encode(item.ru,cp));
        }
    return label;
}
#include "cst_lobby_table.hpp"
static std::string cst_table_text(const std::string& value,UINT cp){
    if(!cp)return value;
    struct Entry {const char* en;const wchar_t* ru;};
    static const Entry translations[]={
        {"Player",L"\u0418\u0433\u0440\u043e\u043a"},
        {"Role",L"\u0420\u043e\u043b\u044c"},
        {"Status",L"\u0421\u0442\u0430\u0442\u0443\u0441"},
        {"Address",L"\u0410\u0434\u0440\u0435\u0441"},
        {"Campaign",L"\u041a\u0430\u043c\u043f\u0430\u043d\u0438\u044f"},
        {"Players",L"\u0418\u0433\u0440\u043e\u043a\u0438"},
        {"Ping / status",L"\u041f\u0438\u043d\u0433 / \u0441\u0442\u0430\u0442\u0443\u0441"},
        {"Host",L"\u0425\u043e\u0441\u0442"},
        {"Host (you)",L"\u0425\u043e\u0441\u0442 (\u0432\u044b)"},
        {"You",L"\u0412\u044b"},
        {"Guest",L"\u0413\u043e\u0441\u0442\u044c"},
        {"Ready",L"\u0413\u043e\u0442\u043e\u0432"},
        {"Waiting",L"\u041e\u0436\u0438\u0434\u0430\u0435\u0442"},
        {"Entering",L"\u0412\u0445\u043e\u0434\u0438\u0442"},
        {"Empty slot",L"\u0421\u0432\u043e\u0431\u043e\u0434\u043d\u043e"},
        {"Checking",L"\u041f\u0440\u043e\u0432\u0435\u0440\u043a\u0430"},
        {"Not checked",L"\u041d\u0435 \u043f\u0440\u043e\u0432\u0435\u0440\u0435\u043d\u043e"},
        {"Offline",L"\u041d\u0435\u0442 \u0441\u0432\u044f\u0437\u0438"},
        {"Bad protocol",L"\u041f\u0440\u043e\u0442\u043e\u043a\u043e\u043b"},
        {"Wrong version",L"\u0412\u0435\u0440\u0441\u0438\u044f"},
        {"Full",L"\u0417\u0430\u043f\u043e\u043b\u043d\u0435\u043d"},
        {"Storage error",L"\u041e\u0448\u0438\u0431\u043a\u0430 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f"},
        {"Unknown",L"\u041d\u0435\u0438\u0437\u0432\u0435\u0441\u0442\u043d\u043e"},
        {"Players / ready",L"\u0418\u0433\u0440\u043e\u043a\u0438 / \u0433\u043e\u0442\u043e\u0432\u043d\u043e\u0441\u0442\u044c"},
        {"Saved servers",L"\u0421\u043e\u0445\u0440\u0430\u043d\u0451\u043d\u043d\u044b\u0435 \u0441\u0435\u0440\u0432\u0435\u0440\u044b"},
        {"Server",L"\u0421\u0435\u0440\u0432\u0435\u0440"},
        {"Lobby",L"\u041a\u043e\u043c\u043d\u0430\u0442\u0430"},
    };
    for(const auto& item:translations)if(value==item.en)return cst_menu_encode(item.ru,cp);
    return value;
}
static CUIStatic* cst_table_static(CUIStatic* parent,CGameFont* font,u32 color){
    auto* item=xr_new<CUIStatic>("CST table cell");
    item->SetFont(font);item->SetTextColor(color);
    item->SetTextComplexMode(false);item->SetEllipsis(true);
    item->SetTextAlignment(CGameFont::alLeft);item->SetVTextAlignment(valCenter);
    item->TextureOff();item->Enable(false);
    if(parent){item->SetAutoDelete(true);parent->AttachChild(item);}
    return item;
}
void CUIMMShniaga::CstTableReset(){
    // Header and summary are owned by the native scroll view.
    // Invalidate pointers BEFORE Clear deletes the temporary rows.
    m_cst_table_header=nullptr;m_cst_table_summary=nullptr;
    for(auto& cell:m_cst_table_head)cell=nullptr;
    for(std::size_t i=0;i<m_cst_buttons.size()&&i<8;++i){
        for(auto* cell:m_cst_table_cells[i])if(cell)cell->Show(false);
    }
}
void CUIMMShniaga::CstTableSetup(){
    if(m_cst_page!=CstPageId::PreLobby&&m_cst_page!=CstPageId::Servers)return;
    if(m_cst_buttons.empty()||!m_cst_buttons.front()->GetFont())return;
    const bool servers=m_cst_page==CstPageId::Servers;
    const float width=m_view->GetDesiredChildWidth(),row=m_cst_native_row_size.y;
    const auto layout=cst_lobby_table::layout(servers,width,row);
    if(!layout.count)return;
    auto* font=m_cst_buttons.front()->GetFont();
    m_cst_table_summary=cst_table_static(nullptr,font,m_cst_native_row_color);
    m_cst_table_summary->SetWndSize(Fvector2().set(width,row*2));
    m_cst_table_summary->SetTextComplexMode(true);
    m_view->AddWindow(m_cst_table_summary,true);
    m_cst_table_header=cst_table_static(nullptr,font,m_cst_native_row_color);
    m_cst_table_header->SetWndSize(Fvector2().set(width,layout.height));
    m_view->AddWindow(m_cst_table_header,true);
    for(unsigned i=0;i<layout.count;++i){
        const auto& r=layout.cells[i];
        auto* cell=cst_table_static(m_cst_table_header,font,m_cst_native_row_color);
        m_cst_table_head[i]=cell;
        cell->SetWndPos(Fvector2().set(r.x,r.y));cell->SetWndSize(Fvector2().set(r.w,r.h));cell->Show(true);
    }
    for(std::size_t i=0;i<m_cst_rows.size()&&i<m_cst_buttons.size()&&i<8;++i){
        const auto action=m_cst_rows[i].action;
        if(!(servers?action==CstAction::Entry:action==CstAction::RoomMember))continue;
        auto* button=m_cst_buttons[i];
        button->SetWndSize(Fvector2().set(width,layout.height));
        for(unsigned j=0;j<layout.count;++j){
            auto*& cell=m_cst_table_cells[i][j];
            if(!cell)cell=cst_table_static(button,font,m_cst_native_row_color);
            cell->SetFont(font);cell->SetTextColor(m_cst_native_row_color);
            const auto& r=layout.cells[j];
            cell->SetWndPos(Fvector2().set(r.x,r.y));cell->SetWndSize(Fvector2().set(r.w,r.h));cell->Show(true);
        }
    }
}
void CUIMMShniaga::CstTableRefresh(){
    if(m_page!=epi_cst||!m_cst_table_header||!m_cst_table_summary)return;
    const bool servers=m_cst_page==CstPageId::Servers;
    if(!servers&&m_cst_page!=CstPageId::PreLobby)return;
    const auto cp=cst_menu_language(m_buttons);
    const cst_lobby_table::Cells head=servers?
        cst_lobby_table::Cells{"Address","Campaign","Players","Ping / status"}:
        cst_lobby_table::Cells{"Player","Role","Status",""};
    for(unsigned j=0;j<4;++j)if(m_cst_table_head[j])
        m_cst_table_head[j]->SetText(cst_table_text(head[j],cp).c_str());
    std::string summary;
    if(servers)summary=cst_table_text("Saved servers",cp)+": "+std::to_string(m_cst_entries.size());
    else{
        // Join arguments contain a placeholder campaign ID. Never display
        // that as the guest's real campaign. Use it only for create/resume.
        summary=cst_table_text("Server",cp)+": "+m_cst_ip;
        std::istringstream args(m_cst_room_args);unsigned mode=2;std::string ip,name,campaign;
        if(args>>mode>>ip>>name>>campaign&&mode<2&&cst_native::campaign_ok(campaign))
            summary+=" | "+campaign;
        summary+="\n"+cst_table_text("Players / ready",cp)+": "+cst_lobby_table::room_summary(m_cst_room_view);
    }
    m_cst_table_summary->SetText(summary.c_str());
    for(std::size_t i=0;i<m_cst_rows.size()&&i<m_cst_buttons.size()&&i<8;++i){
        const auto r=m_cst_rows[i];
        if(!(servers?r.action==CstAction::Entry:r.action==CstAction::RoomMember))continue;
        cst_lobby_table::Cells values;
        if(servers){
            const auto ip=r.index<m_cst_entries.size()?m_cst_entries[r.index]:"-";
            values=cst_lobby_table::server(ip,CstServer(ip),m_cst_probe!=nullptr);
        }else values=cst_lobby_table::member(m_cst_room_view,r.index);
        m_cst_buttons[i]->SetText("");
        for(unsigned j=0;j<4;++j)if(auto* cell=m_cst_table_cells[i][j]){
            // Names, addresses and campaign IDs are data, not translation keys.
            const bool literal=servers?j<3:j==0&&r.index<m_cst_room_view.members.size();
            cell->SetText((literal?values[j]:cst_table_text(values[j],cp)).c_str());
        }
    }
}
void CUIMMShniaga::CstLabels(){
    const UINT cp=cst_menu_language(m_buttons);
    for(std::size_t i=0;i<m_cst_rows.size()&&i<m_cst_buttons.size();++i){
        const auto r=m_cst_rows[i];std::string label;
        switch(r.action){
        case CstAction::Create:label="Create server";break;
        case CstAction::Continue:label="Continue campaign";break;
        case CstAction::Join:label="Join by IP";break;
        case CstAction::Campaign:label="Campaign: "+m_cst_campaign+"  [Edit]";break;
        case CstAction::Name:label="Player: "+(m_cst_page==CstPageId::Join?m_cst_guest_name:m_cst_name);break;
        case CstAction::Address:label="IPv4: "+m_cst_ip;break;
        case CstAction::Slots:label="Players: "+std::to_string(m_cst_slots)+"  [- / +]";break;
        case CstAction::BrowseCampaigns:label="Choose saved campaign";break;
        case CstAction::BrowseServers:label=m_cst_page==CstPageId::Home?"Find servers":"Server browser";break;
        case CstAction::Settings:label="Advanced settings";break;
        case CstAction::ManageLocal:label="Stop local server";break;
        case CstAction::RuntimeToggle:{
            auto& runtime=cst_runtime::controller();
            label=runtime.phase()==cst_runtime::Phase::Armed?"Pause network activation":runtime.phase()==cst_runtime::Phase::Paused?"Resume network activation":runtime.status();break;}
        case CstAction::DeactivateNetwork:label=cst_runtime::controller().blocked()?cst_runtime::controller().status():"Disconnect network";break;
        case CstAction::ConfirmDeactivate:label=m_cst_status.empty()?"Confirm disconnect":m_cst_status;break;
        case CstAction::LeaveSession:label="Leave cooperative session";break;
        case CstAction::ConfirmReturn:label=m_cst_status.empty()?"Confirm return to main menu":m_cst_status;break;
        case CstAction::ConfirmStop:label=m_cst_check?"Checking local server...":m_cst_status.empty()?"Confirm stop (idle only)":m_cst_status;break;
        case CstAction::SaveServer:
            label=std::find(m_cst_saved.begin(),m_cst_saved.end(),m_cst_ip)!=m_cst_saved.end()?
                (m_cst_ip=="127.0.0.1"?"Local server (saved)":"Remove saved IP"):"Save this IP";break;
        case CstAction::Check:label=m_cst_status.empty()?(m_cst_page==CstPageId::Join?"Check connection":"Check campaign"):m_cst_status;break;
        case CstAction::NpcSync:label="World synchronization: automatic";break;
        case CstAction::Start:label=m_cst_check?"Connecting...":m_cst_page==CstPageId::Join?"Join lobby":"Open lobby";break;
        case CstAction::RoomMember:{
            const auto& v=m_cst_room_view;
            if(r.index<v.members.size()){
                const auto& m=v.members[r.index];label=m.name.substr(0,20)+(m.id==v.host?" [Host]":"")+(m.id==v.self?" [You]":"")+(m.entered?" - Entering":m.ready?" - Ready":" - Waiting");
            }else label=r.index<v.slots?"Empty slot":r.index==0&&!v.self?"Connecting...":"-";
            break;}
        case CstAction::RoomReady:{
            const auto* me=m_cst_room_view.member(m_cst_room_view.self);
            label=!m_cst_room?m_cst_room_message.empty()?"Disconnected":m_cst_room_message:m_cst_room_pending?"Waiting for server...":m_cst_room_view.released?"Team released":me&&me->ready?"Mark not ready":"Mark ready";break;}
        case CstAction::RoomStart:
            label=m_cst_room_view.released?"Session released":m_cst_room_view.self&&m_cst_room_view.self==m_cst_room_view.host?
                (m_cst_room_view.can_start()?"Start session":"Waiting for readiness"):"Waiting for host";break;
        case CstAction::RoomEnter:
            label=!m_cst_room&&!m_cst_room_args.empty()?"Retry connection":m_cst_room_message.empty()?(m_cst_room_view.released?"Enter game":"Enter after release"):m_cst_room_message;break;
        case CstAction::Entry:
            label=r.index<m_cst_entries.size()?m_cst_entries[r.index]:"Unavailable";
            if(m_cst_page==CstPageId::Servers){
                if(m_cst_probe)label+=" ...";
                else if(const auto* v=CstServer(label)){
                    if(v->slots)label+="  "+std::to_string(v->players)+"/"+std::to_string(v->slots)+"  "+std::to_string(v->ms)+"ms";
                    else label+="  "+std::string(cst_native::server_state(v->code));
                }else label+="  Not checked";
            }break;
        case CstAction::Refresh:label=m_cst_probe?"Refreshing...":m_cst_browser_message.empty()?"Refresh servers":m_cst_browser_message;break;
        case CstAction::ServerAddress:label="IPv4: "+m_cst_detail;break;
        case CstAction::ServerCampaign:{const auto* v=CstServer(m_cst_detail);label="Campaign: "+(v&&v->slots?v->campaign:"-");break;}
        case CstAction::ServerMap:{const auto* v=CstServer(m_cst_detail);label="Map: "+(v&&v->slots?v->map:"-");break;}
        case CstAction::ServerPlayers:{const auto* v=CstServer(m_cst_detail);label=v&&v->slots?"Players: "+std::to_string(v->players)+"/"+std::to_string(v->slots):"Players: -";break;}
        case CstAction::ServerPing:{const auto* v=CstServer(m_cst_detail);label=v&&v->slots?"Ping: "+std::to_string(v->ms)+" ms":"Ping: -";break;}
        case CstAction::ServerState:{const auto* v=CstServer(m_cst_detail);label=m_cst_probe?"Checking...":v?std::string(cst_native::server_state(v->code))+(v->build.empty()?"":" | "+v->build):"Not checked";break;}
        case CstAction::SelectServer:label="Select & join";break;
        case CstAction::Previous:label="Previous page";break;
        case CstAction::Next:label="Next page";break;
        case CstAction::Back:
            label=m_cst_entries.empty()&&(m_cst_page==CstPageId::Campaigns||m_cst_page==CstPageId::Servers)?
                "No entries - Back":"Back";break;
        }
        if(!m_cst_status.empty()&&r.action==CstAction::Check)label=m_cst_status;
        if(m_cst_edit>=0&&static_cast<std::size_t>(m_cst_edit)==i){
            auto value=CstField();
            if(m_cst_editor.all)label="["+value+"]";
            else{value.insert((std::min)(m_cst_editor.cursor,value.size()),"|");label=value;}
        }
        label=cst_lobby_message(label);
        if(m_cst_edit<0||static_cast<std::size_t>(m_cst_edit)!=i)label=cst_menu_label(std::move(label),cp,r.action);
        m_cst_buttons[i]->SetText(label.c_str());
    }
    CstTableRefresh();
    CstPanelRefresh();
}
void CUIMMShniaga::CstPage(CstPageId page){
    m_cst_page=page;m_cst_edit=-1;m_cst_status.clear();m_cst_start=false;
    if(page!=CstPageId::Campaigns&&page!=CstPageId::Servers&&page!=CstPageId::ServerDetails){m_cst_entries.clear();m_cst_offset=0;}
    m_cst_rows=cst_native::rows(page,m_cst_entries.size(),m_cst_offset);
    CstTableReset();m_page=epi_cst;m_view->Clear();
    if(CstPanelOpen())CstPanelLayout();
    else {
        CstTableSetup();
        for(std::size_t i=0;i<m_cst_rows.size();++i)m_view->AddWindow(m_cst_buttons[i],false);
        m_view->ScrollToBegin();m_view->ForceUpdate();
    }
    CstLabels();m_selected=nullptr;m_selected_btn=-1;
    if(!m_cst_rows.empty())SelectBtn(0);
    if(page==CstPageId::Create){
        m_cst_edit=0;m_cst_field=CstAction::Campaign;m_cst_backup=m_cst_campaign;
        m_cst_editor.begin(m_cst_campaign);
        m_cst_status="Type campaign ID or Ctrl+V; Enter to confirm";
    }
    CstLabels();
}
void CUIMMShniaga::CstShow(){
    if(g_pGameLevel||GEnv.isDedicatedServer||m_cst_buttons.size()!=8)return;
    try{cst_native_servers(m_cst_saved);}catch(...){m_cst_saved={"127.0.0.1"};}
    CstPage(cst_supervised_session()?CstPageId::Session:CstPageId::Home);
    if(m_cst_page==CstPageId::Session&&cst_runtime::controller().managed()){
        const bool ok=cst_profile_verified();
        if(!ok)cst_runtime::controller().profile_invalid();
        m_cst_status=ok?"Profile folders verified":"Profile mismatch - return to normal menu";
        CstLabels();
    }
}
void CUIMMShniaga::CstBack(){
    m_cst_start=false;m_cst_abandoned=true;
    switch(m_cst_page){
    case CstPageId::Home:case CstPageId::Session:ShowMain();break;
    case CstPageId::ReturnSolo:case CstPageId::Deactivate:CstPage(CstPageId::Session);break;
    case CstPageId::PreLobby:CstRoomStop();m_cst_room_args.clear();CstPage(CstPageId::Home);break;
    case CstPageId::Campaigns:CstPage(CstPageId::Continue);break;
    case CstPageId::JoinSettings:CstPage(CstPageId::Join);break;
    case CstPageId::ServerDetails:CstPage(CstPageId::Servers);break;
    case CstPageId::Servers:CstStopProbe();CstPage(m_cst_browser_return);break;
    default:CstPage(CstPageId::Home);break;
    }
}
std::string CUIMMShniaga::CstArgs() const{
    const bool join=m_cst_page==CstPageId::Join,resume=m_cst_page==CstPageId::Continue;
    if(!join&&!resume&&m_cst_page!=CstPageId::Create)return {};
    const auto& name=join?m_cst_guest_name:m_cst_name;
    if(!cst_native::ipv4(m_cst_ip)||(!resume&&!cst_native::name_ok(name))||
       (!join&&!cst_native::campaign_ok(m_cst_campaign)))return {};
    return std::string(join?"2":resume?"1":"0")+" "+m_cst_ip+" "+(resume?"Host":name)+" "+
        (join?"story_01":m_cst_campaign)+" "+std::to_string(m_cst_slots);
}
void CUIMMShniaga::CstClick(){
    if(m_cst_edit>=0){
        // Clicking the same field must not toggle editing off. Clicking a
        // different row confirms the field and activates that row once.
        if(m_selected_btn==m_cst_edit){CstLabels();return;}
        const auto& value=CstField();
        const bool valid=m_cst_field==CstAction::Campaign?cst_native::campaign_ok(value):
            m_cst_field==CstAction::Address?cst_native::ipv4(value):cst_native::name_ok(value);
        if(!valid){m_cst_status="Invalid field - correct it or press Esc";CstLabels();return;}
        m_cst_edit=-1;m_cst_status.clear();
    }
    if(m_selected_btn<0||static_cast<std::size_t>(m_selected_btn)>=m_cst_rows.size())return;
    const auto r=m_cst_rows[m_selected_btn];
    if(r.action==CstAction::Back){CstBack();return;}
    if(m_cst_check)return;
    switch(r.action){
    case CstAction::RoomReady:{
        const auto* me=m_cst_room_view.member(m_cst_room_view.self);
        if(me&&!m_cst_room_view.released)CstRoomSend(me->ready?"U":"R");return;}
    case CstAction::RoomStart:if(m_cst_room_view.self==m_cst_room_view.host&&m_cst_room_view.can_start())CstRoomSend("S");return;
    case CstAction::RoomEnter:
        if(!m_cst_room&&!m_cst_room_args.empty()){CstRoomBegin(m_cst_room_args);return;}
        if(m_cst_room_view.released)CstRoomSend("E");return;
    case CstAction::Create:
        try{m_cst_campaign=cst_native_new_campaign();}catch(...){m_cst_campaign.clear();}
        CstPage(CstPageId::Create);return;
    case CstAction::Continue:
        try{
            const auto saved=cst_native_campaigns();
            if(!saved.empty()&&std::find(saved.begin(),saved.end(),m_cst_campaign)==saved.end())m_cst_campaign=saved.front();
        }catch(...){}
        CstPage(CstPageId::Continue);return;
    case CstAction::Join:CstPage(CstPageId::Join);return;
    case CstAction::Settings:CstPage(CstPageId::JoinSettings);return;
    case CstAction::ManageLocal:CstPage(CstPageId::StopLocal);return;
    case CstAction::RuntimeToggle:
        if(!g_pGameLevel&&cst_runtime::controller().toggle())m_cst_status=cst_runtime::controller().status();
        else m_cst_status="Activation locked - leave session to change";
        break;
    case CstAction::DeactivateNetwork:
        if(!cst_runtime::controller().can_deactivate()){m_cst_status=cst_runtime::controller().status();break;}
        CstPage(CstPageId::Deactivate);return;
    case CstAction::ConfirmDeactivate:
        if(g_pGameLevel){m_cst_status="Save and leave the level first";break;}
        if(cst_runtime_deactivate()){CstPage(CstPageId::Session);return;}
        m_cst_status=cst_runtime::controller().status();break;
    case CstAction::LeaveSession:CstPage(CstPageId::ReturnSolo);return;
    case CstAction::ConfirmReturn:{
        if(g_pGameLevel||GEnv.isDedicatedServer){m_cst_status="Disconnect from the world first";break;}
        HANDLE event=cst_return_event();
        if(!event){m_cst_status="Return unavailable - restart manually";break;}
        const bool signaled=SetEvent(event)!=FALSE;CloseHandle(event);
        if(!signaled){m_cst_status="Return failed - retry";break;}
        CstPrepareShutdown();Console->Execute("quit");return;}
    case CstAction::ConfirmStop:
        m_cst_start=false;m_cst_abandoned=false;
        m_cst_check=cst_native_process("--native-stop");
        m_cst_status=m_cst_check?"Checking local server...":"Cannot start local service helper";break;
    case CstAction::Campaign:case CstAction::Name:case CstAction::Address:
        m_cst_edit=m_selected_btn;m_cst_field=r.action;m_cst_backup=CstField();m_cst_editor.begin(CstField());
        m_cst_status="Type / paste; Enter or Esc";break;
    case CstAction::Slots:m_cst_slots=m_cst_slots%4+1;m_cst_status.clear();break;
    case CstAction::BrowseCampaigns:
        try{m_cst_entries=cst_native_campaigns();}catch(...){m_cst_entries.clear();}
        m_cst_offset=0;CstPage(CstPageId::Campaigns);return;
    case CstAction::BrowseServers:
        m_cst_browser_return=m_cst_page;
        try{cst_native_servers(m_cst_saved);}catch(...){m_cst_saved={"127.0.0.1"};}
        m_cst_entries=m_cst_saved;m_cst_offset=0;CstPage(CstPageId::Servers);CstRefresh();return;
    case CstAction::SaveServer:{
        if(!cst_native::ipv4(m_cst_ip)){m_cst_status="Invalid IPv4 address";break;}
        if(m_cst_ip=="127.0.0.1"){m_cst_status="Local server is always saved";break;}
        try{
            std::vector<std::string> saved;
            if(!cst_native_servers(saved)){m_cst_status="Cannot read server list";break;}
            const auto it=std::find(saved.begin(),saved.end(),m_cst_ip);const bool remove=it!=saved.end();
            if(remove)saved.erase(it);
            else{if(saved.size()>=8){m_cst_status="Saved server list full (8)";break;}saved.push_back(m_cst_ip);}
            if(!cst_native_save_servers(saved)){m_cst_status="Cannot save server list";break;}
            m_cst_saved=std::move(saved);m_cst_status=remove?"Address removed":"Address saved";
        }catch(...){m_cst_status="Cannot save server list";}
        break;}
    case CstAction::Entry:
        if(r.index>=m_cst_entries.size())return;
        if(m_cst_page==CstPageId::Campaigns){m_cst_campaign=m_cst_entries[r.index];CstPage(CstPageId::Continue);}
        else{m_cst_detail=m_cst_entries[r.index];CstPage(CstPageId::ServerDetails);}
        return;
    case CstAction::Refresh:CstRefresh();return;
    case CstAction::SelectServer:m_cst_ip=m_cst_detail;CstStopProbe();CstPage(CstPageId::Join);return;
    case CstAction::Previous:if(m_cst_offset)--m_cst_offset;CstPage(m_cst_page);return;
    case CstAction::Next:if(m_cst_offset<(m_cst_page==CstPageId::Servers?cst_native::server_last_page(m_cst_entries.size()):cst_native::last_page(m_cst_entries.size())))++m_cst_offset;CstPage(m_cst_page);return;
    case CstAction::NpcSync:
        m_cst_status="World synchronization is automatic";break;
    case CstAction::Check:case CstAction::Start:{
        const auto args=CstArgs();
        if(args.empty()){m_cst_status="Check campaign, name and IPv4";break;}
        m_cst_start=r.action==CstAction::Start;m_cst_abandoned=false;
        m_cst_check=cst_native_process("--native-check "+args);
        m_cst_status=m_cst_check?"Checking...":"Missing or failed CST helper";break;}
    default:break;
    }
    CstLabels();
}
bool CUIMMShniaga::CstKey(int dik,EUIMessages action){
    if(m_page!=epi_cst)return false;
    if(m_cst_edit<0){
        if(action==WINDOW_KEY_PRESSED&&dik==SDL_SCANCODE_ESCAPE){CstBack();return true;}
        if(action==WINDOW_KEY_PRESSED&&(dik==SDL_SCANCODE_LEFT||dik==SDL_SCANCODE_RIGHT)&&!m_cst_check&&
           m_selected_btn>=0&&static_cast<std::size_t>(m_selected_btn)<m_cst_rows.size()&&m_cst_rows[m_selected_btn].action==CstAction::Slots){
            m_cst_slots=dik==SDL_SCANCODE_RIGHT?m_cst_slots%4+1:(m_cst_slots==1?4:m_cst_slots-1);
            m_cst_status.clear();CstLabels();return true;
        }
        if(action==WINDOW_KEY_PRESSED){
            if(dik==SDL_SCANCODE_RETURN||dik==SDL_SCANCODE_KP_ENTER){CstClick();return true;}
            if(dik==SDL_SCANCODE_UP||dik==SDL_SCANCODE_DOWN||dik==SDL_SCANCODE_TAB){
                const int next=cst_native::move_selection(m_selected_btn,m_cst_rows.size(),dik!=SDL_SCANCODE_UP);
                if(next>=0){SelectBtn(next);CstLabels();}
                return true;
            }
        }
        return false;
    }
    if(action!=WINDOW_KEY_PRESSED)return true;
    auto& value=CstField();auto& e=m_cst_editor;
    const bool ctrl=pInput&&(pInput->iGetAsyncKeyState(SDL_SCANCODE_LCTRL)||pInput->iGetAsyncKeyState(SDL_SCANCODE_RCTRL));
    if(dik==SDL_SCANCODE_ESCAPE){value=m_cst_backup;m_cst_edit=-1;m_cst_status.clear();}
    else if(dik==SDL_SCANCODE_RETURN||dik==SDL_SCANCODE_KP_ENTER||dik==SDL_SCANCODE_TAB){
        const bool valid=m_cst_field==CstAction::Campaign?cst_native::campaign_ok(value):
            m_cst_field==CstAction::Address?cst_native::ipv4(value):cst_native::name_ok(value);
        if(valid){
            const int edited=m_cst_edit;
            m_cst_edit=-1;m_cst_status.clear();
            if(dik==SDL_SCANCODE_TAB){
                const int next=cst_native::move_selection(edited,m_cst_rows.size(),true);
                if(next>=0)SelectBtn(next);
            }
        }else m_cst_status="Invalid field - correct it or press Esc";
    }
    else if(ctrl&&dik==SDL_SCANCODE_A)e.begin(value);
    else if(ctrl&&dik==SDL_SCANCODE_V)e.insert(value,cst_native_paste(),m_cst_field);
    else if(dik==SDL_SCANCODE_BACKSPACE)e.backspace(value);
    else if(dik==SDL_SCANCODE_DELETE)e.remove(value);
    else if(dik==SDL_SCANCODE_LEFT)e.left();
    else if(dik==SDL_SCANCODE_RIGHT)e.right(value);
    else if(dik==SDL_SCANCODE_HOME){e.cursor=0;e.all=false;}
    else if(dik==SDL_SCANCODE_END){e.cursor=value.size();e.all=false;}
    else if(!ctrl){
        char c=cst_native_key(dik);
        if(c>='a'&&c<='z'&&pInput&&(pInput->iGetAsyncKeyState(SDL_SCANCODE_LSHIFT)||pInput->iGetAsyncKeyState(SDL_SCANCODE_RSHIFT)))c=static_cast<char>(c-'a'+'A');
        if(c)e.insert(value,std::string(1,c),m_cst_field);
    }
    CstLabels();return true;
}
void CUIMMShniaga::CstPoll(){
    CstPollProbe();
    if(m_cst_shutdown_requested)return;
    CstRoomPoll();
    if(m_cst_shutdown_requested)return;
    if(!m_cst_check||WaitForSingleObject(m_cst_check,0)!=WAIT_OBJECT_0)return;
    DWORD code=1;GetExitCodeProcess(m_cst_check,&code);CloseHandle(m_cst_check);m_cst_check=nullptr;
    if(m_cst_abandoned||m_page!=epi_cst){m_cst_start=false;CstLabels();return;}
    m_cst_status=cst_native_error(code);
    if(code==3&&m_cst_page==CstPageId::Create){
        m_cst_start=false;SelectBtn(0);m_cst_edit=0;m_cst_field=CstAction::Campaign;
        m_cst_backup=m_cst_campaign;m_cst_editor.begin(m_cst_campaign);
        m_cst_status="Name already used - type another or Continue";
        CstLabels();return;
    }
    if(!code&&m_cst_start){
        const auto args=CstArgs();
        if(!args.empty()){
            CstRoomBegin(args);return;
        }
        m_cst_status="Could not open cooperative lobby";
    }
    m_cst_start=false;CstLabels();
}
const cst_native::ServerRow* CUIMMShniaga::CstServer(const std::string& ip) const{
    const auto now=GetTickCount64();
    if(!m_cst_probe_checked||now-m_cst_probe_checked>15000)return nullptr;
    for(const auto& v:m_cst_server_rows)if(v.ip==ip)return &v;
    return nullptr;
}
void CUIMMShniaga::CstStopProbe(){
    if(m_cst_probe){CloseHandle(m_cst_probe);m_cst_probe=nullptr;}
    if(m_cst_probe_pipe){CloseHandle(m_cst_probe_pipe);m_cst_probe_pipe=nullptr;}
    m_cst_server_rows.clear();m_cst_probe_checked=0;m_cst_browser_message.clear();
}
void CUIMMShniaga::CstRefresh(){
    if(m_cst_probe)return;
    CstStopProbe();
    HANDLE pipe=nullptr;
    m_cst_probe=cst_native_probe_process(m_cst_entries,pipe);m_cst_probe_pipe=pipe;
    m_cst_probe_started=GetTickCount64();
    if(!m_cst_probe)m_cst_browser_message="Refresh failed - retry";
    CstLabels();
}
void CUIMMShniaga::CstPollProbe(){
    const auto now=GetTickCount64();
    if(!m_cst_probe){
        if(m_cst_probe_checked&&now-m_cst_probe_checked>15000){
            m_cst_probe_checked=0;m_cst_server_rows.clear();m_cst_browser_message="Status expired - refresh";
            if(m_page==epi_cst&&(m_cst_page==CstPageId::Servers||m_cst_page==CstPageId::ServerDetails))CstLabels();
        }
        return;
    }
    if(now-m_cst_probe_started>12000){CstStopProbe();m_cst_browser_message="Refresh timed out";CstLabels();return;}
    if(WaitForSingleObject(m_cst_probe,0)!=WAIT_OBJECT_0)return;
    DWORD code=1;GetExitCodeProcess(m_cst_probe,&code);
    std::string data;char buffer[4096];DWORD read=0,available=0;
    if(!code&&m_cst_probe_pipe&&PeekNamedPipe(m_cst_probe_pipe,nullptr,0,nullptr,&available,nullptr)&&available&&available<=sizeof(buffer)&&
       ReadFile(m_cst_probe_pipe,buffer,available,&read,nullptr)&&read==available)data.assign(buffer,read);
    CstStopProbe();
    std::istringstream in(data);std::string line;std::vector<cst_native::ServerRow> rows;
    while(std::getline(in,line)){
        cst_native::ServerRow v;
        if(!cst_native::decode_probe(line,v)||std::find(m_cst_entries.begin(),m_cst_entries.end(),v.ip)==m_cst_entries.end()||
           std::find_if(rows.begin(),rows.end(),[&](const auto& r){return r.ip==v.ip;})!=rows.end()){rows.clear();break;}
        rows.push_back(v);
    }
    if(!rows.empty()&&rows.size()==m_cst_entries.size()){
        m_cst_server_rows=std::move(rows);m_cst_probe_checked=now;m_cst_browser_message="Refresh servers";
    }else m_cst_browser_message="Refresh failed - retry";
    if(m_page==epi_cst&&(m_cst_page==CstPageId::Servers||m_cst_page==CstPageId::ServerDetails))CstLabels();
}
#endif
