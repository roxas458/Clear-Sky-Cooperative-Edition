#include "../engine/cst_entity_replication.hpp"
#include <cassert>
#include <iostream>
using namespace cst_zone;
int main(){
    Census local;local.scope="marsh";local.guid0=1;local.guid1=2;local.vertices=50;local.complete=true;
    Row r{"mutant","dog","dog0007","cordon","-","-",0,10,1,0,1,0,1};
    Snapshot h;h.owner=1;h.revision=1;h.census=local;h.census.total=1;h.census.rows={r};
    cst_entity::Tracker t;const auto key=cst_zone::key(r);
    assert(cst_entity::candidate(r,"marsh"));
    assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(key)==1);
    t.mark_created(key);++h.revision;assert(t.update(local,h,{}).create.empty());
    auto invalid=r;invalid.story=1;invalid.free_movement=0;
    assert(!cst_entity::candidate(invalid,"marsh"));
    invalid=r;invalid.name="quest_dog";assert(!cst_entity::candidate(invalid,"marsh"));
    invalid=r;invalid.level="marsh";assert(!cst_entity::candidate(invalid,"marsh"));
    t.clear();h.revision=10;assert(t.update(local,h,{}).create.empty());
    h.revision=12;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(key)==1);
    local.rows={r};local.total=1;++h.revision;
    assert(t.update(local,h,{}).create.empty());
    h.census.rows.clear();h.census.total=0;
    ++h.revision;assert(t.update(local,h,{key}).withdraw.empty());
    ++h.revision;assert(t.update(local,h,{key}).withdraw.empty());
    ++h.revision;assert(t.update(local,h,{key}).withdraw.count(key)==1);
    h.census.complete=false;++h.revision;
    assert(t.update(local,h,{key}).withdraw.empty());
    h.census.complete=true;++h.revision;
    assert(t.update(local,h,{key}).withdraw.empty());
    std::cout<<"PASS bounded offline entity planning, duplicate and absence guards\n";
}
