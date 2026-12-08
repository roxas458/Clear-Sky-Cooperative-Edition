#include "../src/remote_players.hpp"
#include <iostream>
#include <cmath>
#define CHECK(x) do { if(!(x)) { std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n'; return 1; } } while(0)
int main(){
    csce::Players players;
    csce::Pose p{2,"Friend","marsh",0,0,0,3.1f,2,0};
    // Simulate 60 Hz render frames with 80-180 ms jittery snapshots.
    const double intervals[]={.08,.15,.09,.18,.10,.12,.08};
    double packet=1.;size_t index=0;
    float previous=0;
    for(int frame=0;frame<240;++frame){
        const double now=1.+frame/60.;
        if(now+1e-8>=packet){
            p.x=float((packet-1.)*4.); // constant 4 units/second
            p.yaw=index%2?3.13f:-3.13f;
            players.update({p},1,packet);
            packet+=intervals[index++%7];
        }
        const auto v=players.visible("marsh",now);
        CHECK(v.size()==1);
        CHECK(v[0].x+1e-4f>=previous);
        CHECK(v[0].x-previous<.24f); // no large movement jumps
        CHECK(std::abs(v[0].yaw)>3.10f); // shortest turn, not through zero
        previous=v[0].x;
    }
    const auto frozen=players.visible("marsh",5.5)[0].x;
    CHECK(std::abs(frozen-p.x)<.001f);
    CHECK(players.visible("marsh",7.).empty());
    p.x=100;players.update({p},1,7.);CHECK(players.visible("marsh",7.)[0].x==100);
    p.x=101;p.outfit=1;players.update({p},1,7.1);CHECK(players.visible("marsh",7.1)[0].x==101);
    p.level="cordon";players.update({p},1,7.2);
    CHECK(players.visible("marsh",7.2).empty());
    CHECK(players.visible("cordon",7.2).size()==1);
    players.update({},1,7.3);CHECK(players.visible("cordon",7.3).empty());
    std::cout<<"PASS: jitter buffer, monotonic movement, shortest rotation, freeze, identity and map reset\n";
}
