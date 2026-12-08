#include "../src/csce_player_presence.hpp"
#include "../src/remote_players.hpp"
#include <iostream>
#define CHECK(x) do { if(!(x)) {std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;} } while(0)
int main(){
    using namespace csce_presence;
    const Vec p{0,0,0};
    float t=1.f;
    CHECK(clip({-1,0,0},{1,0,0},p,1.75f,0,.62f,t));
    CHECK(t>.18f&&t<.20f);
    CHECK(clip({-1,0,0},{-.5f,0,0},p,1.75f,0,.62f,t));
    CHECK(!clip({-1,2,0},{1,2,0},p,1.75f,0,.62f,t));
    CHECK(!clip({-1,1.3f,0},{1,1.3f,0},p,1.75f,4,.62f,t));
    CHECK(!clip({-.3f,0,0},{-.9f,0,0},p,1.75f,0,.62f,t));
    CHECK(clip({-.3f,0,0},{.9f,0,0},p,1.75f,0,.62f,t)&&t==0);
    CHECK(!clip({-2,0,0},{2,0,0},p,1.75f,0,.62f,t));
    CHECK(!clip({-1,0,.9f},{1,0,.9f},p,1.75f,0,.62f,t));
    CHECK(aim({-2,1.6f,0},{1,0,0},p,0,5,t)&&t>1.65f&&t<1.67f);
    CHECK(!aim({-2,1.6f,0},{1,0,0},p,0,1.4f,t));
    CHECK(!aim({-2,1.6f,0},{1,0,0},p,4,5,t));
    CHECK(!aim({-2,1.6f,1},{1,0,0},p,0,5,t));
    CHECK(!aim({-2,1.6f,0},{-1,0,0},p,0,5,t));
    std::vector<csce::Pose> rows;
    CHECK(csce::parse("STATE 1 | P 2 Friend marsh 1 2 3 0 2 1 stalker 1",rows));
    CHECK(rows.size()==1&&rows[0].faction=="stalker"&&rows[0].alive==1);
    CHECK(csce::parse("STATE 1 | P 2 Friend marsh 1 2 3 0 2 1",rows));
    CHECK(rows[0].faction=="-"&&rows[0].alive==1);
    CHECK(!csce::parse("STATE 1 | P 2 Friend marsh 1 2 3 0 2 1 stalker 2",rows));
    CHECK(!csce::parse("STATE 1 | P 2 Friend marsh 1 2 3 0 2 1 stalker 1 garbage",rows));
    CHECK(csce::parse("STATE 1 | P 2 Friend marsh 1 2 3 0 2 1 dolg 0",rows));
    CHECK(rows[0].faction=="dolg"&&rows[0].alive==0);
    std::cout<<"PASS: swept player collision, vertical separation, overlap escape, aim occlusion and profile validation\n";
}
