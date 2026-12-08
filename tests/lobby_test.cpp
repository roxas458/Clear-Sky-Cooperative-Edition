#include "../src/csce_lobby.hpp"
#include <cassert>
#include <iostream>
using namespace csce_lobby;
int main(){
    csce_party::Snapshot p;p.self=1;p.host=1;
    csce_party::Member h;h.id=1;h.name="Host";h.map="marsh";h.faction="csky";
    csce_party::Member g=h;g.id=2;g.name="Guest";p.members={h,g};
    Room room;room.sync(p);
    auto v=room.view(1);const auto first=v.revision;
    assert(!v.can_start()&&decode(encode(v),v));
    assert(room.request(2,first,Action::Start)=="ERR host_only");
    assert(room.request(1,first,Action::Start)=="ERR lobby_not_ready");
    assert(decode(room.request(1,first,Action::Ready),v));
    assert(room.request(2,first,Action::Ready)=="ERR lobby_revision");
    assert(decode(room.request(2,v.revision,Action::Ready),v)&&v.can_start());
    assert(decode(room.request(1,v.revision,Action::Start),v)&&v.released&&!v.can_start());
    assert(room.request(2,v.revision,Action::Unready)=="ERR lobby_started");
    assert(decode(room.request(1,v.revision,Action::Reopen),v)&&!v.released&&!v.members[0].ready);
    p.members[1].map="-";room.sync(p);v=room.view(2);
    assert(room.request(2,v.revision,Action::Ready)=="ERR lobby_loading");
    p.members[1].map="marsh";room.sync(p);v=room.view(2);
    assert(!v.members[1].ready);
    room.invalidate();room.sync(p);assert(room.view(1).revision!=v.revision);
    assert(!decode("LOBBY 1 1 1 1 1 1 1 Host marsh 1 0",v));
    assert(!decode("LOBBY 1 1 1 1 0 2 1 Host marsh 1 0 1 Guest marsh 1 0",v));
    uint64_t n;assert(!number("18446744073709551616",n));
    std::cout<<"PASS lobby authority, revision conflicts, start, reopen and lifecycle\n";
}
