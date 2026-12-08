#include "../src/csce_combat_journal.hpp"
#include <cassert>
#include <iostream>
using namespace csce_combat;
struct Entity {
    std::string kind="npc",level="marsh",group="team_1";
    unsigned alive=1;
    csce_detail::Detail detail{true,0,"stalker","ordinary","actors\\stalker.ogf",0,.75f};
};
int main(){
    Journal j;const auto now=Clock::now();Entity a;a.detail.extended=true;
    std::map<unsigned,Entity> rows{{7,a}};
    j.observe(1,"marsh",rows,now);
    assert(j.info()=="COMBATINFO 1 1 1 1 marsh 1 0 0");
    csce_combat_view::View view;
    assert(csce_combat_view::decode(j.recent(),view)&&view.rows.empty()&&view.last==0);
    rows[7].detail.health=.5f;j.observe(1,"marsh",rows,now);
    assert(j.page(1,2,0,16).find("health_changed 7 npc stalker ordinary 750 500 1 1")!=std::string::npos);
    j.observe(1,"marsh",rows,now);
    assert(j.info()=="COMBATINFO 1 1 3 1 marsh 1 1 1");
    assert(j.page(1,2,0,16)=="ERR combat_revision");
    rows[7].alive=0;rows[7].detail.health=0;j.observe(1,"marsh",rows,now);
    assert(j.page(1,4,1,16).find("life_ended")!=std::string::npos);
    rows.clear();j.observe(1,"marsh",rows,now);
    rows[7]=a;j.observe(1,"marsh",rows,now); // no inferred event on reappearance
    assert(j.info()=="COMBATINFO 1 1 6 1 marsh 1 2 2");
    rows[8]=a;rows[7].detail.health=.25f;j.observe(1,"marsh",rows,now);
    rows.erase(8);j.observe(1,"marsh",rows,now);
    assert(j.info()=="COMBATINFO 1 1 8 1 marsh 1 2 2");
    for(unsigned i=0;i<70;++i){
        rows[7].detail.health=i%2?.2f:.4f;j.observe(1,"marsh",rows,now);
    }
    assert(j.page(1,78,0,16)=="ERR combat_gap");
    assert(csce_combat_view::decode(j.recent(),view)&&view.rows.size()==4&&view.last==72);
    assert(view.rows.front().seq==69&&view.rows.back().seq==72);
    const auto good=j.recent();
    assert(!csce_combat_view::decode(good+" trailing",view));
    assert(!csce_combat_view::decode("COMBATRECENT 1 1 2 1 marsh 1 1 | 2 2 health_changed 7 npc stalker ordinary 750 500 1 1",view));
    assert(!csce_combat_view::decode("COMBATRECENT 1 1 2 1 marsh 1 1 | 1 2 health_changed 7 npc stalker ordinary 750 1500 1 1",view));
    assert(!csce_combat_view::decode("COMBATRECENT 1 1 2 1 marsh 1 1 | 1 2 health_changed 7 npc stalker ordinary 750 750 1 1",view));
    assert(!csce_combat_view::decode("COMBATRECENT 1 1 2 1 marsh 1 1 | 1 2 life_ended 7 npc stalker ordinary 750 0 0 0",view));
    assert(!csce_combat_view::decode("COMBATRECENT 1 1 2 1 marsh 5 0",view));
    assert(!csce_combat_view::decode("COMBATRECENT 1 1 2 -1 marsh 0 0",view));
    assert(view.last==72&&view.rows.size()==4); // failed decode is atomic
    assert(j.page(1,78,72,17)=="ERR combat_page");
    j.expire(1,"cordon",now);assert(j.info()=="ERR combat_unavailable"&&j.recent()=="ERR combat_unavailable");
    rows[7].level="cordon";j.observe(1,"cordon",rows,now);
    assert(j.info()=="COMBATINFO 1 3 1 1 cordon 1 0 0");
    j.expire(1,"cordon",now+std::chrono::seconds(6));assert(j.info()=="ERR combat_unavailable");
    std::cout<<"PASS bounded host-observed game-state transitions and invalidation\n";
}
