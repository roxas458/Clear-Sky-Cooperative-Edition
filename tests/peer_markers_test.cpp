#include "../engine/csce_peer_markers.hpp"
#include <cassert>
#include <iostream>
using namespace csce_peer_markers;
int main(){
    csce_party::Snapshot s;
    s.self=1;s.host=1;
    s.members={{1,"Host","marsh","csky",0,0,0,1,-1,-1},
               {2,"Guest","marsh","csky",4,1,6,1,-1,-1},
               {3,"Other","cordon","csky",7,0,8,1,-1,-1},
               {4,"Waiting","-","-",0,0,0,1,-1,-1}};
    Cache c;auto t=Clock::now();
    assert(c.read(t).empty());
    c.publish(s,t);auto markers=c.read(t);
    assert(markers.size()==2&&markers[0].connection==2&&markers[0].x==4);
    assert(markers[1].map=="cordon");
    assert(c.read(t+std::chrono::milliseconds(750)).size()==2);
    assert(c.read(t+std::chrono::milliseconds(751)).empty());
    s.members[1].alive=0;
    c.publish(s,t);assert(c.read(t).size()==1&&c.read(t)[0].connection==3);
    s.members.erase(s.members.begin()+2);
    c.publish(s,t);assert(c.read(t).empty());
    s.members[1].alive=1;s.members[1].map="cordon";
    c.publish(s,t);assert(c.read(t)[0].map=="cordon");
    s.members[1].id=1;
    c.publish(s,t);assert(c.read(t).empty());
    s.members[1].id=2;
    c.publish(s,t);assert(c.read(t).size()==1);
    c.clear();assert(c.read(t).empty());
    std::cout<<"PASS peer markers roster, map, death, disconnect, invalid identity and expiry\n";
}
