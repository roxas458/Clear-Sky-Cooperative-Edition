#include "../src/remote_players.hpp"
#include <cassert>
#include <iostream>
int main(){
    std::vector<cst::Pose> poses;
    const std::string base="STATE 1 | P 2 Guest marsh 1 0 0 0 1 0 csky 1";
    assert(cst::parse(base,poses)&&poses[0].binding==0);
    assert(!cst::parse(base,poses,true));
    assert(cst::parse(base+" 7 1",poses,true));
    assert(poses.size()==1&&poses[0].binding==7&&poses[0].incarnation==1);
    cst::Players players;
    players.update(poses,1,1.);
    assert(cst::parse("STATE 1 | P 2 Guest marsh 2 0 0 0 1 0 csky 1 8 2",poses,true));
    players.update(poses,1,1.1);
    assert(players.visible("marsh",1.1)[0].x==2);
    assert(players.visible("marsh",1.1)[0].binding==8);
    assert(!cst::parse(base+" 0 1",poses,true));
    assert(!cst::parse(base+" -1 1",poses,true));
    assert(!cst::parse(base+" 1 9007199254740992",poses,true));
    assert(!cst::parse(base+" 7 1 | P 3 Other marsh 0 0 0 0 1 0 csky 1 7 1",poses,true));
    assert(cst::parse(base+" 0 0",poses,true)&&!poses[0].binding);
    players.update({},1,1.2);
    assert(players.visible("marsh",1.2).empty());
    std::cout<<"PASS replica identity parser and interpolation boundaries\n";
}
