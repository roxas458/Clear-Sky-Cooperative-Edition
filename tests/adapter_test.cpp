#include "../engine/csce_world_adapter.hpp"
#include <cassert>
#include <iostream>
int main(){using namespace csce_adapter;
 Entity e{1,"npc","marsh","team_1",1,2,3,1};
 auto batch=capture("marsh",1234567890123ULL,{e,e,{2,"mutant","other","team_2",1,2,3,1}});
 assert(batch=="WBEGIN\nWMETA 1234567890123 unknown\nWENTITY 1 npc marsh team_1 1 2 3 1\nWCOMMIT");
 std::vector<Entity> entities;for(unsigned i=1;i<=limit;++i){e.id=i;entities.push_back(e);}assert(!capture("marsh",1,entities).empty()); e.id=limit+1;entities.push_back(e);assert(capture("marsh",1,entities).empty());
 Replica r;Changes c;
 assert(r.apply("WORLD 1 1 100 unknown | E 1 npc marsh team_1 1 2 3 1 | E 2 mutant other none 0 0 0 1","marsh",c)&&c.added==1&&r.records.size()==1);
 assert(r.apply("WORLD 2 1 100 unknown | E 1 npc marsh team_1 2 2 3 0","marsh",c)&&c.updated==1);
 assert(!r.apply("WORLD 1 1 100 unknown","marsh",c)&&r.records.size()==1);
 assert(!r.apply("WORLD 3 1 100 unknown | E 1 npc marsh team_1 nan 2 3 1","marsh",c)&&r.records.size()==1);
 const auto* original=&r.records.at(1);
 assert(r.apply("WORLD 2 1 100 unknown | E 1 npc marsh team_1 2 2 3 0","marsh",c));
 assert(original==&r.records.at(1)&&!c.added&&!c.updated&&!c.removed);
 assert(!r.apply("WORLD 2 1 100 unknown | E 1 npc marsh team_1 2 2 3 1","marsh",c));
 assert(!r.records.at(1).alive);
 assert(r.apply("WORLD 3 1 100 unknown","marsh",c)&&c.removed==1);
 assert(r.apply("WORLD 4 2 100 unknown | E 1 npc marsh team_1 1 2 3 1","marsh",c)&&c.added==1);
 assert(r.apply("WORLD 4 2 100 unknown | E 1 npc marsh team_1 1 2 3 1","other",c)&&c.removed==1);
 r.clear();assert(r.owner==0&&r.records.empty());std::cout<<"PASS adapter capture and replica\n";
}
