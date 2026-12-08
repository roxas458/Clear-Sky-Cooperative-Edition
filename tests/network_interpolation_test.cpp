#include "../src/remote_players.hpp"
#include "../engine/csce_native_player_lifetime.hpp"
#include <iostream>
#include <limits>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)

int main(){
    csce::Players players;
    csce::Pose p{2,"Friend","marsh",0,0,0,3.13f,2,0};
    p.binding=11;p.incarnation=1;p.appearance="model_a~1000:1000:0:2:200!0:900";
    players.update({p},1,1.);
    CHECK(players.visible("marsh",1.)[0].x==0.f);
    float previous=0;
    for(unsigned frame=1;frame<=180;++frame){
        const double now=1.+frame/60.;
        if(frame%6==0){
            p.x=float((now-1.)*4.);
            p.yaw=frame%12?3.13f:-3.13f;
            // A new look/health/item/torch observation must not reset motion.
            p.appearance=frame%12?"model_a~900:1000:0:2:200!10:900":
                "model_a@torch+wpn_pm%1~1000:1000:0:2:200!20:900";
            players.update({p},1,now);
        }
        const auto v=players.visible("marsh",now);
        CHECK(v.size()==1&&v[0].x>=previous-.0001f);
        CHECK(v[0].x-previous<.13f&&std::abs(v[0].yaw)>3.f);
        CHECK(players.visible("marsh",now)[0].x==v[0].x);
        previous=v[0].x;
    }
    // Stop receiving; do not run the playback clock into unknown space.
    for(unsigned i=1;i<=36;++i)players.visible("marsh",4.+i/60.);
    const float frozen=players.visible("marsh",4.6)[0].x;
    CHECK(std::abs(frozen-p.x)<.001f);
    p.x+=2.4f;
    players.update({p},1,4.6);
    CHECK(players.visible("marsh",4.6)[0].x==frozen);
    const auto resumed=players.visible("marsh",4.6+1./60.)[0].x;
    CHECK(resumed>=frozen&&resumed-frozen<.13f);
    CHECK(players.visible("marsh",4.6+1./60.)[0].x==resumed);
    CHECK(players.visible("marsh",4.5)[0].x==resumed);
    CHECK(players.visible("marsh",std::numeric_limits<double>::quiet_NaN()).empty());
    // New identity, mesh, death and map transitions cannot interpolate old poses.
    p.x=22.f;p.appearance="model_b";players.update({p},1,4.7);
    CHECK(players.visible("marsh",4.7)[0].x==22.f);
    p.x=23.f;++p.incarnation;++p.binding;players.update({p},1,4.8);
    CHECK(players.visible("marsh",4.8)[0].x==23.f);
    p.x=24.f;p.alive=0;++p.binding;players.update({p},1,4.9);
    CHECK(players.visible("marsh",4.9)[0].x==24.f);
    p.x=25.f;p.level="cordon";++p.binding;players.update({p},1,5.);
    CHECK(players.visible("marsh",5.).empty());
    CHECK(players.visible("cordon",5.)[0].x==25.f);
    CHECK(players.visible("cordon",6.51).empty());
    players.clear();CHECK(players.visible("cordon",5.).empty());

    csce_native_player::MotionFilter native;
    using Clock=csce_native_player::MotionFilter::Clock;
    const auto now=Clock::now();
    CHECK(native.accept_buffered({1,2,3,3.13f},now));
    CHECK(native.accept_buffered({1.1f,2.1f,3.1f,-3.13f},now+std::chrono::milliseconds(16)));
    CHECK(native.current().x==1.1f&&native.current().y==2.1f&&native.current().z==3.1f);
    CHECK(!native.accept_buffered({9,9,9,0},now)&&native.current().x==1.1f);
    CHECK(!native.accept_buffered({std::numeric_limits<float>::quiet_NaN(),0,0,0},now+std::chrono::milliseconds(32)));
    native.clear();CHECK(native.accept_buffered({-1,0,0,0},now)&&native.current().x==-1);
    std::cout<<"PASS arrival timeline, appearance continuity, outage recovery and native buffered transforms\n";
}
