#include "../src/csce_object_reservation.hpp"
#include <cassert>
#include <iostream>
using namespace csce_objects;
int main(){
    Reservations r;const auto t=Clock::now();
    csce_dynamic::World w;w.map="marsh";w.complete=true;w.cycle="clear";w.factor=10;
    w.rows={{1,"ground","bread","bread01",0,1,0,0,0,1,1,0,0},
            {2,"artefact","af_test","af01",0,2,0,0,0,1,1,0,0},
            {3,"ground","bread","quest_item",1,1,0,0,0,1,1,0,0}};
    auto reserve=[&](unsigned p,uint64_t rev,unsigned id,float x=0){return r.reserve(p,1,"marsh",rev,id,x,0,0,true,t);};
    r.observe(1,1,w,t);assert(reserve(2,1,1)=="ERR object_uncertain");
    r.observe(1,2,w,t);
    assert(r.info(1,"marsh",t)=="OBJECTINFO 1 2 marsh 2 0");
    assert(reserve(2,1,1)=="ERR object_revision");
    assert(reserve(2,2,3)=="ERR object_uncertain");
    assert(reserve(2,2,1,20)=="ERR object_not_nearby");
    assert(reserve(2,2,1)=="OBJECTLEASE 1 1 1 bread");
    assert(reserve(3,2,1)=="ERR object_reserved");
    assert(reserve(2,2,2)=="ERR object_pending");
    assert(r.cancel(3,1,t)=="ERR object_lease");
    r.observe(1,3,w,t);assert(reserve(3,3,1)=="ERR object_reserved");
    assert(r.cancel(2,1,t)=="OK OBJECTCANCEL");
    assert(r.cancel(2,1,t)=="ERR object_lease");
    assert(reserve(3,3,1)=="OBJECTLEASE 1 2 1 bread");
    r.leave(3);assert(reserve(2,3,1)=="OBJECTLEASE 1 3 1 bread");
    w.rows.erase(w.rows.begin());r.observe(1,4,w,t);
    assert(r.cancel(2,3,t)=="ERR object_lease");
    w.complete=false;r.observe(1,5,w,t);assert(r.info(1,"marsh",t)=="ERR object_unavailable");
    w.complete=true;r.observe(1,6,w,t);r.observe(1,7,w,t);
    assert(reserve(2,7,2)=="OBJECTLEASE 1 4 2 af_test");
    r.expire(t+std::chrono::seconds(6));assert(r.info(1,"marsh",t+std::chrono::seconds(6))=="ERR object_unavailable");
    r.observe(1,8,w,t);r.observe(1,9,w,t);
    assert(reserve(3,9,2)=="OBJECTLEASE 1 5 2 af_test");
    r.clear();assert(r.cancel(3,5,t)=="ERR object_lease");
    // Clear invalidates the baseline, not the monotonic server revision.
    r.observe(1,8,w,t);r.observe(1,9,w,t);
    assert(r.info(1,"marsh",t)=="ERR object_unavailable");
    auto alias=w.rows.front();alias.id=20;alias.section="other";
    w.rows.push_back(alias);
    r.observe(1,10,w,t);r.observe(1,11,w,t);
    assert(reserve(2,11,2)=="ERR object_uncertain");
    w.rows.pop_back();r.observe(1,12,w,t);r.observe(1,13,w,t);
    assert(reserve(2,13,2).rfind("OBJECTLEASE",0)==0);
    r.observe(1,12,w,t);
    assert(reserve(3,13,2)=="ERR object_reserved");
    std::cout<<"PASS exclusive provisional object leases, aliases, revision and expiry\n";
}
