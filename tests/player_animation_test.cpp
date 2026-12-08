#include "../src/csce_player_animation.hpp"
#include <cassert>
#include <cstring>
#include <limits>
#include <iostream>
using namespace csce_player_anim;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
int main(){
    Movement m;
    CHECK(m.update(4,0,0,1)==Gait::crouch_idle);
    CHECK(m.update(4,.02f,0,1.02)==Gait::crouch_walk);
    CHECK(m.update(4,.02f,0,1.10)==Gait::crouch_walk);
    CHECK(m.update(4,.02f,0,1.21)==Gait::crouch_idle);
    CHECK(m.update(4,.04f,0,1.23)==Gait::crouch_walk);
    CHECK(m.update(3,.09f,0,1.25)==Gait::sprint);
    CHECK(m.update(0,.14f,0,1.27)==Gait::sprint);
    CHECK(m.update(0,.14f,0,1.46)==Gait::idle);
    CHECK(m.update(2,.14f,0,1.46)==Gait::idle);
    CHECK(m.update(2,.14f,0,1.40)==Gait::idle);
    CHECK(m.update(2,.20f,0,1.48)==Gait::run);
    CHECK(m.update(2,.20f,0,1.68)==Gait::idle);
    CHECK(m.update(2,.26f,0,1.70)==Gait::run);
    CHECK(m.update(0,100,0,1.72)==Gait::idle);
    CHECK(m.update(2,std::numeric_limits<float>::quiet_NaN(),0,1.74)==Gait::idle);
    m.clear();CHECK(m.update(1,0,0,2)==Gait::walk);
    CHECK(select(Gait::walk,2,1)==Cycle::jump);
    CHECK(select(Gait::run,2,2)==Cycle::jump);
    CHECK(select(Gait::run,3,2)==Cycle::air);
    CHECK(select(Gait::idle,6,0)==Cycle::air);
    CHECK(select(Gait::run,4,2)==Cycle::landing);
    CHECK(select(Gait::idle,5,0)==Cycle::climb_idle);
    CHECK(select(Gait::idle,5,1)==Cycle::climb_move);
    CHECK(select(Gait::crouch_walk,1,4)==Cycle::crouch_walk);
    CHECK(std::strcmp(candidates(Cycle::crouch_walk)[0],"cr_walk_fwd_0")==0);
    CHECK(std::strcmp(candidates(Cycle::sprint)[0],"norm_escape_00")==0);
    CHECK(std::strcmp(candidates(Cycle::sprint)[1],"norm_run_fwd_0")==0);
    std::cout<<"PASS buffered player gait and phase selection\n";
}
