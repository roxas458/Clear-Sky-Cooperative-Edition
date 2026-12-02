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
    std::cout<<"PASS shared squad roster consistency and cross-map identity\n";
}
