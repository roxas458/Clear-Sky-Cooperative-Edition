#include "csce_player_lifecycle.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
int main(){
    using csce_player_life::History;
    History h;
    CHECK(h.accept(2,1,1,1,"marsh"));
    CHECK(h.accept(3,2,1,1,"marsh"));
    for(unsigned id=4;id<600;++id){
        const std::set<unsigned> present{2,3,id};
        // Deliberately process the new player before the long-lived peers.
        auto next=h;
        CHECK(next.accept(id,id,1,1,"marsh",present));
        CHECK(next.accept(2,1,1,1,"marsh",present));
        CHECK(next.accept(3,2,1,1,"marsh",present));
        h=std::move(next);
    }
    CHECK(!h.accept(4,4,1,1,"marsh"));
    CHECK(h.accept(2,600,1,0,"marsh"));
    CHECK(!h.accept(2,1,1,1,"marsh"));
    CHECK(h.accept(2,601,2,1,"marsh"));
    CHECK(!h.accept(2,602,1,1,"marsh"));
    CHECK(!h.accept(2,601,2,1,"cordon"));
    CHECK(!h.accept(2,9007199254740992ULL,2,1,"marsh"));
    CHECK(!h.accept(2,603,9007199254740992ULL,1,"marsh"));
    CHECK(h.accept(3,2,1,1,"marsh"));
    h.clear();CHECK(h.accept(2,1,1,1,"marsh"));
    std::cout<<"PASS 596 joins with two persistent peers, stale identity and session reset\n";
}
