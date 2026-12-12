#include "../src/csce_campaign_gate.hpp"
#include "../src/csce_travel.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
using namespace csce_campaign_gate;
struct Player {
    std::string level;
    bool alive=true;
    csce_travel::Clock::time_point presence_at=csce_travel::Clock::now();
};
int main(){
    using namespace csce_story;
    std::map<unsigned,Player> players{{1,{"marsh"}},{2,{"marsh"}}};
    Store story;
    Journal j;j.map="marsh";j.active="intro";j.complete=true;
    j.tasks["intro"]={0,1,"112"};
    auto put=[&](unsigned id,const Journal& v){
        std::istringstream in(scan(v).substr(10));return story.submit(id,1,v.map,in);
    };
    auto ready=[&](unsigned id){std::istringstream in(std::to_string(story.revision)+" 1");return story.mark(id,1,in,true);};
    auto report=[&](){return evaluate(story,1,players,true);};
    CHECK(report().rows.at(2)==Reason::Missing&&!report().allowed());
    CHECK(put(1,j)=="OK STORYSCAN");
    auto partial=j;partial.complete=false;
    CHECK(put(2,partial)=="OK STORYSCAN");
    CHECK(report().rows.at(2)==Reason::Partial);
    auto diff=j;diff.tasks["side"]={1,0,"1"};
    CHECK(put(2,diff)=="OK STORYSCAN");
    CHECK(report().rows.at(2)==Reason::Diverged);
    CHECK(put(2,j)=="OK STORYSCAN");
    CHECK(report().rows.at(2)==Reason::Unready);
    CHECK(ready(1)=="OK STORYREADY"&&ready(2)=="OK STORYREADY");
    CHECK(report().allowed()&&report().ready()==2);
    Report decoded;CHECK(parse(write(report()),decoded)&&decoded.allowed()&&decoded.guard);
    CHECK(decoded.map=="marsh"&&decoded.active=="intro"&&decoded.goal==2);
    CHECK(!parse("CAMPAIGN 1 1 1 marsh intro 2 2 1 0 1 0",decoded));
    CHECK(!parse("CAMPAIGN 1 1 1 marsh intro 2 1 1 99",decoded));
    CHECK(!parse("CAMPAIGN 1 1 1 marsh intro 2 1 2 0",decoded));
    CHECK(!parse("CAMPAIGN 1 1 1 marsh - 2 1 1 0",decoded));
    players[2].level="cordon";CHECK(report().rows.at(2)==Reason::Map);
    players[2].level="marsh";
    csce_travel::Council travel;
    auto vote=[&](unsigned id,const std::string& command,bool permit){
        std::istringstream in(command);
        return travel.process(id,1,players,in,csce_travel::Clock::now(),permit);
    };
    CHECK(vote(1,"BEGIN 1 marsh gate",false)=="TRAVEL WAIT 1/2");
    CHECK(vote(2,"BEGIN 1 marsh gate",false)=="TRAVEL WAIT CAMPAIGN");
    // Keep consent pending across a network pause, but never issue a grant
    // until the missing player is reporting a live pose again.
    players[2].presence_at-=std::chrono::seconds(4);
    CHECK(vote(1,"POLL 1",true)=="TRAVEL WAIT 1/2");
    CHECK(vote(2,"POLL 1",true)=="TRAVEL WAIT 1/2");
    players[2].presence_at=csce_travel::Clock::now();
    CHECK(vote(1,"POLL 1",true)=="TRAVEL GO");
    travel.changed(1);players[1].level.clear();
    CHECK(vote(2,"POLL 1",false)=="TRAVEL GO");
    players[1].level="marsh";
    players.emplace(3,Player{"marsh"});CHECK(!report().allowed());
    players.erase(3);
    auto future=Clock::now()+std::chrono::seconds(5);
    CHECK(!evaluate(story,1,players,true,future).allowed());
    bool mode=false;
    std::istringstream guest("0 1"),host("0 1"),stale("0 1"),off("1 0");
    CHECK(set_mode(mode,2,1,guest)=="ERR campaign_host"&&!mode);
    CHECK(set_mode(mode,1,1,host)=="OK CAMPAIGN ON"&&mode);
    CHECK(set_mode(mode,1,1,stale)=="ERR campaign_mode_changed"&&mode);
    CHECK(set_mode(mode,1,1,off)=="OK CAMPAIGN OFF"&&!mode);
    std::cout<<"PASS campaign consensus, divergence, expiry, authorization and granted travel\n";
}
