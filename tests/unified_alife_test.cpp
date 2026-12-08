#include "../src/csce_unified_alife.hpp"
#include <cassert>
#include <iostream>
using namespace csce_unified;
int main(){
    Stream s("A",3,5);
    auto t=Clock::now();
    Observation a{"npc:stalker:one","npc","stalker","one","marsh",0,1,1,1,0,0};
    Observation b{"squad:group:two","squad","group","two","cordon",0,2,0,1,2,0};
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.info()=="UAINFO 1 A 1 1 1 marsh 1 2 2 0 0");
    assert(s.page(1,1,0,1).find("A1 npc")!=std::string::npos);
    assert(s.page(1,1,1,1).find("A2 squad")!=std::string::npos);
    assert(s.page(1,0,0,1)=="ERR ua_revision");
    assert(s.page(1,1,0,129)=="ERR ua_page");
    a.alive=0;s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.history(1,0).find("changed A1")!=std::string::npos);
    s.ingest(1,"marsh",1,2,false,{a},t);
    assert(s.info()=="UAINFO 1 A 1 3 1 marsh 0 1 2 0 0");
    assert(s.history(1,0).find("not_observed")==std::string::npos);
    s.ingest(1,"marsh",1,2,true,{a},t);
    assert(s.history(1,0).find("not_observed")==std::string::npos);
    s.ingest(1,"marsh",1,2,false,{a},t);
    s.ingest(1,"marsh",1,2,true,{a},t);
    assert(s.history(1,0).find("not_observed")==std::string::npos);
    s.ingest(1,"marsh",1,2,true,{a},t);
    assert(s.history(1,0).find("not_observed A2")!=std::string::npos);
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.page(1,8,0,2).find("A3 squad")!=std::string::npos);
    s.ingest(1,"marsh",1,2,true,{a,a,b},t);
    assert(s.info()=="UAINFO 1 A 1 9 1 marsh 0 1 1 1 0");
    s.ingest(1,"marsh",1,2,true,{a,b},t);
    assert(s.page(1,10,0,2).find("A4 npc")!=std::string::npos);
    s.ingest(1,"marsh",9,2,true,{a},t);
    assert(s.page(1,10,0,2)=="ERR ua_revision");
    s.expire(1,t+std::chrono::seconds(6));
    assert(s.page(0,0,0,1)=="ERR ua_unavailable");
    Stream d("D",1,4);
    d.ingest(1,"marsh",0,0,true,{a,b},t);
    assert(d.info()=="UAINFO 1 D 1 1 1 marsh 0 1 1 0 1");
    assert(d.page(1,1,0,1).find("D1 ")!=std::string::npos);
    std::cout<<"PASS catalogue IDs, pagination, completeness, ambiguity, lifecycle, epochs and expiry\n";
}
