#include "../engine/csce_npc_replica.hpp"
#include "../src/world_state.hpp"
#include <cassert>
#include <iostream>
using namespace csce_adapter;
using namespace csce_npc;
int main(){
    Entity a{7,"npc","marsh","team_1",1,2,3,1};
    a.detail={true,101,"stalker","guide","actors\\stalker_nebo\\stalker_nebo_1.ogf",1.25f,.75f};
    assert(csce_detail::valid(a.detail));
    assert(csce_detail::normalize_model("Actors/Stalker_Nebo/Stalker_Nebo_1")==a.detail.model);
    assert(!csce_detail::model_path("actors\\..\\bad.ogf"));
    assert(!csce_detail::model_path("weapons\\bad.ogf"));
    auto batch=capture("marsh",123,{a});
    assert(batch.find(" D 101 stalker guide actors\\stalker_nebo\\stalker_nebo_1.ogf 1.25 0.75")!=std::string::npos);
    csce::WorldState world;
    std::istringstream lines(batch);std::string line,op;
    while(std::getline(lines,line)){std::istringstream in(line);in>>op;assert(world.command(1,1,op,in).rfind("OK ",0)==0);}
    std::istringstream empty("");
    auto wire=world.command(2,1,"WORLD",empty);
    Replica r;Changes changes;Tracks tracks;
    assert(r.apply(wire,"marsh",changes)&&changes.added==1);
    assert(r.records.at(7).detail.story==101);
    assert(r.records.at(7).detail.health==.75f);
    assert(tracks.update(r,0));
    auto pose=tracks.visible("marsh",0).at(0);
    assert(pose.yaw==1.25f);
    auto local=a;local.id=99;local.x=100;
    assert(suppressed(pose,{local})); // same story ID despite different runtime ID
    local=a;local.detail.story=102;local.x=100;
    assert(!suppressed(pose,{local})); // same runtime ID alone is NOT identity
    local.x=2;assert(suppressed(pose,{local})); // conservative nearby same-section suppression
    local.detail.section="different";assert(!suppressed(pose,{local}));
    auto moved=a;moved.x=3;moved.detail.yaw=2.25f;moved.detail.health=.5f;
    assert(r.apply("WORLD 2 1 124 clear | E 7 npc marsh team_1 3 2 3 1 D 101 stalker guide actors\\stalker_nebo\\stalker_nebo_1.ogf 2.25 0.5","marsh",changes));
    assert(changes.updated==1&&tracks.update(r,1));
    pose=tracks.visible("marsh",1.5).at(0);
    assert(std::abs(pose.entity.x-2.f)<.001f&&std::abs(pose.yaw-1.75f)<.001f);
    assert(!r.apply("WORLD 3 1 125 clear | E 7 npc marsh team_1 0 0 0 1 D 101 stalker guide actors\\..\\bad.ogf 0 1","marsh",changes));
    assert(r.revision==2&&r.records.at(7).detail.health==.5f);
    assert(r.apply("WORLD 3 1 125 clear | E 7 npc marsh team_1 3 2 3 0 D 101 stalker guide actors\\stalker_nebo\\stalker_nebo_1.ogf 2.25 0","marsh",changes));
    assert(tracks.update(r,2)&&tracks.visible("marsh",2).empty());
    assert(r.apply("WORLD 4 0 0 unknown","marsh",changes));
    assert(!tracks.update(r,3)&&tracks.visible("marsh",3).empty());
    // Max-size batch is bounded; older format remains interoperable.
    std::vector<Entity> many;
    for(unsigned i=1;i<=limit;++i){auto e=a;e.id=i;e.detail.name="npc_"+std::to_string(i);many.push_back(e);}
    assert(!capture("marsh",123,many).empty());
    many.push_back(a);many.back().id=limit+1;assert(capture("marsh",123,many).empty());
    std::cout<<"PASS: Living Zone detailed wire, identity, model whitelist, orientation, interpolation, death and capacity\n";
}
