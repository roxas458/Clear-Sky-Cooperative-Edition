#include "../src/csce_interactions.hpp"
#include <cassert>
#include <iostream>
using namespace csce_inter;
int main(){
    Object host{7,"door","physics_door","door_0007",0,10,0,10,0,0,1.0f,2.0f};
    Object local=host;local.id=99;local.phase=0;
    Snapshot s; s.host=1;s.map="marsh";s.revision=1;s.objects={host};
    const auto now=Clock::now();
    DoorConfirmations c;
    assert(c.observe(s,"marsh",now)&&!c.allows(local,host));
    assert(!c.observe(s,"marsh",now));
    ++s.revision;
    assert(c.observe(s,"marsh",now)&&c.allows(local,host));
    auto story=local;story.story=1;assert(!c.allows(story,host));
    auto moving=local;moving.state=1;assert(!c.allows(moving,host));
    auto wrong=local;wrong.name="another_door";assert(!c.allows(wrong,host));
    auto same=local;same.phase=host.phase;assert(!c.allows(same,host));
    ++s.revision;s.objects[0].phase=1.5f;
    assert(c.observe(s,"marsh",now)&&!c.allows(local,s.objects[0]));
    ++s.revision;assert(c.observe(s,"marsh",now)&&c.allows(local,s.objects[0]));
    s.revision+=2;assert(c.observe(s,"marsh",now)&&!c.allows(local,s.objects[0]));
    ++s.revision;auto duplicate=s.objects[0];duplicate.id=8;s.objects.push_back(duplicate);
    assert(c.observe(s,"marsh",now)&&!c.allows(local,s.objects[0]));
    s.objects.resize(1);++s.revision;
    assert(c.observe(s,"marsh",now)&&!c.allows(local,s.objects[0]));
    ++s.revision;assert(c.observe(s,"marsh",now)&&c.allows(local,s.objects[0]));
    ++s.revision;assert(c.observe(s,"marsh",now+std::chrono::seconds(4))&&!c.allows(local,s.objects[0]));
    ++s.revision;s.host=2;assert(c.observe(s,"marsh",now+std::chrono::seconds(4))&&!c.allows(local,s.objects[0]));
    ++s.revision;
    assert(!c.observe(s,"cordon",now+std::chrono::seconds(4)));
    assert(!c.allows(local,s.objects[0]));
    c.clear();s.host=1;s.revision=1;s.objects={host};
    assert(c.observe(s,"marsh",now));
    ++s.revision;assert(c.observe(s,"marsh",now));
    assert(c.consume(local,host,now));
    assert(!c.consume(local,host,now));
    assert(!c.observe(s,"marsh",now));
    assert(!c.consume(local,host,now));
    ++s.revision;assert(c.observe(s,"marsh",now));
    assert(c.consume(local,host,now));
    assert(!c.observe(s,"marsh",now+std::chrono::seconds(4)));
    assert(!c.consume(local,host,now));
    ++s.revision;assert(c.observe(s,"marsh",now+std::chrono::seconds(4)));
    assert(!c.allows(local,host));
    ++s.revision;assert(c.observe(s,"marsh",now+std::chrono::seconds(4)));
    assert(c.allows(local,host));
    assert(!c.consume(local,host,now+std::chrono::seconds(8)));
    assert(!c.allows(local,host));
    c.clear();s.revision=1;assert(c.observe(s,"marsh",now));
    std::cout<<"PASS stable door observations, one-use confirmations and expired baseline rejection\n";
}
