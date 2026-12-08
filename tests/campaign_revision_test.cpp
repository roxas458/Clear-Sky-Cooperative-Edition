#include "../src/csce_campaign_revision.hpp"
#include <cassert>
struct Player {std::string level;};
int main(){
    csce_revision::Campaign c;csce_story::Store story;
    std::map<unsigned,Player> players{{1,{"marsh"}},{2,{"marsh"}}};
    auto t=csce_story::Clock::now();
    csce_story::Journal j;j.map="marsh";j.complete=true;j.active="intro";
    j.tasks["intro"]={0,1,"112"};
    story.members[1]={j,false,t};story.members[2]={j,false,t};
    c.refresh(story,1,players,t);
    assert(c.status(2,story,players,"unbound",0)=="CAMPAIGNSYNC 1 1 1 1 1 2 2 0 1 0 unbound 0");
    assert(c.page(1,1,0,16).find("intro 0 1 112")!=std::string::npos);
    assert(c.ack(2,1,1,story,players)=="OK CAMPAIGNACK 1 1");
    assert(c.ack(2,1,1,story,players)=="OK CAMPAIGNACK 1 1");
    story.members[2].journal.tasks["intro"].goals="111";
    c.refresh(story,1,players,t);
    assert(c.ack(2,1,1,story,players)=="ERR campaign_sync_diverged");
    story.members[2].journal=j;c.refresh(story,1,players,t);
    assert(c.status(2,story,players,"bound",7)=="CAMPAIGNSYNC 1 1 1 1 1 2 2 0 1 0 bound 7");
    story.members[1].journal.tasks["intro"].goals="111";
    c.refresh(story,1,players,t);
    assert(c.page(1,1,0,16)=="ERR campaign_sync_revision");
    assert(c.ack(1,1,2,story,players)=="OK CAMPAIGNACK 1 2");
    story.members[1].journal.complete=false;c.refresh(story,1,players,t);
    assert(c.page(1,2,0,1)=="ERR campaign_sync_unavailable");
    story.members[1].journal=j;c.refresh(story,1,players,t);
    assert(c.page(1,4,0,17)=="ERR campaign_sync_page");
    c.refresh(story,1,players,t+std::chrono::seconds(5));
    assert(c.ack(1,1,4,story,players)=="ERR campaign_sync_unavailable");
    story.members[2]={j,false,t+std::chrono::seconds(5)};
    c.refresh(story,2,players,t+std::chrono::seconds(5));
    assert(c.page(1,4,0,1)=="ERR campaign_sync_revision");
}
