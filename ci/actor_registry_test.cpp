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
    assert(r.observe(1,1,0,1,"marsh",0,t)&&r.current(1,t)->binding==a);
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
    std::cout<<"PASS native observation binding, ID isolation, lifecycle, expiry and capacity\n";
}
