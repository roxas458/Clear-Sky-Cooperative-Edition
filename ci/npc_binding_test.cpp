#include "../engine/cst_npc_binding.hpp"
#include <cassert>
#include <iostream>
using namespace cst_npc_binding;
int main(){
    Entity host{7,"npc","marsh","team_1",2,0,0,1};
    host.detail={true,0,"stalker","guide","actors\\stalker_nebo\\stalker_nebo_1.ogf",0,.75f};
    host.detail.extended=true;
    auto local=host;local.id=99;local.x=0;
    const auto now=Clock::now();Confirmations b;
    auto sample=[&](uint64_t r){return b.update(1,r,"marsh",{{7,host}},{local},now);};
    assert(sample(1).pending==1);
    assert(sample(1).confirmed.empty());
    assert(sample(2).confirmed.size()==1);
    auto duplicate=local;duplicate.id=100;duplicate.group="team_2";duplicate.alive=0;
    assert(b.update(1,3,"marsh",{{7,host}},{local,duplicate},now).unmatched==1);
    assert(sample(4).pending==1);
    assert(sample(5).confirmed.size()==1);
    local.id=101;assert(sample(6).pending==1);
    assert(sample(7).confirmed.size()==1);
    local.detail.flags=4;assert(sample(8).excluded==1);
    local.detail.flags=0;assert(sample(9).pending==1);
    assert(sample(10).confirmed.size()==1);
    assert(b.update(1,11,"marsh",{{7,host}},{local},now+std::chrono::seconds(4)).pending==1);
    b.clear();host.detail.story=123;local.detail.story=123;
    assert(sample(12).excluded==1);
    assert(sample(13).confirmed.empty());
    host.detail.story=local.detail.story=0;
    assert(sample(14).pending==1);
    assert(sample(15).confirmed.size()==1);
    assert(b.update(2,1,"marsh",{{7,host}},{local},now).pending==1);
    std::cout<<"PASS two-observation NPC binding, ambiguity, exclusion, rebind, expiry and host change\n";
}
