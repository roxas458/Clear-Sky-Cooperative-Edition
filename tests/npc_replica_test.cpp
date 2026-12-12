#include "../engine/csce_npc_replica.hpp"
#include <cassert>
#include <iostream>
using namespace csce_adapter;
using namespace csce_npc;
int main(){
 Replica r; Changes c; Tracks t;
 auto apply=[&](const std::string& data,double now,const std::string& map="marsh") {assert(r.apply(data,map,c));return t.update(r,now);};
 assert(apply("WORLD 1 1 100 unknown | E 1 npc marsh team_1 0 0 0 1 | E 2 mutant other none 0 0 0 1",0));
 assert(t.visible("marsh",0).size()==1&&t.visible("other",0).empty());
 assert(apply("WORLD 2 1 101 unknown | E 1 npc marsh team_1 4 0 0 1",1));
 auto p=t.visible("marsh",1.5).at(0);assert(std::abs(p.entity.x-2.f)<.001f&&p.motion==2);
 assert(std::abs(p.yaw-0.785398f)<.001f);
 assert(t.visible("marsh",2).at(0).motion==0);
 assert(!t.update(r,5));assert(t.visible("marsh",6.1).empty());
 assert(!t.update(r,7));assert(t.visible("marsh",7).empty());
 assert(apply("WORLD 3 1 102 unknown | E 1 npc marsh team_1 100 0 0 1",8));
 assert(t.visible("marsh",8).at(0).entity.x==100);
 assert(apply("WORLD 4 1 103 unknown | E 1 npc marsh team_1 150 0 0 1",9));
 assert(t.visible("marsh",9).at(0).entity.x==150); // large move snaps
 assert(apply("WORLD 5 1 104 unknown | E 1 npc marsh team_1 150 0 0 0",10));assert(t.visible("marsh",10).empty());
 assert(apply("WORLD 6 1 105 unknown | E 1 mutant marsh none 5 0 0 1",11));p=t.visible("marsh",11).at(0);
 assert(p.entity.kind=="mutant");
 assert(suppressed(p,{{1,"npc","marsh","local",100,0,0,1}}));
 assert(suppressed(p,{{8,"mutant","marsh","local",7,0,0,1}}));
 assert(!suppressed(p,{{8,"npc","marsh","local",7,0,0,1},{1,"mutant","other","local",5,0,0,1}}));
 assert(apply("WORLD 7 2 106 unknown | E 1 mutant marsh none 1 0 0 1",12));assert(t.visible("marsh",12).at(0).entity.x==1);
 assert(!r.apply("WORLD 8 2 107 unknown | E 1 npc marsh none 0 0 0 1 | E 1 mutant other none 0 0 0 1","marsh",c));
 assert(apply("WORLD 8 2 107 unknown",13));assert(t.visible("marsh",13).empty());
 assert(apply("WORLD 9 2 108 unknown | E 3 mutant other none 2 0 0 1",14,"other"));assert(t.visible("marsh",14).empty());assert(t.visible("other",14).size()==1);
 assert(!apply("WORLD 10 0 0 unknown",15,"other"));assert(t.visible("other",15).empty());
 t.clear(); assert(t.visible("other",15).empty());
 const std::string desc=" 0 0 1 D 0 stalker guide - 0 1 X 0 0 0 0 U ";
 assert(apply("WORLD 11 2 109 unknown | E 7 npc marsh team_1 0"+desc+"4",16));
 assert(apply("WORLD 12 2 110 unknown | E 7 npc marsh team_1 4"+desc+"4",17));
 assert(t.visible("marsh",17.5).at(0).entity.x==2.f);
 assert(apply("WORLD 13 2 111 unknown | E 7 npc marsh team_1 6"+desc+"5",18));
 assert(t.visible("marsh",18).at(0).entity.x==6.f);
 assert(apply("WORLD 14 2 112 unknown | E 7 npc marsh team_1 7 0 0 1",19));
 assert(t.visible("marsh",19).at(0).entity.x==7.f);
 std::cout<<"PASS NPC interpolation, expiration, identity, removal and suppression\n";
}
