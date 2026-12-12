// Wall time per update in a long-lived session, without a renderer or socket.
// Build from root: c++ -std=c++17 -O3 -Isrc ci/pose_benchmark.cpp -o pose_benchmark
#include "remote_players.hpp"
#include <iostream>
#include <chrono>

int main() {
    csce::Players players;
    std::vector<csce::Pose> poses;
    for (unsigned id: {2,3,4}) {
        csce::Pose p{id,"Peer","marsh",0,0,0};
        p.binding=id;
        p.incarnation=1;
        poses.push_back(p);
    }
    // Rotate one connection until the identity history reaches its limit.
    for(unsigned n=4;n<300;n++){
        poses[2].id=n;
        poses[2].binding=n;
        players.update(poses,1,n*.05);
    }
    const auto before=std::chrono::steady_clock::now();
    for(unsigned n=300;n<50300;++n) {
        for(auto& p:poses) p.x+=.1f;
        players.update(poses,1,n*.05);
    }
    const auto elapsed=std::chrono::steady_clock::now()-before;
    const auto visible=players.visible("marsh",50300*.05);
    if(visible.size()!=3||visible[0].x<4900.f||visible[2].binding!=299)return 1;
    std::cout << std::chrono::duration<double,std::micro>(elapsed).count()/50000
              << " us/snapshot visible=" <<visible.size()<<"\n";
}
