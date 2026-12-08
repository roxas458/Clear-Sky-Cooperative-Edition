#include "../src/csce_native_model.hpp"
#include <cassert>
#include <iostream>
#include <utility>
using namespace csce_native;
int main(){
    assert(rows(Page::Home).size()==6&&rows(Page::Home)[0].action==Action::BrowseServers&&rows(Page::Home)[4].action==Action::ManageLocal);
    assert(rows(Page::Create).size()==7&&rows(Page::Join).size()==7);
    assert(rows(Page::Continue)[0].action==Action::BrowseCampaigns);
    assert(rows(Page::Join)[4].action==Action::Check);
    for(const auto& row:rows(Page::Join))assert(row.action!=Action::Settings&&row.action!=Action::NpcSync);
    assert(rows(Page::JoinSettings).size()==1&&rows(Page::JoinSettings)[0].action==Action::Back);
    assert(rows(Page::StopLocal).size()==2&&rows(Page::StopLocal)[0].action==Action::ConfirmStop&&rows(Page::StopLocal)[1].action==Action::Back);
    assert(rows(Page::Session).size()==4&&rows(Page::Session)[0].action==Action::RuntimeToggle&&rows(Page::Session)[1].action==Action::DeactivateNetwork&&rows(Page::Session)[2].action==Action::LeaveSession);
    assert(rows(Page::Deactivate).size()==2&&rows(Page::Deactivate)[0].action==Action::ConfirmDeactivate);
    assert(rows(Page::ReturnSolo).size()==2&&rows(Page::ReturnSolo)[0].action==Action::ConfirmReturn);
    assert(rows(Page::Campaigns,0).size()==1);
    auto r=rows(Page::Servers,16,2);assert(r.size()==8&&r[0].index==8&&r[3].index==11);
    r=rows(Page::Servers,16,100);assert(r.size()==7&&r[0].index==12&&r[4].action==Action::Previous);
    assert(rows(Page::ServerDetails).size()==8);
    // All supported menu pages fit the bounded two-column panel.
    PanelLayout panel;
    for(auto page:{Page::Home,Page::Create,Page::Continue,Page::Join,Page::Campaigns,
                   Page::Servers,Page::ServerDetails,Page::PreLobby,Page::JoinSettings,
                   Page::StopLocal,Page::Session,Page::ReturnSolo,Page::Deactivate}){
        const auto model=rows(page,8,0);
        const std::pair<float,float> sizes[]={{640,480},{800,600},{1024,768},{1920,1080}};
        for(const auto& size:sizes){
            assert(panel_layout(size.first,size.second,model.size(),panel));
            assert(panel.rows.size()==model.size()&&panel.outer.w<=size.first&&panel.outer.h<=size.second);
            assert(panel.left.x+panel.left.w<panel.right.x);
            for(std::size_t i=0;i<panel.rows.size();++i){
                const auto& rect=panel.rows[i];
                assert(rect.h>=32&&rect.x>=0&&rect.y>=panel.left.y);
                assert(rect.y+rect.h<=panel.footer.y);
                if(i)assert(panel.rows[i-1].y+panel.rows[i-1].h<rect.y);
            }
            assert(std::string(page_title(page)).size()>0);
        }
    }
    assert(!panel_layout(320,480,8,panel));
    assert(!panel_layout(1024,768,9,panel));
    assert(!panel_layout(1024,768,0,panel));
    assert(row_style(Action::RoomStart)==RowStyle::Primary);
    assert(row_style(Action::RoomMember)==RowStyle::Muted);
    assert(row_style(Action::ConfirmReturn)==RowStyle::Warning);
    ServerRow probe;
    assert(decode_probe("PROBE 127.0.0.1 0 42 SERVERINFO 1 0.50.2 story_01 Host marsh host_relay 1 4 0 ok",probe)&&probe.ms==42&&probe.map=="marsh"&&probe.players==1);
    assert(decode_probe("PROBE 127.0.0.1 5 0",probe)&&probe.code==5&&probe.slots==0);
    assert(!decode_probe("PROBE 127.0.0.1 0 42 SERVERINFO 1 0.50.2 story_01 Host marsh host_relay 4 4 0 ok",probe));
    assert(!decode_probe("PROBE 127.0.0.1 5 0 extra",probe));
    assert(!decode_probe("PROBE 999.0.0.1 5 0",probe));
    assert(ipv4("127.0.0.1")&&ipv4("192.168.1.10"));
    for(auto s:{"0.0.0.0","255.255.255.255","1.2.3.4.","01.2.3.4","256.1.1.1","1.2.3","1..2.3"})assert(!ipv4(s));
    assert(campaign_ok("story_01")&&!campaign_ok("_story")&&!campaign_ok("Story")&&!campaign_ok("../bad"));
    assert(suggest_campaign([](const std::string&){return true;})=="story_01");
    assert(suggest_campaign([](const std::string& id){return id!="story_01"&&id!="story_02";})=="story_03");
    assert(suggest_campaign([](const std::string& id){return id=="story_100";})=="story_100");
    assert(suggest_campaign([](const std::string&){return false;}).empty());
    assert(move_selection(-1,7,true)==0&&move_selection(6,7,true)==0);
    assert(move_selection(0,7,false)==6&&move_selection(2,7,false)==1);
    assert(move_selection(0,0,true)==-1);
    Editor e;std::string v="127.0.0.1";e.begin(v);
    assert(!e.insert(v,"bad address",Action::Address)&&v=="127.0.0.1");
    assert(e.insert(v,"192.168.1.2",Action::Address)&&v=="192.168.1.2");
    e.left();e.backspace(v);assert(v=="192.168.12");
    e.begin(v);e.remove(v);assert(v.empty());
    v="old";e.begin(v);assert(e.insert(v,"Story_02",Action::Campaign)&&v=="story_02");
    e.begin(v);assert(!e.insert(v,std::string(33,'x'),Action::Campaign)&&v=="story_02");
    e.begin(v);assert(e.insert(v,"coop_friends-2",Action::Campaign)&&campaign_ok(v));
    e.begin(v);e.left();assert(e.cursor==0&&!e.all);
    e.begin(v);e.right(v);assert(e.cursor==v.size()&&!e.all);
    e.begin(v);assert(!e.insert(v,"../unsafe",Action::Campaign)&&v=="coop_friends-2");
    e.begin(v);assert(e.insert(v,"My_Campaign",Action::Campaign)&&v=="my_campaign");
    std::cout<<"PASS native menu routing, free campaign names, navigation and field editing\n";
}
