#include "../engine/csce_zone_census.hpp"
#include <cassert>
#include <iostream>
using namespace csce_zone;
int main(){
    Census a;a.scope="marsh";a.guid0=123;a.guid1=456;a.vertices=100;a.total=2;
    a.complete=a.areas_complete=true;a.areas={{"cordon",1,1,0,0,1}};
    Row r;r.kind="mutant";r.section="flesh";r.name="flesh_1";r.level="cordon";r.graph=7;r.team=1;r.alive=1;r.free_movement=1;
    Row g;g.kind="squad";g.section="squad";g.name="squad_1";g.level="cordon";g.graph=8;g.team=1;g.alive=1;g.members=1;
    a.rows={r,g};assert(valid(a));auto wire=scan(a);assert(!wire.empty());
    std::istringstream input(wire.substr(8));Store store;
    assert(store.submit(2,1,"marsh",input)=="ERR host_only");
    std::istringstream input2(wire.substr(8));
    assert(store.submit(1,1,"marsh",input2)=="OK ZONEPUT");
    Snapshot v;assert(parse(store.view(1),v)&&v.census.rows.size()==2);
    auto b=a;b.scope="garbage";b.rows[0].graph=9;
    assert(movable(b.rows[0],r,b,a));
    b.guid1=1;assert(!movable(b.rows[0],r,b,a));b.guid1=456;
    b.rows[0].level="marsh";assert(!movable(b.rows[0],r,b,a));
    Tracker t;assert(t.confirmed(v).empty());++v.revision;
    assert(t.confirmed(v).count(key(r))==1);
    assert(t.confirmed(v).empty());++v.revision;v.census.rows.push_back(r);
    assert(t.confirmed(v).empty());v.census.rows.pop_back();++v.revision;
    assert(t.confirmed(v).empty());++v.revision;assert(t.confirmed(v).count(key(r)));
    v.revision+=2;
    assert(t.confirmed(v).empty()); // The guest missed the server's clear during a reload.
    ++v.revision;assert(t.confirmed(v).count(key(r)));
    ++v.revision;v.census.scope="garbage";
    assert(t.confirmed(v).empty());
    ++v.revision;v.census.rows[0].team=2;
    assert(t.confirmed(v).empty());
    ++v.revision;assert(t.confirmed(v).count(key(r)));
    ++v.owner;++v.revision;
    assert(t.confirmed(v).empty());
    ++v.revision;assert(t.confirmed(v).count(key(r)));
    assert(parse(store.view(2),v)&&!v.owner);
    auto bad=a;bad.areas[0].online=2;assert(!valid(bad));
    bad=a;bad.rows[0].graph=100;assert(!valid(bad));
    bad=a;bad.rows[0].site="base";assert(!valid(bad));
    bad=a;bad.total=3;assert(!valid(bad));bad.complete=bad.areas_complete=false;assert(valid(bad));
    std::cout<<"PASS: cross-level census bounds, host authority, graph compatibility, confirmed movement and duplicate suppression\n";
}
