#include "../src/csce_teamplay.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
using namespace csce_teamplay;
struct Player{std::string level;bool alive=true;Clock::time_point presence_at;};
int main(){
    const auto now=Clock::now();
    std::map<unsigned,Player> players{{1,{"marsh",true,now}},{2,{"marsh",true,now}}};
    Store store;csce_stash::Ledger stash;
    auto set=[&](unsigned id,const char* text,Clock::time_point at){std::istringstream in(text);return store.set(id,players,in,at);};
    CHECK(set(1,"2",now)=="OK TEAMSIGNAL");
    CHECK(set(1,"3",now)=="ERR team_rate");
    CHECK(set(3,"1",now)=="ERR team_unavailable");
    CHECK(set(2,"4 extra",now)=="ERR team_signal");
    CHECK(set(2,"9",now)=="ERR team_signal");
    CHECK(set(2,"3",now)=="OK TEAMSIGNAL");
    stash.items.emplace(10,csce_stash::Item{10,"bread"});
    stash.items.emplace(11,csce_stash::Item{11,"bandage"});
    auto r=report(store,2,1,players,stash,now);
    CHECK(r.bread==1&&r.bandage==1&&!r.frozen&&r.signals.at(1)==Signal::Regroup&&r.signals.at(2)==Signal::Supplies);
    Report parsed;CHECK(parse(write(r),parsed)&&parsed.signals==r.signals);
    CHECK(!parse("TEAMPLAY 2 1 0 0 0 0 0 2 2 1 2 2",parsed));
    CHECK(!parse("TEAMPLAY 2 1 0 65 0 0 0 2 1 0 2 0",parsed));
    CHECK(set(2,"0",now+std::chrono::seconds(1))=="OK TEAMSIGNAL");
    CHECK(report(store,2,1,players,stash,now+std::chrono::seconds(1)).signals.at(2)==Signal::None);
    players[1].level="cordon";
    CHECK(report(store,2,1,players,stash,now).signals.at(1)==Signal::None);
    players[1].level="marsh";players[1].presence_at=now+std::chrono::seconds(2);
    CHECK(set(1,"4",now+std::chrono::seconds(2))=="OK TEAMSIGNAL");
    CHECK(report(store,2,1,players,stash,now+std::chrono::seconds(32)).signals.at(1)==Signal::None);
    CHECK(set(2,"1",now+std::chrono::seconds(10))=="ERR team_unavailable");
    players[2].presence_at=now+std::chrono::seconds(10);players[2].alive=false;
    CHECK(set(2,"1",now+std::chrono::seconds(10))=="ERR team_unavailable");
    store.remove(2);players.erase(2);stash.frozen=true;
    CHECK(report(store,1,1,players,stash,now).frozen);
    CHECK(store.entries.empty()&&!store.last.count(2));
    std::cout<<"PASS signals, scope, expiry, rate, parser and read-only supplies\n";
}
