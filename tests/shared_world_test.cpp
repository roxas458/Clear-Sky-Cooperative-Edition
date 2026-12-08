#include "../engine/csce_shared_world.hpp"
#include <cassert>
#include <iostream>
int main(){
    using namespace csce_shared;
    Entity h{7,"npc","marsh","team_1",1,2,3,1};
    h.detail={true,0,"stalker","stalker_1","actors\\stalker_nebo\\stalker_nebo_1.ogf",0,.75f,true,2,3,0,0};
    auto g=h;g.id=99;
    auto r=compare({{7,h}},{g});assert(r.matched==1&&r.missing==0&&r.extra==0);
    g.detail.model="actors\\stalker_neutral\\stalker_neutral_1.ogf";
    r=compare({{7,h}},{g});assert(r.models==1&&r.matched==0);
    g=h;g.id=99;g.group="team_2";r=compare({{7,h}},{g});assert(r.groups==1);
    g=h;g.id=99;g.detail.name="other";r=compare({{7,h}},{g});assert(r.missing==1&&r.extra==1);
    g=h;g.id=99;auto dup=g;dup.id=100;dup.detail.model="-";
    r=compare({{7,h}},{g,dup});assert(r.ambiguous==1&&r.matched==0);
    g.alive=0;r=compare({{7,h}},{g});assert(r.matched==1&&r.life==1);
    g=h;g.id=99;g.x=h.x+3;assert(csce_native::follow_goal(g,h));
    g.x=h.x+.5f;assert(!csce_native::follow_goal(g,h));
    g.x=h.x+3;g.detail.flags=4;assert(!csce_native::follow_goal(g,h));
    std::cout<<"PASS shared world coverage, ambiguity, and bounded native goals\n";
}
