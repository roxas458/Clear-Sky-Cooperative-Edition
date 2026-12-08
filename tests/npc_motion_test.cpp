#include "csce_npc_motion.hpp"
#include <iostream>
#include <limits>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
using namespace csce_npc_motion;
int main(){
    CHECK(reached(0,0,0,true));
    CHECK(reached(.11f,0,0,true));
    CHECK(!reached(.13f,0,0,true));
    CHECK(reached(.21f,0,0,false));
    CHECK(reached(.23f,0,0,false));
    CHECK(!reached(.25f,0,0,false));
    CHECK(!reached(.3f,.3f,0,false));
    CHECK(!reached(0,.4f,0,true));
    CHECK(path_settled(.11f,0,0));
    CHECK(!path_settled(.14f,0,0));
    CHECK(retain_goal(true,true,true,.05f,0,0));
    CHECK(!retain_goal(true,true,true,.11f,0,0));
    CHECK(!retain_goal(false,true,true,0,0,0));
    CHECK(!retain_goal(true,false,true,0,0,0));
    CHECK(!retain_goal(true,true,false,0,0,0));
    CHECK(!retain_goal(true,true,true,.08f,.08f,0));
    const auto nan=std::numeric_limits<float>::quiet_NaN();
    CHECK(!reached(nan,0,0,false));
    CHECK(!retain_goal(true,true,true,nan,0,0));
    bool moving=false;
    for(float error:{.18f,.22f,.17f,.23f,.16f}){
        moving=!reached(error,0,0,moving);CHECK(!moving);
    }
    moving=!reached(.40f,0,0,moving);CHECK(moving);
    for(float error:{.22f,.18f,.13f}){
        moving=!reached(error,0,0,moving);CHECK(moving);
    }
    moving=!reached(.10f,0,0,moving);CHECK(!moving);
    std::cout<<"PASS NPC route hysteresis and checked goal retention\n";
}
