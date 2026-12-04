#include "../engine/cst_ai_authority.hpp"
#include <cassert>
#include <iostream>
#include <limits>
using namespace cst_ai_authority;
int main(){
    const auto first=current();
    assert(valid(first,1250,100));
    assert(!valid(first,1250,1250)&&!valid(first,1250,1251));
    revoke();assert(!valid(first,1250,100));
    assert(valid(current(),1250,100));
    assert(valid(0,1250,100)); // historical local lab still has its time limit
    assert(!valid(0,1250,1250));
    assert(time_valid(32,0xfffffff0u));
    assert(!time_valid(32,33));
    assert(settled(0,0,0,.4f,0,0)&&!settled(0,0,0,1,0,0));
    assert(route_candidate(0,0,0));
    assert(route_candidate(.2f,0,.2f));
    assert(route_candidate(80,0,0));
    assert(!route_candidate(80.01f,0,0));
    assert(!route_candidate(0,3.01f,0));
    assert(!route_candidate(std::numeric_limits<float>::quiet_NaN(),0,0));
    assert(!route_candidate(0,0,std::numeric_limits<float>::infinity()));
    assert(!destination_changed(42,42)&&destination_changed(42,43));
    const auto route=current();
    assert(valid(route,100+route_lease_ms,2000));
    assert(!valid(route,100+route_lease_ms,2600));
    revoke();
    assert(!valid(route,100+route_lease_ms,150));
    assert(valid(current(),150+hold_lease_ms,151));
    // These new checks remain active in release builds too.
    if(mode(false,true,false,true,true,true)!=Mode::Local||
       mode(true,true,false,true,true,true)!=Mode::Rest||
       mode(true,true,false,false,true,true)!=Mode::Route||
       mode(true,false,true,true,true,true)!=Mode::Visual||
       mode(true,false,false,true,true,true)!=Mode::Local||
       !planner_owned(true,true,false)||!planner_owned(true,false,true)||
       planner_owned(false,true,true)||planner_owned(true,false,false)){
        std::cerr<<"FAIL unified NPC ownership policy\n";return 1;
    }
    std::cout<<"PASS revocable AI grants, continuous navigation and settled position\n";
}
