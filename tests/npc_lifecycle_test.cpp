#include "../src/csce_unified_alife.hpp"
#include <cassert>
using namespace csce_unified;
int main(){
    Stream s("A",3,5);
    auto t=Clock::now();
    Observation a{"npc:stalker:one","npc","stalker","one","marsh",0,1,1,1,0,0};
    Observation b{"squad:group:two","squad","group","two","cordon",0,2,0,1,2,0};
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.npc_info()=="NPCINFO 1 1 1 1 marsh 1 1 1 0 0 1 1");
    assert(s.npc_page(1,1,0,64).find("A1 npc stalker one marsh 0 1 1 1 1 0")!=std::string::npos);
    assert(s.npc_history(1,0,64).find("baseline A1")!=std::string::npos);
    a.map="cordon";a.online=0;a.graph=2;
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    auto history=s.npc_history(1,1,64);
    assert(history.find("offline A1")!=std::string::npos&&history.find("map_changed A1")!=std::string::npos);
    assert(s.npc_page(1,1,0,1)=="ERR npc_revision");
    a.alive=0;s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.npc_history(1,0,64).find("death_observed A1")!=std::string::npos);
    s.ingest(1,"marsh",1,2,false,{b},t);
    assert(s.npc_page(1,4,0,1).find(" 0 0 0 0")!=std::string::npos);
    assert(s.npc_history(1,0,64).find("not_observed")==std::string::npos);
    s.ingest(1,"marsh",1,2,true,{b},t);
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.npc_history(1,0,64).find("reobserved A1")!=std::string::npos);
    s.ingest(1,"marsh",1,2,true,{b},t);
    s.ingest(1,"marsh",1,2,true,{b},t);
    assert(s.npc_history(1,0,64).find("not_observed A1")!=std::string::npos);
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.npc_page(1,9,0,1).find("A3 npc")!=std::string::npos);
    s.ingest(1,"marsh",1,2,true,{a,a,b},t);
    assert(s.npc_history(1,0,64).find("ambiguous A3")!=std::string::npos);
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.npc_page(1,11,0,1).find("A4 npc")!=std::string::npos);
    for(unsigned i=0;i<300;++i){a.online=1-a.online;s.ingest(1,"marsh",1,2,true,{a,b},t);}
    assert(s.npc_history(1,0,64)=="ERR npc_history_gap");
    assert(s.npc_history(1,9999,64)=="ERR npc_revision");
    s.expire(1,t+std::chrono::seconds(6));
    assert(s.npc_page(1,11,0,1)=="ERR npc_unavailable");
    s.ingest(2,"cordon",1,2,true,{a},t+std::chrono::seconds(7));
    assert(s.npc_history(1,0,64)=="ERR npc_revision");
}
