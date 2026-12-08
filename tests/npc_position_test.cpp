#include "csce_ai_authority.hpp"
#include <iostream>
#include <limits>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
using namespace csce_ai_authority;
int main(){
    CHECK(!route_catchup(3.99f,0,0,false));
    CHECK(route_catchup(4,0,0,false));
    CHECK(route_catchup(-4,0,0,false));
    CHECK(route_catchup(0,0,4,false));
    CHECK(route_catchup(2,0,0,true));
    CHECK(!route_catchup(1.99f,0,0,true));
    CHECK(!route_catchup(42,1.51f,0,true));
    CHECK(!route_catchup(42,-1.51f,0,false));
    const auto nan=std::numeric_limits<float>::quiet_NaN();
    CHECK(!route_catchup(nan,0,0,true));
    CHECK(!route_catchup(std::numeric_limits<float>::infinity(),0,0,true));
    bool running=false;
    for(float error:{3.9f,3.8f,3.99f}){running=route_catchup(error,0,0,running);CHECK(!running);}
    running=route_catchup(4.1f,0,0,running);CHECK(running);
    for(float error:{3.9f,3.f,2.1f,2.f}){running=route_catchup(error,0,0,running);CHECK(running);}
    running=route_catchup(1.9f,0,0,running);CHECK(!running);
    running=route_catchup(2.1f,0,0,running);CHECK(!running);
    // Same-cell jitter remains ignored. A cell boundary is not jitter.
    CHECK(!detail_goal_changed(true,true,.05f,0,0));
    CHECK(detail_goal_changed(false,true,.05f,0,0));
    CHECK(detail_goal_changed(true,false,.05f,0,0));
    CHECK(detail_goal_changed(true,true,.11f,0,0));
    CHECK(detail_goal_changed(true,true,nan,0,0));
    CHECK(route_candidate(42,0,0)&&!route_candidate(81,0,0));
    CHECK(!route_candidate(5,3.1f,0));
    std::cout<<"PASS NPC catch-up hysteresis, graph-boundary detail goals and existing route limits\n";
}
