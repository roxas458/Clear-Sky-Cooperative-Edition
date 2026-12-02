#include "../src/cst_native_model.hpp"
#include <cassert>
#include <iostream>
using namespace cst_native;
int main(){
    assert(rows(Page::Home).size()==5);
    assert(rows(Page::Create).size()==7&&rows(Page::Join).size()==7);
    assert(rows(Page::Continue)[0].action==Action::BrowseCampaigns);
    assert(rows(Page::Campaigns,0).size()==1);
    auto r=rows(Page::Servers,16,2);assert(r.size()==8&&r[0].index==10&&r[4].index==14);
    r=rows(Page::Servers,16,100);assert(r.size()==3&&r[0].index==15&&r[1].action==Action::Previous);
    assert(ipv4("127.0.0.1")&&ipv4("192.168.1.10"));
    for(auto s:{"0.0.0.0","255.255.255.255","1.2.3.4.","01.2.3.4","256.1.1.1","1.2.3","1..2.3"})assert(!ipv4(s));
    assert(campaign_ok("story_01")&&!campaign_ok("_story")&&!campaign_ok("Story")&&!campaign_ok("../bad"));
    Editor e;std::string v="127.0.0.1";e.begin(v);
    assert(!e.insert(v,"bad address",Action::Address)&&v=="127.0.0.1");
    assert(e.insert(v,"192.168.1.2",Action::Address)&&v=="192.168.1.2");
    e.left();e.backspace(v);assert(v=="192.168.12");
    e.begin(v);e.remove(v);assert(v.empty());
    v="old";e.begin(v);assert(e.insert(v,"Story_02",Action::Campaign)&&v=="story_02");
    e.begin(v);assert(!e.insert(v,std::string(33,'x'),Action::Campaign)&&v=="story_02");
    std::cout<<"PASS native menu routing, paging, address validation and field editing\n";
}
