#include "../engine/csce_alife_expansion.hpp"
#include <cassert>
#include <iostream>
using namespace csce_exp;
int main(){
    Entity a{7,"mutant","marsh","team_1",1,2,3,1};
    a.detail={true,0,"flesh","flesh_1","monsters\\flesh.ogf",0,.75f,true,2,3,0,0};
    auto b=a;b.id=9;b.x=1.5f;b.detail.health=.5f;
    float target=0;
    assert(matches({{7,a}},{b}).size()==1);
    assert(health_target(b,a,target)&&target==.75f);
    assert(idle_lease(b,a));
    a.detail.speed=.3f;assert(!idle_lease(b,a));a.detail.speed=0;
    a.detail.flags=4;assert(!idle_lease(b,a)&&!health_target(b,a,target));a.detail.flags=0;
    auto dead=a;dead.alive=0;dead.detail.health=0;
    assert(life_event(b,dead)&&!health_target(b,dead,target));
    auto story=b;story.detail.story=1;assert(!life_event(story,dead));
    auto person=b;person.kind="npc";auto dead_person=dead;dead_person.kind="npc";assert(!life_event(person,dead_person));
    assert(matches({{7,a}},{b,b}).empty());
    assert(matches({{7,a},{8,a}},{b}).empty());
    auto moved=a;moved.detail.squad=7;assert(identity(a,moved));
    Roster roster;
    roster.update(1,1,"marsh",{{7,a}});
    assert(roster.alive==1&&roster.events.empty()&&roster.squads.at("team_1/2/3")==1);
    roster.update(1,2,"marsh",{{7,moved}});
    assert(roster.events.back().type=="group_changed");
    roster.update(1,3,"marsh",{{7,dead}});
    assert(roster.dead==1);
    bool found=false;for(auto& e:roster.events)if(e.type=="life_ended")found=true;assert(found);
    roster.update(1,4,"marsh",{});
    assert(roster.events.back().type=="not_observed");
    roster.update(1,5,"marsh",{{7,a}});
    assert(roster.events.back().type=="observed_online");
    roster.update(2,1,"marsh",{{7,a}});
    assert(roster.events.empty());
    std::ostringstream wire;csce_detail::write(wire,a.detail);
    std::istringstream in(wire.str());csce_detail::Detail parsed;
    assert(csce_detail::read(in,parsed)&&csce_detail::equal(parsed,a.detail));
    std::istringstream bad("D 0 flesh flesh_1 monsters\\flesh.ogf 0 1 X 0 0 99 0");
    assert(!csce_detail::read(bad,parsed));
    std::cout<<"PASS: A-Life expansion identity, lease eligibility, health/life policy, roster and extended wire validation\n";
}
