#include "csce_hud_world.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
    CstHudWorld recycled;
    CHECK(recycled.replication_blocked());
    recycled.begin_load();recycled.finish_load();
    recycled.begin_reload(41);recycled.finish_reload();
    CHECK(!recycled.observe_actor(true,0));  // identity not assigned yet
    CHECK(!recycled.observe_actor(true,41)); // old native pointer/ID
    recycled.begin_reload();recycled.finish_reload(); // still no native actor
    CHECK(!recycled.observe_actor(true,40)&&!recycled.observe_actor(true,41));
    CHECK(!recycled.observe_actor(false,42)&&recycled.replication_blocked());
    CHECK(recycled.observe_actor(true,42)&&recycled.ready());
    recycled.begin_reload(42);recycled.finish_reload();
    CHECK(!recycled.observe_actor(true,42)&&recycled.observe_actor(true,43));
    CstHudWorld world;
    world.begin_load();world.finish_load();CHECK(world.ready());
    world.begin_reload();CHECK(world.replication_blocked());
    CHECK(!world.observe_actor(true,1)); // simulator still running
    world.finish_reload();CHECK(!world.ready()&&world.replication_blocked());
    for(int i=0;i<1000;++i)CHECK(!world.observe_actor(false,0)&&world.replication_blocked());
    CHECK(world.observe_actor(true,1));CHECK(world.ready()&&!world.replication_blocked());
    CHECK(!world.observe_actor(true,1)); // only one release
    world.begin_reload();world.finish_reload();world.begin_reload();
    CHECK(!world.observe_actor(true,1)&&world.replication_blocked());
    world.finish_reload();CHECK(world.observe_actor(true,1));
    world.begin_reload();world.finish_reload();world.stop();
    CHECK(!world.observe_actor(true,1)&&!world.ready()&&world.replication_blocked());
    world.finish_reload();CHECK(!world.observe_actor(true,1));
    CstHudWorld second;second.begin_load();second.finish_load();
    second.begin_reload();second.finish_reload();CstHudWorld::end_app();
    CHECK(!second.observe_actor(true,1)&&second.replication_blocked());
    std::cout<<"PASS simulator return, delayed actor, repeated reload and stopped world\n";
}
