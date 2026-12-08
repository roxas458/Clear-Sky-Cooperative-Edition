#include "csce_hud_world.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
    CstHudWorld world;
    world.begin_load();world.finish_load();CHECK(world.ready());
    world.begin_reload();CHECK(world.replication_blocked());
    CHECK(!world.observe_actor(true)); // simulator still running
    world.finish_reload();CHECK(!world.ready()&&world.replication_blocked());
    for(int i=0;i<1000;++i)CHECK(!world.observe_actor(false)&&world.replication_blocked());
    CHECK(world.observe_actor(true));CHECK(world.ready()&&!world.replication_blocked());
    CHECK(!world.observe_actor(true)); // only one release
    world.begin_reload();world.finish_reload();world.begin_reload();
    CHECK(!world.observe_actor(true)&&world.replication_blocked());
    world.finish_reload();CHECK(world.observe_actor(true));
    world.begin_reload();world.finish_reload();world.stop();
    CHECK(!world.observe_actor(true)&&!world.ready()&&world.replication_blocked());
    world.finish_reload();CHECK(!world.observe_actor(true));
    CstHudWorld second;second.begin_load();second.finish_load();
    second.begin_reload();second.finish_reload();CstHudWorld::end_app();
    CHECK(!second.observe_actor(true)&&second.replication_blocked());
    std::cout<<"PASS simulator return, delayed actor, repeated reload and stopped world\n";
}
