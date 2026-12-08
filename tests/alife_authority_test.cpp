#include "../engine/csce_alife_authority.hpp"
#include "../engine/csce_npc_detail.hpp"
#include <iostream>
#define CHECK(x) do { if(!(x)) {std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;} } while(0)
using namespace csce_authority;
Row npc(const char* name,const char* squad="-"){
    Row r;r.kind="npc";r.section="stalker";r.name=name;r.level="marsh";
    r.graph=7;r.team=1;r.alive=1;r.squad=squad;return r;
}
Row group(){
    Row r;r.kind="squad";r.section="online_offline_group";r.name="group1";
    r.level="marsh";r.graph=7;r.team=1;r.alive=1;r.members=2;return r;
}
Census census(){
    Census c;c.scope="marsh";c.guid0=123;c.guid1=456;c.vertices=100;
    c.rows={npc("one","group1"),npc("two","group1"),group(),npc("free")};
    c.total=static_cast<unsigned>(c.rows.size());c.complete=c.areas_complete=true;
    c.areas={{"marsh",1,3,0,0,1}};
    return c;
}
int main(){
    auto a=census(),b=a;
    History h;Snapshot s{1,1,a};
    CHECK(csce_zone::valid(a));
    CHECK(h.observe(s)&&h.confirmed.empty()&&h.events.empty());
    ++s.revision;CHECK(h.observe(s)&&h.confirmed.size()==4);
    CHECK(!h.observe(s));
    b.rows[3].online=1;b.areas[0].online=1;
    CHECK(switch_candidate(a.rows[3],b.rows[3],"marsh"));
    auto protected_row=b.rows[3];protected_row.story=99;
    CHECK(!switch_candidate(a.rows[3],protected_row,"marsh"));
    CHECK(!switch_candidate(a.rows[3],b.rows[3],"cordon"));
    auto report=compare(a,b,h);
    CHECK(report.complete&&report.matched==4&&report.online_diff==1);
    CHECK(report.groups==1&&report.groups_aligned==1);
    s.census=b;++s.revision;CHECK(h.observe(s));
    CHECK(h.events.back().type=="online"&&h.confirmed.size()==3);
    ++s.revision;CHECK(h.observe(s)&&h.confirmed.size()==4);
    auto changed=b;changed.rows[1].squad="-";
    CHECK(compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[1].site="base";
    CHECK(compare(a,changed,h).site_diff==1&&compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[1].level="cordon";
    CHECK(compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[1].team=2;
    CHECK(compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[1].online=1;
    CHECK(compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[2].site="base";
    CHECK(compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[1].name="one";changed.rows[1].section="other_stalker";
    CHECK(compare(a,changed,h).ambiguous==2&&compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[1].story=2;
    CHECK(compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows[1]=changed.rows[0];
    CHECK(compare(a,changed,h).ambiguous==1&&compare(a,changed,h).groups_aligned==0);
    changed=b;changed.rows.pop_back();changed.total=3;changed.areas[0].live=2;changed.areas[0].online=0;
    s.census=changed;++s.revision;CHECK(h.observe(s));
    CHECK(h.events.back().type=="unregistered");
    CHECK(compare(a,changed,h).extra==1);
    s.census=b;++s.revision;CHECK(h.observe(s));
    CHECK(h.events.back().type=="registered"&&compare(changed,b,h).missing==1);
    s.census.complete=false;++s.revision;CHECK(!h.observe(s)&&h.events.empty());
    CHECK(!compare(a,s.census,h).complete&&compare(a,s.census,h).missing==0);
    s.census=a;++s.revision;CHECK(h.observe(s)&&h.confirmed.empty());
    s.revision+=2;CHECK(h.observe(s)&&h.confirmed.empty()&&h.events.empty());
    ++s.revision;CHECK(h.observe(s)&&h.confirmed.size()==4);
    ++s.owner;++s.revision;CHECK(h.observe(s)&&h.confirmed.empty());
    ++s.revision;s.census.guid1=999;CHECK(h.observe(s)&&h.confirmed.empty());
    CHECK(!compare(a,s.census,h).complete);

    History authority;Snapshot newest{20,1,a};
    CHECK(authority.observe(newest));
    ++newest.revision;CHECK(authority.observe(newest)&&authority.confirmed.size()==4);
    auto partial=newest;partial.revision++;partial.census.complete=false;
    CHECK(!authority.observe(partial)&&authority.confirmed.empty());
    CHECK(!authority.observe(newest)); // delayed full snapshot
    newest.revision=23;CHECK(authority.observe(newest)&&authority.confirmed.empty());
    ++newest.revision;CHECK(authority.observe(newest)&&authority.confirmed.size()==4);
    auto alias=newest;alias.revision++;alias.census.rows[1].name="one";
    alias.census.rows[1].section="other_stalker";
    CHECK(!authority.observe(alias)&&authority.confirmed.empty());
    CHECK(!compare(a,alias.census,authority).complete);
    CHECK(!authority.observe(newest));
    newest.owner=2;newest.revision=26;
    CHECK(authority.observe(newest)&&authority.confirmed.empty());
    ++newest.revision;CHECK(authority.observe(newest)&&authority.confirmed.size()==4);
    auto previous=newest;previous.owner=1;--previous.revision;
    CHECK(!authority.observe(previous)&&authority.owner==2);
    authority.clear();CHECK(authority.observe(Snapshot{1,1,a}));
    csce_zone::Store world;
    std::ostringstream wire_zone;csce_zone::write(wire_zone,a);
    std::istringstream input1(wire_zone.str());
    CHECK(world.submit(1,1,"marsh",input1)=="OK ZONEPUT");
    const auto rev=world.revision;
    world.at-=std::chrono::seconds(6);
    std::istringstream input2(wire_zone.str());
    CHECK(world.submit(1,1,"marsh",input2)=="OK ZONEPUT"&&world.revision==rev+2);
    const auto renewed=world.revision;
    std::istringstream forbidden(wire_zone.str());
    CHECK(world.submit(2,1,"marsh",forbidden)=="ERR host_only"&&world.revision==renewed);

    std::map<unsigned,std::vector<unsigned>> graph{{0,{1,2}},{1,{0,3}},{2,{4}},{3,{5}},{4,{5}}};
    auto neighbors=[&](unsigned v){return graph[v];};
    auto allowed=[](unsigned v){return v!=1&&v<=5;};
    CHECK(first_hop(0,5,neighbors,allowed)==2);
    CHECK(first_hop(0,5,neighbors,allowed,256,2)==no_hop);
    CHECK(first_hop(0,5,neighbors,allowed,2,8)==no_hop);
    CHECK(first_hop(0,0,neighbors,allowed)==no_hop);
    CHECK(first_hop(0,1,neighbors,allowed)==no_hop);

    csce_detail::Detail d;
    std::istringstream modern("D 0 stalker one actors\\stalker_nebo\\stalker_nebo_1.ogf 0.3 0.7 X 1 1 0 2 A 2 3");
    CHECK(csce_detail::read(modern,d)&&d.extended&&d.locomotion&&d.stance==2&&d.gait==3);
    std::ostringstream wire;csce_detail::write(wire,d);
    csce_detail::Detail roundtrip;std::istringstream back(wire.str());
    CHECK(csce_detail::read(back,roundtrip)&&csce_detail::equal(d,roundtrip));
    std::istringstream legacy("D 0 stalker one actors\\stalker_nebo\\stalker_nebo_1.ogf 0.3 0.7 X 1 1 0 2");
    CHECK(csce_detail::read(legacy,roundtrip)&&!roundtrip.locomotion);
    std::istringstream invalid("D 0 stalker one actors\\stalker_nebo\\stalker_nebo_1.ogf 0.3 0.7 X 1 1 0 2 A 3 4");
    CHECK(!csce_detail::read(invalid,roundtrip));
    // Combined extensions must round-trip in canonical X, A, N, P order.
    d.display_name="Stalker One";
    d.profile={true,"template_one","specific_one","icon_one","voice_one",10,0,1};
    CHECK(csce_detail::valid(d));
    std::ostringstream combined;csce_detail::write(combined,d);
    std::istringstream input_combined(combined.str());
    CHECK(csce_detail::read(input_combined,roundtrip)&&csce_detail::equal(d,roundtrip));
    d.locomotion=false;d.stance=d.gait=0;
    std::ostringstream no_gait;csce_detail::write(no_gait,d);
    std::istringstream input_no_gait(no_gait.str());
    CHECK(csce_detail::read(input_no_gait,roundtrip)&&csce_detail::equal(d,roundtrip));
    d.display_name.clear();
    std::ostringstream profile_only;csce_detail::write(profile_only,d);
    std::istringstream input_profile_only(profile_only.str());
    CHECK(csce_detail::read(input_profile_only,roundtrip)&&csce_detail::equal(d,roundtrip));
    std::istringstream duplicate(combined.str()+" N 61");
    CHECK(!csce_detail::read(duplicate,roundtrip));
    std::cout<<"PASS: lifecycle revisions, full snapshots, protected objects, exact groups, route bounds and native locomotion wire compatibility\n";
}
