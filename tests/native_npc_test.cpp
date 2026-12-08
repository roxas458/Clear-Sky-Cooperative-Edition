#include "../engine/csce_native_npc.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace csce_native;
int main(){
    Entity host{7,"npc","marsh","team_1",2,0,0,1};
    host.detail={true,101,"stalker","guide","actors\\stalker_nebo\\stalker_nebo_1.ogf",0,.75f};
    auto local=host;local.id=99;local.x=0;
    auto matches=match({{7,host}},{local});
    assert(matches.size()==1&&matches[0].host_id==7&&matches[0].local_id==99);
    Step p;
    assert(step(local,host,p)&&std::abs(p.x-.8f)<.001f&&p.y==0&&p.z==0);
    local.x=1.8f;assert(!step(local,host,p)); // deadband
    local.x=-5;assert(!step(local,host,p)); // excessive divergence
    local.x=0;local.y=1;assert(!step(local,host,p)); // vertical mismatch
    local.y=0;local.alive=0;assert(!step(local,host,p));
    assert(match({{7,host}},{local}).empty());
    local.alive=1;
    auto duplicate=local;duplicate.id=100;
    assert(match({{7,host}},{local,duplicate}).empty());
    duplicate=host;duplicate.id=8;
    assert(match({{7,host},{8,duplicate}},{local}).empty());
    duplicate=local;duplicate.id=7;duplicate.detail.story=102;
    assert(!identity(host,duplicate));
    assert(match({{7,host}},{duplicate}).empty());
    duplicate=local;duplicate.level="cordon";assert(!identity(host,duplicate));
    duplicate=local;duplicate.group="team_2";assert(!identity(host,duplicate));
    duplicate=local;duplicate.detail.model="actors\\stalker_neutral\\stalker_neutral_1.ogf";assert(!identity(host,duplicate));
    duplicate=local;duplicate.detail.model="-";assert(!identity(host,duplicate));
    duplicate=local;duplicate.detail.present=false;assert(!identity(host,duplicate));
    host.detail.story=0;local.detail.story=0;
    assert(identity(host,local));local.detail.name="other";assert(!identity(host,local));
    host.kind="mutant";local=host;local.id=99;local.x=1;
    assert(match({{7,host}},{local}).size()==1&&step(local,host,p));
    host.detail.extended=true;host.detail.speed=1.f;local=host;local.x+=12.f;
    assert(follow_goal(local,host));local.detail.flags=4;assert(!follow_goal(local,host));
    local.detail.flags=0;host.detail.story=1;assert(!follow_goal(local,host));
    host.detail.story=0;local.y+=4;assert(!follow_goal(local,host));
    local.y=host.y;local.x+=80;assert(!follow_goal(local,host));
    local.x=host.x+40;host.detail.speed=0.f;assert(follow_goal(local,host));
    Gate gate;
    assert(!gate.accept(1,0,"marsh"));
    assert(!gate.accept(1,10,"-"));
    assert(gate.accept(1,10,"marsh"));
    assert(!gate.accept(1,10,"marsh")&&!gate.accept(1,9,"marsh"));
    assert(gate.accept(1,11,"marsh"));
    assert(gate.accept(2,1,"marsh"));
    assert(gate.accept(2,1,"cordon"));
    assert(!gate.accept(0,0,"cordon"));
    assert(gate.accept(2,1,"cordon"));
    gate.clear();assert(gate.accept(2,1,"cordon"));
    std::cout<<"PASS: native NPC match uniqueness, bounded correction, mutant support and revision gating\n";
}
