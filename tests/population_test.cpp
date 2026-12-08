#include "../engine/csce_population.hpp"
#include <cassert>
#include <iostream>
using namespace csce_zone;
int main(){
    Census h;h.scope="marsh";h.guid0=1;h.guid1=2;h.vertices=50;h.complete=true;
    Row n{"npc","stalker","stalker0007","marsh","-","squad0001",0,10,1,1,1,0,0};
    Row s{"squad","squad","squad0001","marsh","-","-",0,10,1,1,1,1,0};
    Row m{"mutant","dog","dog0008","cordon","-","-",0,12,2,0,1,0,1};
    h.rows={n,s,m};h.total=3;
    auto g=h;
    auto r=csce_population::compare(g,h);
    assert(r.ready&&r.kinds[0].matched==1&&r.kinds[1].matched==1&&r.kinds[2].matched==1);
    g.rows[0].online=0;
    r=csce_population::compare(g,h);
    assert(r.ready&&r.online_only==1&&!r.kinds[0].missing&&!r.kinds[0].extra);
    g.rows[0].squad="-";g.rows[1].members=0;
    r=csce_population::compare(g,h);assert(r.ready&&r.squad_mismatch==2);
    g=h;g.rows.pop_back();g.total=2;
    r=csce_population::compare(g,h);assert(r.ready&&r.kinds[1].missing==1);
    g=h;auto extra=m;extra.name="dog0009";g.rows.push_back(extra);g.total=4;
    r=csce_population::compare(g,h);assert(r.ready&&r.kinds[1].extra==1);
    g=h;g.rows[2].section="boar";
    r=csce_population::compare(g,h);assert(r.ready&&!r.kinds[1].missing&&!r.kinds[1].extra&&r.kinds[1].ambiguous>0);
    g=h;g.rows.push_back(m);g.total=4;
    r=csce_population::compare(g,h);assert(r.ready&&r.kinds[1].ambiguous==1);
    g=h;g.rows[0].squad="missing_squad";
    assert(!csce_population::compare(g,h).ready);
    g=h;g.rows[1].members=2;
    assert(!csce_population::compare(g,h).ready);
    g=h;g.complete=false;assert(!csce_population::compare(g,h).ready);
    g=h;g.guid1=3;assert(!csce_population::compare(g,h).ready);
    g=h;g.scope="cordon";assert(!csce_population::compare(g,h).ready);
    // Equal global headcounts can conceal different levels and factions.
    g=h;g.rows[0].level="cordon";g.rows[0].team=2;
    r=csce_population::compare(g,h);
    assert(r.ready&&r.kinds[0].matched==1&&r.area_mismatch==2&&r.team_mismatch==1);
    g=h;g.rows[0].alive=0;
    r=csce_population::compare(g,h);assert(r.ready&&r.area_mismatch==1&&r.life_mismatch==1);
    // Only the supported offline free human subset carries R2 metadata.
    Census host=h;host.rows={n};host.total=1;
    auto& human=host.rows[0];human.squad="-";human.level="cordon";human.online=0;
    auto& d=human.appearance;
    d.present=d.extended=true;d.section=human.section;d.name=human.name;
    d.display_name="Host NPC";d.model="actors\\stalker_nebo\\stalker_nebo_1.ogf";
    d.profile={true,"stalker_template","stalker_nebo_1","ui_icon_nebo","voice_nebo",150,-20,1};
    assert(human_appearance(human));
    g=host;r=csce_population::compare(g,host);
    assert(r.ready&&r.profile_compared==1&&!r.profile_mismatch&&!r.area_mismatch);
    auto& gd=g.rows[0].appearance;gd.display_name="Guest NPC";
    gd.model="actors\\stalker_nebo\\stalker_nebo_2.ogf";gd.profile.community=2;
    r=csce_population::compare(g,host);
    assert(r.ready&&r.profile_compared==1&&r.name_mismatch==1&&r.model_mismatch==1&&
        r.profile_mismatch==1&&r.faction_mismatch==1);
    g.rows[0].appearance={};
    r=csce_population::compare(g,host);
    assert(r.ready&&r.profile_unavailable==1&&!r.profile_compared&&!r.model_mismatch);
    // The same declared group size can hide a substituted member.
    auto guest=h;
    guest.rows[0].name="stalker0008";
    r=csce_population::compare(guest,h);
    assert(r.ready&&r.rosters_mismatch==1);
    auto stationed=h;stationed.rows[0].site="base1";
    guest=stationed;guest.rows[0].site="base2";
    r=csce_population::compare(guest,stationed);
    assert(r.ready&&r.sites_mismatch==2&&r.site_mismatch==1);
    guest=stationed;guest.rows[0].name="stalker0008";
    r=csce_population::compare(guest,stationed);
    assert(r.ready&&r.sites_mismatch==1&&r.rosters_mismatch==1);
    // Identical engine teams can conceal different native communities.
    stationed.rows[0].native_community=4;stationed.rows[0].native_task=2;
    guest=stationed;guest.rows[0].native_community=5;guest.rows[0].native_task=1;
    r=csce_population::compare(guest,stationed);
    assert(r.ready&&!r.team_mismatch&&r.native_faction_compared==1&&r.native_faction_diff==1&&
        r.native_task_compared==1&&r.native_task_diff==1);
    guest.rows[0].native_community=-1;guest.rows[0].native_task=0;
    r=csce_population::compare(guest,stationed);
    assert(r.ready&&r.native_faction_unknown==1&&!r.native_faction_diff&&!r.native_task_compared);
    // Partial detailed scans can still compare independently complete area
    // summaries, but never assert missing entities or authorize changes.
    Census partial=h;partial.complete=false;partial.areas_complete=true;
    partial.areas={{"marsh",1,1,1,0,1},{"cordon",2,1,0,0,0}};
    Census local=partial;local.rows.pop_back();local.rows[0].graph=11;
    r=csce_population::compare(local,partial);
    assert(!r.ready&&r.sample_ready&&r.area_ready&&r.summary_mismatch==0);
    assert(r.sample_matched==2&&r.sample_conflicts==1&&r.sample_host_only==1);
    assert(!r.kinds[1].missing&&!r.kinds[1].extra);
    local.areas[1].online=1;r=csce_population::compare(local,partial);
    assert(r.area_ready&&r.summary_mismatch==1);
    local.guid0=99;r=csce_population::compare(local,partial);
    assert(!r.ready&&!r.sample_ready&&!r.area_ready);
    g=h;g.rows[0].graph=11;r=csce_population::compare(g,h);
    assert(r.ready&&r.graph_mismatch==1);
    g=stationed;g.rows[0].site="-";g.rows[0].native_task=0;
    r=csce_population::compare(g,stationed);
    assert(r.ready&&r.sites_mismatch==1&&r.guest_sites.empty());
    auto sampled_host=stationed;sampled_host.complete=false;
    auto sampled_guest=sampled_host;sampled_guest.rows[0].native_community=5;
    sampled_guest.rows[0].native_task=1;
    r=csce_population::compare(sampled_guest,sampled_host);
    assert(!r.ready&&r.sample_ready&&r.sample_faction_checked==1&&r.sample_faction_diff==1);
    assert(r.sample_task_checked==1&&r.sample_task_diff==1);
    sampled_guest.rows[0].native_community=-1;sampled_guest.rows[0].native_task=0;
    r=csce_population::compare(sampled_guest,sampled_host);
    assert(r.sample_faction_unknown==1&&!r.sample_faction_diff&&!r.sample_task_checked);
    // Complete registry evidence distinguishes missing people from those
    // who exist but are assigned to another map.
    csce_population::History history;
    Snapshot snap;snap.owner=1;snap.revision=1;snap.census=h;
    auto different=h;different.rows[0].level="cordon";
    const auto now=Clock::now();
    r=history.update(different,snap,now);
    assert(r.ready&&r.host_here_guest_elsewhere==1&&!r.stable_displaced);
    r=history.update(different,snap,now);assert(!r.stable_displaced);
    ++snap.revision;assert(!history.update(different,snap,now).stable_displaced);
    ++snap.revision;assert(history.update(different,snap,now).stable_displaced==1);
    assert(!history.update(h,snap,now).stable_displaced);
    assert(!history.update(different,snap,now).stable_displaced);
    ++snap.revision;assert(!history.update(different,snap,now).stable_displaced);
    ++snap.revision;different.complete=false;
    assert(!history.update(different,snap,now).ready);
    different.complete=true;++snap.revision;
    assert(!history.update(different,snap,now).stable_displaced);
    // Independent missing and extra identities, with coherent squad links.
    auto replaced=h;replaced.rows[0].name="stalker0099";
    snap.revision=1;snap.owner=2;
    assert(!history.update(replaced,snap,now).stable_missing);
    ++snap.revision;assert(!history.update(replaced,snap,now).stable_extra);
    ++snap.revision;r=history.update(replaced,snap,now);
    assert(r.stable_missing==1&&r.stable_extra==1&&!r.stable_displaced);
    snap.revision+=2;assert(!history.update(replaced,snap,now).stable_missing);
    ++snap.revision;assert(!history.update(replaced,snap,now+std::chrono::seconds(4)).stable_extra);
    // Large complete and partial catalogues use the same identity indices.
    Census many=h;many.rows.clear();many.vertices=2000;
    const unsigned sample_size=(std::min)(1024u,csce_zone::row_limit);
    for(unsigned i=0;i<sample_size;++i){
        auto row=n;row.name="npc_"+std::to_string(i);row.squad="-";
        row.site="base1";row.graph=i;many.rows.push_back(std::move(row));
    }
    many.total=static_cast<unsigned>(many.rows.size());
    auto mirrored=many;
    std::reverse(mirrored.rows.begin(),mirrored.rows.end());
    auto full=csce_population::compare(mirrored,many);
    assert(full.ready&&full.sample_ready&&full.sample_matched==sample_size);
    assert(full.kinds[0].matched==sample_size&&!full.kinds[0].missing&&!full.kinds[0].extra);
    assert(!full.sites_mismatch&&!full.rosters_mismatch);
    mirrored.rows.pop_back();--mirrored.total;
    full=csce_population::compare(mirrored,many);
    assert(full.ready&&full.kinds[0].missing==1&&full.sample_host_only==1);
    mirrored.complete=false;
    full=csce_population::compare(mirrored,many);
    assert(!full.ready&&full.sample_ready&&full.sample_host_only==1&&!full.kinds[0].missing);
    // Expired duplicate snapshots cannot seed three independent samples.
    csce_population::History delayed;
    snap.owner=3;snap.revision=20;
    assert(!delayed.update(replaced,snap,now).stable_missing);
    auto later=now+std::chrono::seconds(4);
    assert(!delayed.update(replaced,snap,later).stable_missing);
    auto stale=snap;stale.revision=19;
    assert(!delayed.update(replaced,stale,later).stable_missing);
    ++snap.revision;assert(!delayed.update(replaced,snap,later).stable_missing);
    ++snap.revision;assert(!delayed.update(replaced,snap,later).stable_missing);
    ++snap.revision;assert(delayed.update(replaced,snap,later).stable_missing==1);
    std::cout<<"PASS population comparison, partial faction diagnostics and exact roster coverage\n";
}
