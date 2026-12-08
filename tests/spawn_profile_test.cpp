#include "../engine/csce_spawn_profile.hpp"
#include <cassert>
#include <iostream>

using namespace csce_spawn_profile;
int main(){
    Entity host{7,"npc","marsh","team_1",2,0,0,1};
    host.detail={true,0,"stalker","stalker0007","actors\\stalker_nebo\\stalker_nebo_1.ogf",0,.75f};
    host.detail.extended=true;
    host.detail.display_name="Alex Test";
    host.detail.profile={true,"stalker_template","stalker_nebo_1","ui_icon_nebo","voice_nebo",150,-20,1};
    Catalogue c;
    auto now=Clock::now();
    auto sample=[&](uint64_t revision){c.update(1,revision,"marsh",{{7,host}},now);};
    auto find=[&](){return c.find("marsh","stalker","stalker0007",now);};
    sample(1);assert(!find().owner);
    sample(1);assert(!find().owner);
    sample(2);auto g=find();assert(g.owner&&c.current(g,now));
    assert(g.entity.detail.profile.specific_id=="stalker_nebo_1");
    auto forged=g;forged.entity.detail.profile.community=2;
    assert(!c.current(forged,now));
    forged=g;forged.entity.detail.model="actors\\stalker_nebo\\stalker_nebo_2.ogf";
    assert(!c.current(forged,now));
    forged=g;forged.entity.detail.name="stalker9999";
    assert(!c.current(forged,now));
    assert(c.current(g,now));
    assert(!c.find("cordon","stalker","stalker0007",now).owner);
    assert(!c.find("marsh","another","stalker0007",now).owner);
    host.detail.profile.specific_id="stalker_nebo_2";
    sample(3);assert(!find().owner&&!c.current(g,now));
    sample(4);assert(find().owner);
    host.detail.flags=4;
    sample(5);assert(!find().owner);
    host.detail.flags=0;
    sample(6);assert(!find().owner);sample(7);assert(find().owner);
    auto duplicate=host;duplicate.id=8;duplicate.detail.model="actors\\stalker_nebo\\stalker_nebo_2.ogf";
    c.update(1,8,"marsh",{{7,host},{8,duplicate}},now);
    assert(!find().owner);
    sample(9);assert(!find().owner);sample(10);assert(find().owner);
    sample(12);assert(!find().owner);sample(13);assert(find().owner);
    // Duplicate reads cannot refresh the lifetime.
    c.update(1,13,"marsh",{{7,host}},now+std::chrono::seconds(2));
    assert(!c.find("marsh","stalker","stalker0007",now+std::chrono::seconds(4)).owner);
    c.update(2,1,"marsh",{{7,host}},now);assert(!find().owner);
    c.update(2,2,"marsh",{{7,host}},now);assert(find().owner);
    g=find();
    host.detail.instance=10;
    c.update(2,3,"marsh",{{7,host}},now);
    if(find().owner||c.current(g,now))return 1;
    c.update(2,4,"marsh",{{7,host}},now);
    if(!find().owner)return 1;
    g=find();c.clear();assert(!c.current(g,now)&&!find().owner);
    // Coalesced revisions preserve an exact incarnation, never legacy
    // identity, a different incarnation, or a long gap.
    host.detail.instance=11;sample(20);assert(!find().owner);
    sample(22);assert(find().owner);
    host.detail.instance=12;sample(24);assert(!find().owner);
    sample(27);assert(find().owner);
    sample(31);assert(!find().owner);sample(32);assert(find().owner);
    c.update(1,34,"marsh",{{7,host}},now+std::chrono::milliseconds(1600));
    assert(!c.find("marsh","stalker","stalker0007",now+std::chrono::milliseconds(1600)).owner);
    c.clear();
    host.detail.story=1;sample(1);sample(2);assert(!find().owner);
    std::cout<<"PASS confirmed host spawn profiles, scope, duplicate identity, revision and expiry guards\n";
}
