#include "cst_finite_replay.hpp"
#include <iostream>
using namespace cst_rest_animation;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
int main(){
    FiniteReplay r;
    CHECK(r.observe("sit_0_idle_3",800,true));r.finish();
    CHECK(r.blocked());
    CHECK(!r.observe("sit_0_idle_3",940,true));
    CHECK(!r.observe("sit_0_idle_3",100,true));CHECK(r.blocked());
    CHECK(!r.observe("sit_0_idle_3",100,true));CHECK(r.blocked());
    CHECK(!r.observe("sit_0_idle_3",950,true));CHECK(r.blocked());
    CHECK(!r.observe("sit_0_idle_3",110,true));CHECK(r.blocked());
    CHECK(r.observe("sit_0_idle_3",150,true));CHECK(!r.blocked());
    CHECK(!r.observe("sit_0_idle_3",850,true));
    CHECK(!r.observe("sit_0_idle_3",140,true));
    CHECK(r.observe("sit_0_idle_3",180,true));CHECK(!r.blocked());
    r.finish();CHECK(!r.observe("sit_0_idle_3",1000,true));CHECK(r.blocked());
    CHECK(r.observe("sit_2_idle_1",400,true));CHECK(!r.blocked());
    r.finish();CHECK(!r.observe("sit_2_idle_1",100,true));CHECK(r.blocked());
    CHECK(!r.observe("sit_2_idle_1",110,true));CHECK(r.blocked());
    CHECK(!r.observe("sit_2_idle_1",1000,false));CHECK(!r.blocked());
    CHECK(r.observe("sit_2_idle_1",800,true));r.finish();
    CHECK(!r.observe("sit_2_idle_1",220,true));
    CHECK(!r.observe("sit_2_idle_1",180,true));
    CHECK(r.observe("sit_2_idle_1",200,true));
    r.finish();r.clear();CHECK(!r.blocked());
    CHECK(r.observe("sit_2_idle_1",200,true));
    std::cout<<"PASS finite NPC occurrence confirmation and replay protection\n";
}
