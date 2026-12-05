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
    if(convergence_gait(false,false,0.f,1)!=2||
       convergence_gait(false,false,.05f,0)!=2||
       convergence_gait(false,false,1.f,3)!=3||
       convergence_gait(false,true,0.f,1)!=0||
       convergence_gait(false,true,1.f,0)!=2||
       convergence_gait(true,true,0.f,1)!=1||
       convergence_gait(false,false,std::numeric_limits<float>::quiet_NaN(),0)!=0){
        std::cerr<<"FAIL stationary host route convergence\n";return 1;
    }
    // Offline authority is scoped to fresh accepted native observations.
    // Repeated/older revisions never extend its lifetime.
    SessionAuthority authority;
    using A=SessionAuthority::Acceptance;
    const auto at=SessionAuthority::Clock::now();
    const auto ms=[](int n){return std::chrono::milliseconds(n);};
    if(authority.allows_offline(1,"marsh",at)||
       authority.accept(0,1,"marsh",at)!=A::Rejected||
       authority.accept(1,0,"marsh",at)!=A::Rejected||
       authority.accept(1,1,"-",at)!=A::Rejected||
       authority.accept(1,1,"marsh",at)!=A::Changed||
       !authority.allows_offline(1,"marsh",at)||
       authority.deadline()!=at+ms(2500)||
       authority.allows_offline(2,"marsh",at)||
       authority.allows_offline(1,"cordon",at)||
       authority.accept(1,1,"marsh",at+ms(2000))!=A::Rejected||
       authority.allows_offline(1,"marsh",at+ms(2501))||
       authority.deadline()!=at+ms(2500)||
       authority.accept(1,2,"marsh",at+ms(2600))!=A::Changed||
       authority.accept(1,3,"marsh",at+ms(2700))!=A::Continued||
       authority.accept(1,2,"marsh",at+ms(2800))!=A::Rejected||
       authority.accept(2,1,"marsh",at+ms(2900))!=A::Changed||
       authority.allows_offline(1,"marsh",at+ms(2900))||
       authority.accept(2,1,"cordon",at+ms(3000))!=A::Changed||
       authority.allows_offline(2,"marsh",at+ms(3000))||
       !authority.clear()||authority.clear()||
       authority.deadline()!=SessionAuthority::Clock::time_point{}||
       authority.allows_offline(2,"cordon",at+ms(3000))){
        std::cerr<<"FAIL shared live/offline session authority\n";return 1;
    }
    std::cout<<"PASS revocable AI grants, continuous navigation and settled position\n";
}
