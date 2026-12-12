#include "../src/csce_reload_guard.hpp"
#include "../upstream/src/xrGame/csce_hud_world.hpp"
#include <iostream>

#define CHECK(x) do { if(!(x)) { std::cerr << "FAIL line " << __LINE__ << "\n"; return 1; } } while(false)

int main(){
    using csce_reload::accept_pose;
    CHECK(accept_pose(7,7,false,true));
    CHECK(!accept_pose(7,8,true,true));
    CHECK(!accept_pose(7,8,false,true)); // delayed reply after HIDE consumed
    CHECK(!accept_pose(8,8,true,true));
    CHECK(!accept_pose(8,8,false,false)); // no fresh local actor pose
    CHECK(accept_pose(8,8,false,true)); // new incarnation is allowed
    CHECK(!accept_pose(8,9,false,true)); // another reload or host change
    CstHudWorld world;
    CHECK(!world.ready());
    world.begin_load();
    CHECK(world.replication_blocked()&&!world.ready());
    world.finish_load();
    CHECK(world.ready()&&!world.replication_blocked());
    world.begin_reload();
    CHECK(world.replication_blocked()&&!world.ready());
    world.begin_reload();
    CHECK(world.replication_blocked());
    world.finish_reload();
    CHECK(!world.ready()&&world.replication_blocked());
    CHECK(!world.observe_actor(false,0));
    CHECK(world.observe_actor(true,1));
    CHECK(world.ready()&&!world.replication_blocked());
    world.begin_reload();
    world.stop();
    world.finish_reload();
    CHECK(world.replication_blocked()&&!world.ready());
    CstHudWorld replacement;
    replacement.begin_load();
    replacement.finish_load();
    CHECK(replacement.ready()&&!replacement.replication_blocked());
    CstHudWorld::end_app();
    CHECK(replacement.replication_blocked()&&!replacement.ready());
    std::cout << "PASS reload phase and stale pose reply guards\n";
}
