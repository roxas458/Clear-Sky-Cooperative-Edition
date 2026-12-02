#include "../src/cst_unified_alife.hpp"
#include <cassert>
#include <iostream>
using namespace cst_unified;
int main(){
    Stream s("A",8,5);const auto t=Clock::now();
    Observation npc{"npc:stalker:one","npc","stalker","one","marsh",0,1,1,1,0,0,1,"site","team"};
    Observation squad{"squad:group:team","squad","group","team","marsh",0,1,1,1,1,0,1};
    s.ingest(1,"marsh",12,34,true,{npc,squad},t);
    assert(s.shared_info()=="ALIFESHARED 1 1 1 1 marsh 1 1 0 0 1 0 2 0 0");
    assert(s.shared_page(1,1,0,64).find("site team A2 1 0")!=std::string::npos);
    assert(s.shared_page(1,1,0,65)=="ERR alife_page");
    s.suspend();
    assert(s.shared_info()=="ERR alife_unavailable");
    assert(s.npc_page(1,1,0,1)=="ERR npc_unavailable");
    s.expire(1,t+std::chrono::seconds(10));
    npc.map=squad.map="cordon";npc.graph=squad.graph=2;npc.online=0;
    s.ingest(1,"cordon",12,34,true,{npc,squad},t+std::chrono::seconds(11));
    assert(s.shared_info()=="ALIFESHARED 1 1 3 1 cordon 1 0 1 0 1 0 2 0 0");
    assert(s.shared_page(1,3,0,64).find("A1 npc")!=std::string::npos);
    assert(s.shared_page(1,1,0,64)=="ERR alife_revision");
    assert(s.npc_history(1,0,64).find("map_changed A1")!=std::string::npos);
    auto other=squad;other.key="squad:other:team";other.section="other";
    s.ingest(1,"cordon",12,34,false,{npc,squad,other},t+std::chrono::seconds(12));
    assert(s.shared_page(1,4,0,64).find("site team - 1 0")!=std::string::npos);
    npc.squad="-";npc.site="other_site";
    s.ingest(1,"cordon",12,34,false,{npc},t+std::chrono::seconds(13));
    assert(s.npc_history(1,0,64).find("squad_changed A1")!=std::string::npos);
    assert(s.shared_info()=="ALIFESHARED 1 1 5 1 cordon 0 0 1 0 0 2 3 0 0");
    s.suspend();
    s.ingest(1,"cordon",12,34,true,{npc},t+std::chrono::seconds(14));
    assert(s.shared_page(1,5,0,64)=="ERR alife_revision");
    assert(s.shared_info().find("ALIFESHARED 1 3 ")==0);
    s.suspend();s.expire(2,t+std::chrono::seconds(15));
    assert(s.shared_info()=="ERR alife_unavailable");
    s.ingest(2,"marsh",12,34,true,{npc},t+std::chrono::seconds(16));
    assert(s.shared_info().find("ALIFESHARED 1 5 ")==0);
    s.suspend();s.expire(2,t+std::chrono::seconds(47));
    assert(s.shared_info()=="ERR alife_unavailable");
    Stream d("D",2,4);d.ingest(1,"marsh",0,0,true,{npc},t);
    assert(d.shared_info()=="ERR alife_unavailable");
    std::cout<<"PASS shared A-Life continuity, suspension, squad links, partial census and authority change\n";
}
