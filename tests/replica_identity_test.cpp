#include "../src/remote_players.hpp"
#include <cassert>
#include <iostream>
int main(){
    std::vector<csce::Pose> poses;
    const std::string base="STATE 1 | P 2 Guest marsh 1 0 0 0 1 0 csky 1";
    assert(csce::parse(base,poses)&&poses[0].binding==0);
    assert(!csce::parse(base,poses,true));
    assert(csce::parse(base+" 7 1",poses,true));
    assert(poses.size()==1&&poses[0].binding==7&&poses[0].incarnation==1);
    csce::Players players;
    players.update(poses,1,1.);
    assert(csce::parse("STATE 1 | P 2 Guest marsh 2 0 0 0 1 0 csky 1 8 2",poses,true));
    players.update(poses,1,1.1);
    assert(players.visible("marsh",1.1)[0].x==2);
    assert(players.visible("marsh",1.1)[0].binding==8);
    assert(!csce::parse(base+" 0 1",poses,true));
    assert(!csce::parse(base+" -1 1",poses,true));
    assert(!csce::parse(base+" 1 9007199254740992",poses,true));
    assert(!csce::parse(base+" 7 1 | P 3 Other marsh 0 0 0 0 1 0 csky 1 7 1",poses,true));
    assert(csce::parse(base+" 0 0",poses,true)&&!poses[0].binding);
    const std::string mesh="actors\\stalker_nebo\\stalker_nebo_1";
    assert(!csce::parse(base+" 7 1",poses,true,true));
    assert(csce::parse(base+" 7 1 "+mesh,poses,true,true)&&poses[0].appearance==mesh);
    assert(csce::parse(base+" 7 1 -",poses,true,true)&&poses[0].appearance=="-");
    assert(!csce::parse(base+" 7 1 ../bad",poses,true,true));
    assert(!csce::parse(base+" 7 1 "+mesh+".ogf",poses,true,true));
    assert(!csce::parse(base+" 7 1 "+mesh+" unexpected",poses,true,true));
    assert(csce::parse(base+" 8 2 "+mesh,poses,true,true));
    players.update(poses,1,1.11);
    assert(players.visible("marsh",1.11)[0].appearance==mesh);
    assert(csce::parse(base+" 8 2 -",poses,true,true));
    players.update(poses,1,1.12);
    assert(players.visible("marsh",1.12)[0].appearance=="-");
    const auto attached=mesh+"@torch";
    assert(csce::parse(base+" 8 2 "+attached,poses,true,true)&&poses[0].appearance==attached);
    players.update(poses,1,1.13);
    assert(players.visible("marsh",1.13)[0].appearance==attached);
    assert(!csce::parse(base+" 8 2 "+mesh+"@../bad",poses,true,true));
    assert(csce::parse(base+" 8 2 "+mesh,poses,true,true));
    // Same mesh, changed attachments: keep the buffered timeline.
    // The last observation must not instantly jump the rendered pose.
    poses[0].x=2.f;
    players.update(poses,1,1.14);
    const auto buffered=players.visible("marsh",1.14);
    assert(buffered.size()==1&&buffered[0].appearance==attached&&buffered[0].x==1.f);
    // Once the playhead catches up, both presentation and position must
    // reflect the newest sample. No new packet is required.
    const auto caught_up=players.visible("marsh",1.50);
    assert(caught_up.size()==1&&caught_up[0].appearance==mesh&&caught_up[0].x==2.f);
    players.update({},1,1.51);
    assert(players.visible("marsh",1.51).empty());
    std::cout<<"PASS replica identity parser and interpolation boundaries\n";
}
