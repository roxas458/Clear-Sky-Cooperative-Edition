#include "../src/cst_actor_registry.hpp"
#include <cassert>
#include <iostream>
using namespace cst_actor_registry;
int main(){
    Registry r;const auto t=Clock::now();
    assert(!r.observe(1,1,65535,1,"marsh",1,t));
    assert(!r.observe(1,1,0,0,"marsh",1,t));
    assert(r.observe(1,1,0,1,"marsh",1,t));
    assert(r.observe(2,2,0,1,"marsh",1,t)); // same native ID on two engines
    const auto a=r.current(1,t)->binding,b=r.current(2,t)->binding;
    assert(a!=b);
    assert(r.observe(1,1,0,1,"marsh",0,t)&&r.current(1,t)->binding!=a);
    const auto dead=r.current(1,t)->binding;
    assert(r.lifecycle(t).find("marsh dead")!=std::string::npos);
    assert(r.observe(1,1,0,1,"marsh",0,t)&&r.current(1,t)->binding==dead);
    assert(r.observe(1,1,0,2,"marsh",1,t)&&r.current(1,t)->binding!=a);
    const auto c=r.current(1,t)->binding;
    assert(!r.observe(1,1,0,1,"marsh",1,t));
    assert(r.observe(1,1,0,2,"cordon",1,t)&&r.current(1,t)->binding!=c);
    assert(r.current(2,t+std::chrono::seconds(4))==nullptr);
    assert(r.snapshot(t+std::chrono::seconds(4))=="ACTORREAD 1 0");
    r.remove(2);assert(!r.current(2,t));
    assert(r.observe(3,2,0,1,"marsh",1,t)&&r.current(3,t)->binding!=b);
    assert(r.observe(4,4,0,1,"marsh",1,t));
    assert(r.observe(5,5,0,1,"marsh",1,t));
    assert(!r.observe(6,6,0,1,"marsh",1,t));
    r.remove(1);assert(r.observe(6,6,0,1,"marsh",1,t));
    Registry life;
    assert(life.observe(1,7,5,8,"marsh",1,t));
    const auto original=life.current(1,t)->binding;
    life.hide(1);
    assert(!life.current(1,t)&&life.snapshot(t)=="ACTORREAD 1 0");
    assert(life.lifecycle(t)=="ACTORLIFE 1 1 | 1 7 "+std::to_string(original)+" 5 8 marsh hidden");
    assert(!life.observe(1,7,5,7,"marsh",1,t));
    assert(!life.observe(1,7,6,8,"marsh",1,t));
    assert(!life.observe(1,8,5,8,"marsh",1,t));
    assert(life.observe(1,7,5,8,"marsh",1,t));
    const auto reloaded=life.current(1,t)->binding;
    assert(reloaded!=original);
    const auto later=t+std::chrono::seconds(4);
    assert(!life.current(1,later)&&life.lifecycle(later).find("marsh stale")!=std::string::npos);
    assert(life.observe(1,7,5,8,"marsh",1,later));
    const auto recovered=life.current(1,later)->binding;
    assert(recovered!=reloaded);
    assert(!life.observe(1,7,5,8,"marsh",1,t));
    assert(life.observe(1,7,5,8,"marsh",0,later));
    const auto died=life.current(1,later)->binding;
    assert(died!=recovered);
    assert(life.observe(1,7,5,8,"marsh",1,later));
    assert(life.current(1,later)->binding!=died);
    const auto prior=life.current(1,later)->binding;
    life.remove(1);
    assert(life.observe(2,7,0,1,"marsh",1,later));
    assert(life.current(2,later)->participant==7&&life.current(2,later)->binding!=prior);
    std::cout<<"PASS actor lifecycle: map, hide, expiry, death, recovery and reconnect\n";
}
