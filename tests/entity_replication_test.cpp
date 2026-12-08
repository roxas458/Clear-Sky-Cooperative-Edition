#include "../engine/csce_entity_replication.hpp"
#include <cassert>
#include <iostream>
using namespace csce_zone;
int main(){
    Census local;local.scope="marsh";local.guid0=1;local.guid1=2;local.vertices=50;local.complete=true;
    Row r{"mutant","dog","dog0007","cordon","-","-",0,10,1,0,1,0,1};
    Snapshot h;h.owner=1;h.revision=1;h.census=local;h.census.total=1;h.census.rows={r};
    csce_entity::Tracker t;const auto key=csce_zone::key(r);
    assert(csce_entity::candidate(r,"marsh"));
    assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(key)==1);
    t.mark_created(key);++h.revision;assert(t.update(local,h,{}).create.empty());
    auto invalid=r;invalid.story=1;invalid.free_movement=0;
    assert(!csce_entity::candidate(invalid,"marsh"));
    invalid=r;invalid.name="quest_dog";assert(!csce_entity::candidate(invalid,"marsh"));
    invalid=r;invalid.level="marsh";assert(!csce_entity::candidate(invalid,"marsh"));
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
    // Unrelated duplicate names no longer block a uniquely identified replica.
    auto other=r;other.section="boar";other.name="boar0008";
    local.rows={other,other};local.total=2;
    h.census.rows={r,other,other};h.census.total=3;
    t.clear();h.revision=1;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(key)==1);
    // A conflicting candidate identity or name is still excluded.
    auto conflict=r;conflict.section="boar";
    h.census.rows={r,conflict};h.census.total=2;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    h.census.rows={r};h.census.total=1;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(key)==1);
    t.mark_created(key);
    // A duplicated or conflicting host identity must not count as absence.
    local.rows={r};local.total=1;
    h.census.rows={r,r};h.census.total=2;
    for(int i=0;i<4;++i){++h.revision;assert(t.update(local,h,{key}).withdraw.empty());}
    h.census.rows={conflict};h.census.total=1;
    for(int i=0;i<4;++i){++h.revision;assert(t.update(local,h,{key}).withdraw.empty());}
    h.census.rows.clear();h.census.total=0;
    ++h.revision;assert(t.update(local,h,{key}).withdraw.empty());
    ++h.revision;assert(t.update(local,h,{key}).withdraw.empty());
    ++h.revision;assert(t.update(local,h,{key}).withdraw.count(key)==1);
    // Reappearance requires new confirmation after actual withdrawal.
    t.mark_withdrawn(key);local.rows.clear();local.total=0;
    h.census.rows={r};h.census.total=1;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(key)==1);
    // A candidate cannot use a previous host observation when the guest
    // still had an object or an ambiguous name in that observation.
    t.clear();h.revision=1;local.rows={r};local.total=1;
    assert(t.update(local,h,{}).create.empty());
    local.rows.clear();local.total=0;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(key)==1);
    // An online or otherwise protected local replica cannot accumulate
    // withdrawal evidence, even when it was created in this session.
    t.clear();h.revision=1;h.census.rows.clear();h.census.total=0;
    local.rows={r};local.total=1;
    local.rows[0].online=1;local.rows[0].free_movement=0;
    for(int i=0;i<4;++i){assert(t.update(local,h,{key}).withdraw.empty());++h.revision;}
    local.rows[0]=r;
    assert(t.update(local,h,{key}).withdraw.empty());
    ++h.revision;assert(t.update(local,h,{key}).withdraw.empty());
    ++h.revision;assert(t.update(local,h,{key}).withdraw.count(key)==1);
    // Large populations must make progress beyond the first eight objects,
    // but no burst may bypass the rolling limit.
    csce_entity::CreationBudget budget;
    const auto at=Clock::now();
    for(unsigned i=0;i<8;++i)assert(budget.record(at+std::chrono::seconds(i)));
    assert(!budget.available(at+std::chrono::seconds(29)));
    assert(!budget.record(at+std::chrono::seconds(29)));
    assert(budget.record(at+std::chrono::seconds(30)));
    assert(!budget.available(at+std::chrono::seconds(30)));
    assert(budget.record(at+std::chrono::seconds(31)));
    assert(!budget.available(at+std::chrono::seconds(30)));
    assert(budget.available(at+std::chrono::seconds(60)));
    std::cout<<"PASS bounded offline entity planning, local absence and rolling creation budget\n";
}
