#include "../src/cst_unified_alife.hpp"
#include <cassert>
#include <iostream>
using namespace cst_unified;
int main(){
    Stream s("A",8,5);const auto t=Clock::now();
    Observation npc{"npc:stalker:one","npc","stalker","one","marsh",0,1,1,1,0,0,1,"site","team"};
    Observation group{"squad:group:team","squad","group","team","marsh",0,1,1,1,1,0,1};
    s.ingest(1,"marsh",12,34,true,{npc,group},t);
    assert(s.squad_info()=="SQUADINFO 1 1 1 1 marsh 1 1 1 1 0 0 1");
    assert(s.squad_page(1,1,0,32).find("A2 team group marsh 1 1 1 1 1 1 1 aligned")!=std::string::npos);
    assert(s.squad_members(1,1,2,0,32).find("A2 0 1 1 aligned | A1 npc one marsh 1 1 1 1")!=std::string::npos);
    assert(s.squad_members(1,1,2,1,32).find("A2 1 0 1 aligned")!=std::string::npos);
    assert(s.squad_page(1,1,0,33)=="ERR squad_page");
    assert(s.squad_members(1,1,2,2,1)=="ERR squad_page");
    assert(s.squad_members(1,1,99,0,1)=="ERR squad_unknown");
    group.members=2;s.ingest(1,"marsh",12,34,true,{npc,group},t);
    assert(s.squad_info()=="SQUADINFO 1 1 2 1 marsh 1 1 1 0 1 0 1");
    assert(s.squad_members(1,1,2,0,32)=="ERR squad_revision");
    group.members=1;s.ingest(1,"marsh",12,34,false,{npc,group},t);
    assert(s.squad_members(1,3,2,0,32).find("partial")!=std::string::npos);
    auto other=group;other.key="squad:other:team";other.section="other";
    s.ingest(1,"marsh",12,34,true,{npc,group,other},t);
    assert(s.squad_members(1,4,2,0,32)=="ERR squad_uncertain");
    s.ingest(1,"marsh",12,34,true,{npc,group},t);
    assert(s.squad_members(1,5,2,0,32).find("aligned")!=std::string::npos);
    s.suspend();assert(s.squad_info()=="ERR squad_unavailable");
    group.map=npc.map="cordon";group.graph=npc.graph=2;group.online=npc.online=0;
    s.ingest(1,"cordon",12,34,true,{npc,group},t+std::chrono::seconds(1));
    assert(s.squad_members(1,7,2,0,32).find("A1 npc one cordon 2 1 0 1")!=std::string::npos);
    npc.map="marsh";s.ingest(1,"cordon",12,34,true,{npc,group},t+std::chrono::seconds(2));
    assert(s.squad_members(1,8,2,0,32)=="ERR squad_uncertain");
    s.ingest(1,"cordon",12,34,true,{npc},t+std::chrono::seconds(3));
    assert(s.squad_page(1,9,0,32).find("unobserved")!=std::string::npos);
    assert(s.squad_members(1,9,2,0,32)=="ERR squad_uncertain");
    s.expire(2,t+std::chrono::seconds(4));assert(s.squad_info()=="ERR squad_unavailable");
    // Same headcount is not evidence of valid membership when two native
    // names alias across sections or a creature aliases a group name.
    Stream alias("A",8,5);npc.map=group.map="marsh";npc.graph=group.graph=1;
    npc.online=group.online=1;
    auto twin=npc;twin.key="npc:other:one";twin.section="other";
    group.members=2;
    alias.ingest(1,"marsh",12,34,true,{npc,twin,group},t);
    assert(alias.squad_page(1,1,0,32).find("ambiguous")!=std::string::npos);
    assert(alias.shared_page(1,1,0,64).find("site team A")==std::string::npos);
    twin.name="team";twin.key="npc:other:team";twin.squad="-";
    group.members=1;
    alias.ingest(1,"marsh",12,34,true,{npc,twin,group},t);
    assert(alias.squad_page(1,2,0,32).find("ambiguous")!=std::string::npos);
    assert(alias.shared_page(1,2,0,64).find("site team A")==std::string::npos);
    // Territory observations share the existing A epoch and require two
    // complete matching scans. Multiple teams do not imply hostile control.
    Stream territories("A",8,5);
    npc.squad="-";npc.site="base";npc.alive=1;npc.team=1;
    twin=npc;twin.key="npc:stalker:two";twin.name="two";twin.team=2;
    territories.ingest(1,"marsh",12,34,true,{npc},t);
    assert(territories.territory_info()=="TERRITORYINFO 1 1 1 1 marsh uncertain 0 0");
    assert(territories.territory_page(1,1,0,32)=="ERR territory_uncertain");
    territories.ingest(1,"marsh",12,34,true,{npc},t);
    assert(territories.territory_page(1,2,0,32).find("marsh base single_team 1 1 1:1")!=std::string::npos);
    territories.ingest(1,"marsh",12,34,false,{npc,twin},t);
    assert(territories.territory_page(1,3,0,32)=="ERR territory_uncertain");
    assert(territories.territory_sample(1,3,0,32)=="TERRITORYSAMPLE 1 1 3 sampled 0 1 1 | marsh base 2 2 1:1 2:1");
    assert(territories.territory_history(1,0,32)=="TERRITORYEVENTS 1 1 0 0 0");
    territories.ingest(1,"marsh",12,34,true,{npc,twin},t);
    territories.ingest(1,"marsh",12,34,true,{npc,twin},t);
    assert(territories.territory_page(1,5,0,32).find("marsh base multiple_teams 2 2 1:1 2:1")!=std::string::npos);
    assert(territories.territory_history(1,0,32).find("roster_changed 1 2")!=std::string::npos);
    assert(territories.territory_page(1,2,0,32)=="ERR territory_revision");
    territories.ingest(1,"marsh",12,34,true,{},t);
    territories.ingest(1,"marsh",12,34,true,{},t);
    assert(territories.territory_history(1,1,32).find("affiliation_unobserved 2 0")!=std::string::npos);
    territories.suspend();
    assert(territories.territory_info()=="ERR territory_unavailable");
    territories.ingest(2,"cordon",12,34,true,{npc},t);
    assert(territories.territory_history(1,0,32)=="ERR territory_revision");
    // Native faction IDs must not be conflated with engine team numbers.
    Stream factions("A",8,5);npc.native_community=4;npc.native_task=2;npc.team=1;npc.site="base";
    twin=npc;twin.key="npc:stalker:two";twin.name="two";twin.native_community=5;twin.native_task=1;
    factions.ingest(1,"marsh",12,34,true,{npc,twin},t);
    assert(factions.faction_page(1,1,0,32)=="FACTIONPAGE 1 1 1 complete 0 0 2 2 | marsh base 4 1 0 0 1 | marsh base 5 1 0 1 0");
    twin.native_community=-1;twin.native_task=0;
    factions.ingest(1,"marsh",12,34,true,{npc,twin},t);
    assert(factions.faction_page(1,2,0,32)=="FACTIONPAGE 1 1 2 sampled 1 0 1 1 | marsh base 4 1 0 0 1");
    assert(factions.faction_page(1,1,0,32)=="ERR faction_revision");
    factions.suspend();assert(factions.faction_page(1,2,0,32)=="ERR faction_unavailable");
    std::cout<<"PASS shared squads, native faction and task observations, stale queries and authority changes\n";
}
