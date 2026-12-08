#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <sstream>
#include <vector>
namespace csce_native {
enum class Page { Home, Create, Continue, Join, Campaigns, Servers, ServerDetails, PreLobby, JoinSettings, StopLocal, Session, ReturnSolo, Deactivate };
enum class Action { Create, Continue, Join, Campaign, Name, Address, Slots, BrowseCampaigns, BrowseServers,
    SaveServer, Check, Start, Entry, Previous, Next, Refresh, ServerAddress, ServerCampaign, ServerMap, ServerPlayers, ServerPing, ServerState, SelectServer, RoomMember, RoomReady, RoomStart, RoomEnter, NpcSync, Back, Settings, ManageLocal, ConfirmStop, LeaveSession, ConfirmReturn, RuntimeToggle, DeactivateNetwork, ConfirmDeactivate };
struct Row { Action action; std::size_t index=0; };
constexpr std::size_t page_size=5;
inline bool name_ok(const std::string& s){
    return !s.empty()&&s.size()<=48&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool campaign_ok(const std::string& s){
    return name_ok(s)&&s.size()<=32&&s.front()!='-'&&s.front()!='_'&&s.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ")==std::string::npos;
}
// Read-only suggestion; the server independently validates creation.
template<class Available>
std::string suggest_campaign(Available available){
    for(unsigned i=1;i<=999;++i){
        const auto candidate=std::string("story_")+(i<10?"0":"")+std::to_string(i);
        if(available(candidate))return candidate;
    }
    return {};
}
inline int move_selection(int selected,std::size_t count,bool forward){
    if(!count)return -1;
    if(selected<0||static_cast<std::size_t>(selected)>=count)return forward?0:static_cast<int>(count-1);
    return forward?(selected+1)%static_cast<int>(count):(selected+static_cast<int>(count)-1)%static_cast<int>(count);
}
inline bool ipv4(const std::string& s){
    if(s.empty()||s.size()>15||s=="0.0.0.0"||s=="255.255.255.255")return false;
    unsigned parts=0;std::size_t at=0;
    while(at<s.size()){
        const auto end=s.find('.',at),n=(end==std::string::npos?s.size():end)-at;
        if(!n||n>3||(n>1&&s[at]=='0'))return false;
        unsigned v=0;
        for(std::size_t i=at;i<at+n;++i){if(s[i]<'0'||s[i]>'9')return false;v=v*10+unsigned(s[i]-'0');}
        if(v>255)return false;
        ++parts;if(end==std::string::npos)return parts==4;
        at=end+1;
    }
    return false;
}
inline std::size_t last_page(std::size_t count){return count?(count-1)/page_size:0;}
inline std::vector<Row> rows(Page page,std::size_t count=0,std::size_t offset=0){
    using A=Action;using P=Page;
    switch(page){
    case P::Home:return {{A::BrowseServers},{A::Create},{A::Continue},{A::Join},{A::ManageLocal},{A::Back}};
    case P::Create:return {{A::Campaign},{A::Name},{A::Address},{A::Slots},{A::Check},{A::Start},{A::Back}};
    case P::Continue:return {{A::BrowseCampaigns},{A::Campaign},{A::Address},{A::Check},{A::Start},{A::Back}};
    case P::Join:return {{A::Address},{A::Name},{A::BrowseServers},{A::SaveServer},{A::Check},{A::Start},{A::Back}};
    case P::JoinSettings:return {{A::Back}};
    case P::StopLocal:return {{A::ConfirmStop},{A::Back}};
    case P::Session:return {{A::RuntimeToggle},{A::DeactivateNetwork},{A::LeaveSession},{A::Back}};
    case P::Deactivate:return {{A::ConfirmDeactivate},{A::Back}};
    case P::ReturnSolo:return {{A::ConfirmReturn},{A::Back}};
    case P::PreLobby:return {{A::RoomMember,0},{A::RoomMember,1},{A::RoomMember,2},{A::RoomMember,3},{A::RoomReady},{A::RoomStart},{A::RoomEnter},{A::Back}};
    case P::ServerDetails:return {{A::ServerAddress},{A::ServerCampaign},{A::ServerMap},{A::ServerPlayers},{A::ServerPing},{A::ServerState},{A::SelectServer},{A::Back}};
    case P::Servers:{
        constexpr std::size_t n=4;
        std::vector<Row> r;offset=(std::min)(offset,count?(count-1)/n:0);
        const auto begin=offset*n;
        for(std::size_t i=begin;i<count&&i<begin+n;++i)r.push_back({A::Entry,i});
        if(offset)r.push_back({A::Previous});
        if(count>begin+n)r.push_back({A::Next});
        r.push_back({A::Refresh});r.push_back({A::Back});return r;
    }
    default:{
        std::vector<Row> r;offset=(std::min)(offset,last_page(count));
        const auto begin=offset*page_size;
        for(std::size_t i=begin;i<count&&i<begin+page_size;++i)r.push_back({A::Entry,i});
        if(offset)r.push_back({A::Previous});
        if(offset<last_page(count))r.push_back({A::Next});
        r.push_back({A::Back});return r;
    }}
}
// Device-independent native panel geometry. Original menu remains a fallback
// if a custom UI layout has no room for the wide cooperative panel.
struct PanelRect { float x=0,y=0,w=0,h=0; };
struct PanelLayout {
    PanelRect outer,header,left,right,footer;
    std::vector<PanelRect> rows;
};
inline bool panel_layout(float available_w,float available_h,std::size_t count,PanelLayout& out){
    out={};
    if(!(available_w>=640&&available_h>=480)||count==0||count>8)return false;
    const float w=(std::min)(920.f,available_w-24.f),h=(std::min)(620.f,available_h-24.f);
    out.outer={(available_w-w)*.5f,(available_h-h)*.5f,w,h};
    out.header={18,12,w-36,64};
    const float body_h=h-126;
    const float left_w=(w-54)*.56f;
    out.left={18,86,left_w,body_h};
    out.right={left_w+30,86,w-left_w-48,body_h};
    out.footer={18,h-34,w-36,24};
    const float gap=5.f;
    const float row_h=(std::min)(48.f,(body_h-gap*float(count-1))/float(count));
    if(row_h<32.f)return false;
    for(std::size_t i=0;i<count;++i)
        out.rows.push_back({out.left.x,out.left.y+float(i)*(row_h+gap),out.left.w,row_h});
    return true;
}
inline const char* page_title(Page page){
    switch(page){
    case Page::Home:return "COOPERATIVE";
    case Page::Create:return "CREATE SERVER";
    case Page::Continue:return "CONTINUE CAMPAIGN";
    case Page::Join:return "DIRECT CONNECTION";
    case Page::Campaigns:return "SAVED CAMPAIGNS";
    case Page::Servers:return "SERVER BROWSER";
    case Page::ServerDetails:return "SERVER DETAILS";
    case Page::PreLobby:return "COOPERATIVE LOBBY";
    case Page::JoinSettings:return "ADVANCED SETTINGS";
    case Page::StopLocal:return "LOCAL SERVER";
    case Page::Session:return "COOPERATIVE SESSION";
    case Page::ReturnSolo:return "RETURN TO MAIN MENU";
    case Page::Deactivate:return "DISCONNECT NETWORK";
    }
    return "COOPERATIVE";
}
enum class RowStyle { Normal, Primary, Muted, Warning };
inline RowStyle row_style(Action action){
    switch(action){
    case Action::Start:case Action::RoomReady:case Action::RoomStart:
    case Action::RoomEnter:case Action::SelectServer:return RowStyle::Primary;
    case Action::RoomMember:case Action::ServerAddress:case Action::ServerCampaign:
    case Action::ServerMap:case Action::ServerPlayers:case Action::ServerPing:
    case Action::ServerState:return RowStyle::Muted;
    case Action::ConfirmStop:case Action::ConfirmReturn:case Action::ConfirmDeactivate:return RowStyle::Warning;
    default:return RowStyle::Normal;
    }
}
struct ServerRow {
    std::string ip,build,campaign,host,map,phase,disk;
    unsigned code=5,ms=0,players=0,slots=0;
};
inline std::size_t server_last_page(std::size_t n){return n?(n-1)/4:0;}
inline bool decode_probe(const std::string& line,ServerRow& out){
    if(line.empty()||line.size()>512)return false;
    std::istringstream in(line);ServerRow r;std::string tag,extra,protocol,checkpoint;
    if(!(in>>tag>>r.ip>>r.code>>r.ms)||tag!="PROBE"||!ipv4(r.ip)||r.code>9||r.code==1||r.code==2||r.code==3||r.code==4||r.ms>2000)return false;
    if(r.code==5||r.code==6){if(in>>extra)return false;out=r;return true;}
    if(!(in>>tag>>protocol>>r.build>>r.campaign>>r.host>>r.map>>r.phase>>r.players>>r.slots>>checkpoint>>r.disk)||
       tag!="SERVERINFO"||protocol!="1"||r.build.empty()||r.build.size()>20||
       r.build.find_first_not_of("0123456789.")!=std::string::npos||
       (r.campaign!="-"&&!campaign_ok(r.campaign))||!name_ok(r.host)||!name_ok(r.map)||
       (r.phase!="awaiting_host"&&r.phase!="awaiting_world"&&r.phase!="host_relay")||
       (r.disk!="ok"&&r.disk!="fault")||!r.slots||r.slots>4||r.players>r.slots||
       checkpoint.empty()||checkpoint.size()>20||checkpoint.find_first_not_of("0123456789")!=std::string::npos||(in>>extra))return false;
    if((r.code==0&&(r.disk!="ok"||r.players>=r.slots))||
       (r.code==8&&(r.disk!="ok"||r.players!=r.slots))||(r.code==9&&r.disk!="fault"))return false;
    out=r;return true;
}
inline const char* server_state(unsigned code){
    switch(code){case 0:return "Online";case 5:return "Offline";case 6:return "Bad protocol";
    case 7:return "Wrong version";case 8:return "Full";case 9:return "Storage error";default:return "Unknown";}
}
struct Editor {
    std::size_t cursor=0;bool all=false;
    void begin(const std::string& s){cursor=s.size();all=true;}
    void clear(std::string& s){s.clear();cursor=0;all=false;}
    bool insert(std::string& s,const std::string& input,Action field){
        if(input.empty())return false;
        std::string add=input;
        for(char& c:add){
            if(field==Action::Campaign&&c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
            if(field==Action::Address){if(c!='.'&&(c<'0'||c>'9'))return false;}
            else if(!name_ok(std::string(1,c)))return false;
        }
        const std::size_t limit=field==Action::Address?15:field==Action::Campaign?32:48;
        if((all?0:s.size())+add.size()>limit)return false;
        if(all)clear(s);
        cursor=(std::min)(cursor,s.size());s.insert(cursor,add);cursor+=add.size();return true;
    }
    void backspace(std::string& s){if(all){clear(s);return;}if(cursor){s.erase(cursor-1,1);--cursor;}}
    void remove(std::string& s){if(all){clear(s);return;}if(cursor<s.size())s.erase(cursor,1);}
    void left(){if(all){cursor=0;all=false;return;}if(cursor)--cursor;}
    void right(const std::string& s){if(all){cursor=s.size();all=false;return;}if(cursor<s.size())++cursor;}
};
}
