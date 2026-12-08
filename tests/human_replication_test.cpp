#include "../engine/csce_entity_replication.hpp"
#include <cassert>
#include <iostream>
using namespace csce_zone;
int main(){
    Census local;local.scope="marsh";local.guid0=1;local.guid1=2;local.vertices=50;local.complete=true;
    Row n{"npc","stalker","stalker0007","cordon","-","-",0,10,1,0,1,0,0};
    auto& d=n.appearance;
    d.present=d.extended=true;d.section=n.section;d.name=n.name;
    d.model="actors\\stalker_nebo\\stalker_nebo_1.ogf";
    d.display_name="Alex Test";
    d.profile={true,"stalker_template","stalker_nebo_1","ui_icon_nebo","voice_nebo",150,-20,1};
    assert(valid(n)&&human_appearance(n)&&csce_entity::candidate(n,"marsh"));
    Snapshot h;h.owner=1;h.revision=1;h.census=local;h.census.rows={n};h.census.total=1;
    std::ostringstream wire;write(wire,h.census);
    Census decoded;std::istringstream input(wire.str());
    assert(read(input,decoded)&&decoded.rows.size()==1&&csce_detail::equal(decoded.rows[0].appearance,d));
    auto legacy=n;legacy.appearance={};assert(valid(legacy)&&!csce_entity::candidate(legacy,"marsh"));
    auto bad=n;bad.online=1;assert(!valid(bad));
    bad=n;bad.squad="squad0001";assert(!valid(bad));
    bad=n;bad.story=1;assert(!valid(bad));
    bad=n;bad.level="marsh";assert(!csce_entity::candidate(bad,"marsh"));
    bad=n;bad.appearance.name="other";assert(!valid(bad));
    bad=n;bad.appearance.profile.specific_id="../wrong";assert(!valid(bad));
    csce_entity::Tracker t;const auto k=key(n);
    assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    t.clear();h.revision=1;assert(t.update(local,h,{}).create.empty());
    h.census.rows[0].appearance.profile.specific_id="stalker_nebo_2";
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    t.mark_created(k);++h.revision;assert(t.update(local,h,{}).create.empty());
    local.rows={n};local.total=1;h.census.rows.clear();h.census.total=0;
    for(int i=0;i<5;++i){++h.revision;assert(t.update(local,h,{k}).withdraw.empty());}
    // A complete absence of a CST-owned human produces a retirement
    // request, never a physical withdrawal. Originals are not in owned.
    t.clear();h.owner=1;h.revision=1;h.census.rows.clear();h.census.total=0;
    local.rows={n};local.total=1;
    assert(t.update(local,h,{k}).retire_humans.empty());
    ++h.revision;assert(t.update(local,h,{k}).retire_humans.empty());
    ++h.revision;auto retired=t.update(local,h,{k});
    assert(retired.retire_humans.count(k)==1&&retired.withdraw.empty());
    ++h.revision;assert(t.update(local,h,{k}).retire_humans.empty());
    t.clear();h.revision=1;
    for(int i=0;i<4;++i){assert(t.update(local,h,{}).retire_humans.empty());++h.revision;}
    // Creation receipts survive incomplete census and a scope change.
    t.clear();h.revision=1;local.rows.clear();local.total=0;h.census.rows={n};h.census.total=1;
    assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);t.mark_created(k);
    local.complete=false;++h.revision;assert(t.update(local,h,{}).create.empty());
    local.complete=true;
    for(int i=0;i<3;++i){++h.revision;assert(t.update(local,h,{}).create.empty());}
    local.scope=h.census.scope="garbage";
    for(int i=0;i<3;++i){++h.revision;assert(t.update(local,h,{}).create.empty());}
    h.owner=2;h.revision=1;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    local.scope=h.census.scope="marsh";h.owner=1;
    // A previously existing NPC must be absent in two independent censuses.
    t.clear();h.census.rows={n};h.census.total=1;h.revision=1;
    local.rows={n};local.total=1;
    assert(t.update(local,h,{}).create.empty());
    local.rows.clear();local.total=0;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    auto collision=n;collision.section="other_stalker";collision.appearance={};
    local.rows={collision};local.total=1;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    local.rows.clear();local.total=0;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    // New host authority and a changed map invalidate prior absence.
    h.owner=2;h.revision=1;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    local.scope=h.census.scope="garbage";
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    // Death is explicit and authority-scoped. Temporary incomplete local
    // observations cannot erase it, and missing host rows are not deaths.
    t.clear();h.owner=3;h.revision=1;h.census.scope=local.scope="marsh";
    auto corpse=n;corpse.alive=0;corpse.appearance={};
    h.census.rows={corpse};h.census.total=1;
    assert(t.update(local,h,{}).create.empty());
    h.census.rows.clear();h.census.total=0;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    local.complete=false;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    local.complete=true;h.census.rows={n};h.census.total=1;
    for(int i=0;i<4;++i){++h.revision;assert(t.update(local,h,{}).create.empty());}
    // A changed scope alone cannot erase a known death in the tracker.
    local.scope=h.census.scope="garbage";
    for(int i=0;i<3;++i){++h.revision;assert(t.update(local,h,{}).create.empty());}
    // Fresh authority requires new confirmation, not the prior death history.
    h.owner=4;h.revision=1;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    // Duplicate and partial host records cannot establish a death.
    t.clear();h.revision=1;h.census.rows={corpse,corpse};h.census.total=2;
    assert(t.update(local,h,{}).create.empty());
    h.census.rows={corpse};h.census.total=1;h.census.complete=false;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    h.census.rows={n};h.census.complete=true;
    ++h.revision;assert(t.update(local,h,{}).create.empty());
    ++h.revision;assert(t.update(local,h,{}).create.count(k)==1);
    // Native graph routing requires a matching profile and neither loaded map.
    local.scope=h.census.scope="marsh";local.complete=h.census.complete=true;
    local.rows={n};local.total=1;
    auto destination=n;destination.level="garbage";destination.graph=20;
    h.census.rows={destination};h.census.total=1;
    assert(human_movable(n,destination,local,h.census));
    auto mismatch=destination;mismatch.appearance.profile.specific_id="different";
    assert(!human_movable(n,mismatch,local,h.census));
    mismatch=destination;mismatch.level="marsh";
    assert(!human_movable(n,mismatch,local,h.census));
    mismatch=destination;mismatch.online=1;mismatch.appearance={};
    assert(!human_movable(n,mismatch,local,h.census));
    mismatch=destination;mismatch.squad="group1";mismatch.appearance={};
    assert(!human_movable(n,mismatch,local,h.census));
    h.census.complete=false;
    assert(!human_movable(n,destination,local,h.census));
    h.census.complete=true;h.census.scope="garbage";
    assert(!human_movable(n,destination,local,h.census));
    // R3 carries native community and smart-terrain task state without a
    // full appearance profile. R4 carries both, preserving old R/R2 rows.
    auto native=n;native.appearance={};native.site="base";native.native_community=4;native.native_task=2;
    Census native_roster=local;native_roster.rows={native};native_roster.total=1;
    assert(valid(native_roster));
    std::ostringstream native_wire;write(native_wire,native_roster);
    std::istringstream native_input(native_wire.str());Census native_decoded;
    assert(read(native_input,native_decoded)&&native_decoded.rows[0].native_community==4&&native_decoded.rows[0].native_task==2);
    native=n;native.native_community=n.appearance.profile.community;
    native_roster.rows={native};assert(valid(native_roster));
    std::ostringstream both;write(both,native_roster);
    std::istringstream both_input(both.str());
    assert(read(both_input,native_decoded)&&native_decoded.rows[0].appearance.present&&native_decoded.rows[0].native_community==native.native_community);
    native.native_task=2;assert(!valid(native));
    native.native_task=0;native.native_community=65536;assert(!valid(native));
    std::cout<<"PASS human roster metadata, lifecycle, native faction wire and bounded route guards\n";
}
