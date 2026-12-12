#include "../src/remote_players.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
int main(){
    csce_player_life::History history;
    CHECK(history.accept(2,10,1,1,"marsh"));
    CHECK(history.accept(2,11,1,0,"marsh"));
    CHECK(!history.accept(2,10,1,1,"marsh"));
    CHECK(!history.accept(2,11,1,1,"marsh"));
    CHECK(history.accept(2,12,2,1,"marsh"));
    CHECK(!history.accept(2,13,1,0,"marsh"));
    CHECK(!history.accept(2,12,2,1,"cordon"));
    CHECK(history.accept(2,13,2,1,"cordon"));
    CHECK(history.accept(3,14,1,1,"marsh"));
    CHECK(history.accept(2,0,0,1,"cordon"));
    CHECK(!history.accept(2,15,0,1,"cordon"));
    for(unsigned i=4;i<300;++i)CHECK(history.accept(i,20+i,1,1,"marsh"));
    CHECK(!history.accept(2,10,1,1,"marsh"));
    history.clear();CHECK(history.accept(2,1,1,1,"marsh"));

    csce::Players players;
    csce::Pose p{2,"Friend","marsh",0,0,0,0,1,0};
    p.binding=10;p.incarnation=1;p.alive=1;
    players.update({p},1,1.);
    CHECK(players.visible("marsh",1.).size()==1);
    auto dead=p;dead.binding=11;dead.alive=0;dead.x=2;
    players.update({dead},1,1.1);
    auto v=players.visible("marsh",1.1);
    CHECK(v.size()==1&&!v[0].alive&&v[0].x==2);
    players.update({p},1,1.2);
    v=players.visible("marsh",1.2);
    CHECK(v.size()==1&&!v[0].alive&&v[0].binding==11);
    auto respawn=p;respawn.binding=12;respawn.incarnation=2;respawn.x=50;
    players.update({respawn},1,1.3);
    v=players.visible("marsh",1.3);
    CHECK(v.size()==1&&v[0].alive&&v[0].x==50&&v[0].binding==12);
    players.update({dead},1,1.4);
    v=players.visible("marsh",1.4);
    CHECK(v.size()==1&&v[0].alive&&v[0].binding==12);
    players.update({},1,1.5);
    CHECK(players.visible("marsh",1.5).empty());
    players.update({p},1,3.2);
    CHECK(players.visible("marsh",3.2).empty());
    respawn.binding=13;respawn.incarnation=3;respawn.level="cordon";
    players.update({respawn},1,3.3);
    CHECK(players.visible("marsh",3.3).empty());
    CHECK(players.visible("cordon",3.3)[0].binding==13);
    players.clear();p.binding=1;players.update({p},1,4.);
    CHECK(players.visible("marsh",4.)[0].binding==1);
    // A long-lived peer must survive other guests churning through the
    // history capacity. Put the newcomer first to exercise atomic protection.
    csce::Players long_session;
    auto first=p;first.id=2;first.binding=1;first.incarnation=1;first.level="marsh";
    auto second=first;second.id=3;second.binding=2;
    long_session.update({first,second},1,1.);
    for(unsigned id=4;id<600;++id){
        auto newcomer=first;newcomer.id=id;newcomer.binding=id;
        const double now=1.+id*.1;
        long_session.update({newcomer,first,second},1,now);
        CHECK(long_session.visible("marsh",now).size()==3);
    }
    auto changed=first;changed.binding=601;changed.incarnation=2;
    auto outdated=second;outdated.binding=1;
    long_session.update({changed,outdated},1,60.95);
    // Reject the whole frame. The first update must not leak into history.
    long_session.update({first,second},1,60.96);
    auto stable=long_session.visible("marsh",60.96);
    CHECK(stable.size()==2&&stable[0].binding==1&&stable[1].binding==2);
    auto third=first;third.id=601;third.binding=602;
    long_session.update({first,second,third},1,60.97);
    CHECK(long_session.visible("marsh",60.97).size()==3);
    auto duplicate=first;duplicate.x=42;
    long_session.update({first,duplicate,second},1,61.);
    CHECK(long_session.visible("marsh",61.).size()==3);
    std::cout<<"PASS lifecycle ordering, respawn, absence, timeout and session reset\n";
}
