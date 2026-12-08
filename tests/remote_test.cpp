#include "../src/remote_players.hpp"
#include <iostream>
#include <cstdlib>
#define CHECK(x) do { if(!(x)) { std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n'; return 1; } } while(0)
int main() {
    CHECK(std::abs(csce::angle_delta(3.1f,-3.1f))<.1f);
    std::vector<csce::Pose> rotation; csce::Players rp;
    CHECK(csce::parse("STATE 1 | P 2 Friend marsh 1 2 3 3.1 1 0",rotation));
    rp.update(rotation,1,1); rotation[0].yaw=-3.1f; rp.update(rotation,1,1.1);
    CHECK(std::abs(rp.visible("marsh",1.26)[0].yaw)>3.13f);
    CHECK(!csce::parse("STATE 1 | P 2 Friend marsh 1 2 3 0 9 0",rotation));
    std::vector<csce::Pose> ps; csce::Players players;
    CHECK(csce::parse("STATE 1 | P 1 Scar marsh 0 0 0 | P 2 Friend marsh 1 2 3 | F intro 1",ps));
    players.update(ps,1,1); auto v=players.visible("marsh",1); CHECK(v.size()==1&&v[0].id==2&&v[0].x==1);
    CHECK(players.visible("cordon",1).empty());
    ps[1].x=5; players.update(ps,1,2); auto delayed=players.visible("marsh",2.06)[0].x; CHECK(delayed>1&&delayed<5); CHECK(players.visible("marsh",2.29)[0].x==5);
    ps[1].x=90; players.update(ps,1,2.3); CHECK(players.visible("marsh",2.3)[0].x==90);
    ps[1].level="cordon"; players.update(ps,1,2.4); CHECK(players.visible("marsh",2.4).empty()); CHECK(players.visible("cordon",2.4).size()==1);
    CHECK(players.visible("cordon",4).empty());
    players.update(ps,1,5); ps.pop_back(); players.update(ps,1,5.1); CHECK(players.visible("cordon",5.1).empty());
    CHECK(!csce::parse("STATE 1 | P 2 Friend marsh nan 0 0",ps)); CHECK(!csce::parse("STATE 1 | P 2 A marsh 0 0 0 | P 2 B marsh 0 0 0",ps));
    players.clear(); CHECK(players.visible("marsh",6).empty());
    std::cout<<"PASS: parser, self exclusion, level isolation, interpolation, teleport, removal, timeout\n";
}
