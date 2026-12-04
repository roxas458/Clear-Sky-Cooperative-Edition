#include "../engine/cst_npc_binding.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
// Keep every check active in Debug and Release. MSVC Debug assert can
// open a modal dialog on an unattended runner; report a failing expression
// and source line instead of waiting for user interaction.
#undef assert
#define assert(expr) do { if (!(expr)) { std::cerr << "NPC binding check failed at line " << __LINE__ << ": " << #expr << std::endl; return 1; } } while (false)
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
    b.clear();host.kind=local.kind="mutant";
    host.alive=local.alive=1;host.detail.health=.75f;local.detail.health=.5f;
    assert(sample(1).pending==1&&sample(2).confirmed.size()==1);
    host.alive=0;host.detail.health=0.f;
    assert(sample(3).pending==1); // life change must be independently confirmed
    assert(sample(4).confirmed.size()==1);
    assert(!eligible(local,host)&&state_eligible(local,host));
    assert(sample(6).pending==1); // missed revision cannot authorize a change
    assert(sample(7).confirmed.size()==1);
    assert(b.update(1,8,"marsh",{},{local},now).confirmed.empty());
    assert(sample(9).pending==1);
    host.kind=local.kind="npc";
    assert(sample(10).excluded==1);
    host.kind=local.kind="mutant";host.detail.flags=4;
    assert(sample(11).excluded==1);
    host.detail.flags=0;host.detail.health=.5f;
    assert(sample(12).excluded==1);
    host.alive=1;local.alive=0;
    assert(sample(13).excluded==1); // no resurrection
    b.clear();local.alive=host.alive=1;host.detail.health=.75f;host.detail.speed=0;
    assert(sample(1).stationary.empty());
    assert(sample(2).stationary.count(7)==1);
    host.detail.speed=1.f;assert(sample(3).stationary.empty());
    host.detail.speed=0.f;assert(sample(4).stationary.empty());
    assert(sample(5).stationary.count(7)==1);
    host.x+=1.f;assert(sample(6).stationary.empty());
    assert(sample(7).stationary.count(7)==1);
    assert(sample(9).stationary.empty());
    assert(sample(10).stationary.count(7)==1);
    b.clear();host.detail.health=.75f;
    assert(sample(1).health_confirmed.empty());
    assert(sample(2).health_confirmed.count(7)==1);
    host.detail.health=.4f;assert(sample(3).health_confirmed.empty());
    assert(sample(4).health_confirmed.count(7)==1);
    assert(sample(6).health_confirmed.empty());
    // A stationary host must not hold its guest counterpart 1 m away.
    local=host;local.id=99;local.x=host.x+1.f;
    assert(!position_aligned(local,host));
    assert(!managed_route(local,host)); // mutant remains on the existing path
    local.x=host.x+.2f;assert(position_aligned(local,host));
    auto human_host=host;human_host.kind="npc";
    auto human_local=local;human_local.kind="npc";
    assert(managed_route(human_local,human_host)); // retain ownership at the deadband
    human_local.x=human_host.x+1.f;assert(managed_route(human_local,human_host));
    human_local.detail.flags=4;assert(!managed_route(human_local,human_host));human_local.detail.flags=0;
    human_local.x=human_host.x+81.f;assert(!managed_route(human_local,human_host));
    human_local.x=human_host.x;human_local.y=human_host.y+4.f;assert(!managed_route(human_local,human_host));
    human_local.y=human_host.y;human_local.alive=0;assert(!managed_route(human_local,human_host));
    // Direct correction rejects vertical differences > .6 m. The existing
    // validated graph route is now allowed within the former 6 m gap.
    local=host;local.id=99;local.y=host.y+1.f;
    cst_native::Step step;
    assert(!cst_native::step(local,host,step));
    assert(cst_native::follow_goal(local,host));
    local.y=host.y+3.f;assert(cst_native::follow_goal(local,host));
    local.y=host.y+4.f;assert(!cst_native::follow_goal(local,host));
    local=host;local.id=99;local.x=host.x+1.f;
    assert(cst_native::step(local,host,step)&&!cst_native::follow_goal(local,host));
    local.x=host.x+1.5f;assert(!cst_native::follow_goal(local,host));
    local.x=host.x+2.f;assert(cst_native::follow_goal(local,host));
    local.x=host.x+40.f;assert(cst_native::follow_goal(local,host));
    local.x=host.x+81.f;assert(!cst_native::follow_goal(local,host));
    local=host;local.id=99;local.y=host.y+1.f;local.detail.flags=4;
    assert(!cst_native::follow_goal(local,host));
    // Unseen exact identities are counted, not considered safe to delete.
    local=host;local.id=99;
    auto extra=local;extra.id=100;extra.detail.name="guest_extra";
    b.clear();b.update(1,1,"marsh",{{7,host}},{local,extra},now);
    assert(b.guest_only()==1);
    auto extra_duplicate=extra;extra_duplicate.id=101;
    b.update(1,2,"marsh",{{7,host}},{local,extra,extra_duplicate},now);
    assert(b.guest_only()==0);
    b.clear();assert(b.guest_only()==0);
    // Name replication is distinct from native identity and requires two
    // fresh, agreeing snapshots of an ordinary NPC with the same model.
    host.kind="npc";host.detail.display_name="Alex Test";
    local=host;local.id=99;local.detail.display_name="Guest Name";
    b.clear();assert(sample(1).name_confirmed.empty());
    assert(sample(2).name_confirmed.count(7)==1);
    host.detail.display_name="Another Name";
    assert(sample(3).name_confirmed.empty());
    assert(sample(4).name_confirmed.count(7)==1);
    local.detail.model="actors\\stalker_nebo\\stalker_nebo_2.ogf";
    assert(sample(5).confirmed.empty()&&b.model_mismatch()==1);
    local.detail.model=host.detail.model;
    auto wrong_model=local;wrong_model.id=100;
    wrong_model.detail.model="actors\\stalker_nebo\\stalker_nebo_2.ogf";
    assert(b.update(1,6,"marsh",{{7,host}},{local,wrong_model},now).confirmed.empty());
    assert(b.model_mismatch()==0);
    assert(sample(7).name_confirmed.empty());
    assert(sample(8).name_confirmed.count(7)==1);
    // Round trip raw localized engine bytes without whitespace or separator
    // corruption; retain support for old snapshots without the name field.
    auto detail=host.detail;detail.display_name="NPC \xc0\xe1 | test";
    std::ostringstream wire;cst_detail::write(wire,detail);
    std::istringstream read(wire.str());cst_detail::Detail decoded;
    assert(cst_detail::read(read,decoded)&&cst_detail::equal(detail,decoded));
    detail.display_name.clear();
    std::ostringstream legacy;cst_detail::write(legacy,detail);
    std::istringstream old(legacy.str());assert(cst_detail::read(old,decoded)&&decoded.display_name.empty());
    std::string name;
    assert(!cst_detail::display_name_decode("00",name));
    assert(!cst_detail::display_name_decode("0a",name));
    assert(!cst_detail::display_name_decode("xyz",name));
    assert(!cst_detail::display_name_decode(std::string(194,'a'),name));
    std::istringstream malformed(legacy.str()+" N 00");
    assert(!cst_detail::read(malformed,decoded));
    host.detail.profile={true,"stalker_template","stalker_nebo_1","ui_icon_nebo","characters_voice\\human",150,-20,1};
    local=host;local.id=99;local.detail.profile.rank=10;
    local.detail.profile.reputation=0;
    b.clear();assert(sample(1).profile_confirmed.empty());
    assert(sample(2).profile_confirmed.count(7)==1);
    host.detail.profile.rank=200;
    assert(sample(3).profile_confirmed.empty());
    assert(sample(4).profile_confirmed.count(7)==1);
    local.detail.profile.specific_id="stalker_nebo_2";
    assert(sample(5).profile_confirmed.empty()&&b.profile_mismatch()==1);
    local.detail.profile=host.detail.profile;
    local.detail.profile.voice="different_voice";
    assert(sample(6).profile_confirmed.empty()&&b.profile_mismatch()==1);
    // Name and profile fields round trip together and independently.
    detail=host.detail;
    std::ostringstream both;cst_detail::write(both,detail);
    std::istringstream read_both(both.str());
    assert(cst_detail::read(read_both,decoded)&&cst_detail::equal(detail,decoded));
    detail.display_name.clear();
    std::ostringstream only_profile;cst_detail::write(only_profile,detail);
    std::istringstream read_profile(only_profile.str());
    assert(cst_detail::read(read_profile,decoded)&&cst_detail::equal(detail,decoded));
    auto invalid_profile=detail.profile;
    invalid_profile.rank=-1;assert(!cst_detail::profile_ok(invalid_profile));
    invalid_profile=detail.profile;invalid_profile.community=256;
    assert(!cst_detail::profile_ok(invalid_profile));
    invalid_profile=detail.profile;invalid_profile.specific_id="../bad";
    assert(!cst_detail::profile_ok(invalid_profile));
    std::istringstream bad_profile(legacy.str()+" P profile specific 00 61 1 0 1");
    assert(!cst_detail::read(bad_profile,decoded));
    // Identical model and object name cannot override a different faction,
    // a missing profile or a different native squad assignment.
    local=host;local.id=99;host.detail.profile.community=2;
    b.clear();assert(sample(1).excluded==1&&sample(2).confirmed.empty());
    local.detail.profile=host.detail.profile;
    assert(sample(3).pending==1&&sample(4).name_confirmed.count(7)==1);
    local.detail.profile.present=false;
    assert(sample(5).excluded==1&&sample(6).name_confirmed.empty());
    local.detail.profile=host.detail.profile;
    assert(sample(7).pending==1&&sample(8).confirmed.size()==1);
    ++local.detail.squad;
    assert(sample(9).excluded==1);
    local.detail.squad=host.detail.squad;
    assert(sample(10).pending==1&&sample(11).confirmed.size()==1);
    // Aliases across sections and repeated local runtime IDs are ambiguous.
    auto alias=local;alias.id=100;alias.detail.section="another_section";
    assert(b.update(1,12,"marsh",{{7,host}},{local,alias},now).unmatched==1);
    alias.detail.name="other_native_name";alias.id=local.id;
    assert(b.update(1,13,"marsh",{{7,host}},{local,alias},now).unmatched==1);
    assert(b.update(1,14,"marsh",{{8,host}},{local},now).unmatched==1);
    assert(sample(15).pending==1&&sample(16).confirmed.size()==1);
    // A compatible new specific-character profile needs two fresh samples,
    // even if the native ID and mesh remain unchanged.
    host.detail.profile.specific_id=local.detail.profile.specific_id="stalker_variant_new";
    assert(sample(17).pending==1&&sample(18).name_confirmed.count(7)==1);
    // Known moving gait at near-zero speed is not an idle authorization.
    host.detail.speed=local.detail.speed=0;
    host.detail.locomotion=local.detail.locomotion=true;
    host.detail.stance=1;local.detail.stance=2;
    host.detail.gait=2;local.detail.gait=1;
    b.clear();assert(sample(1).stationary.empty());
    assert(sample(2).stationary.empty());
    assert(b.behavior().compared==1&&b.behavior().stance_diff==1&&
        b.behavior().gait_diff==1&&b.behavior().rest_diff==1);
    host.detail.gait=1;
    assert(sample(3).stationary.empty());
    assert(sample(4).stationary.count(7)==1);
    host.detail.stance=2;
    assert(sample(5).stationary.empty());
    assert(sample(6).stationary.count(7)==1);
    assert(b.behavior().stance_diff==0&&b.behavior().gait_diff==0);
    local.detail.locomotion=false;
    assert(sample(7).confirmed.size()==1&&b.behavior().unknown==1);
    b.clear();assert(!b.behavior().unknown&&!b.behavior().compared);
    // A protected story character sharing an engine name is an alias too.
    local.detail.locomotion=true;
    auto story_alias=local;story_alias.id=100;story_alias.detail.story=123;
    assert(b.update(1,1,"marsh",{{7,host}},{local,story_alias},now).unmatched==1);
    assert(sample(2).pending==1&&sample(3).confirmed.size()==1);
    // Rest animation requires two identical, stationary observations.
    b.clear();host.detail.rest_cycle="sit_idle_0";
    assert(sample(1).rest_confirmed.empty());
    assert(sample(2).rest_confirmed.count(7)==1);
    host.detail.rest_cycle="sleep_idle_0";
    assert(sample(3).rest_confirmed.empty());
    assert(sample(4).rest_confirmed.count(7)==1);
    host.detail.speed=.5f;
    assert(sample(5).rest_confirmed.empty());
    host.detail.speed=0;
    assert(sample(6).rest_confirmed.empty());
    assert(sample(7).rest_confirmed.count(7)==1);
    assert(sample(9).rest_confirmed.empty());
    assert(!cst_rest_animation::allowed("sit_attack_0"));
    assert(!cst_rest_animation::allowed("sit_begin_0"));
    assert(!cst_rest_animation::allowed("../sit_idle"));
    assert(!cst_rest_animation::allowed(std::string(65,'a')));
    assert(!cst_rest_animation::allowed("walk_fwd_0"));
    assert(cst_rest_animation::allowed("campfire_idle_0"));
    assert(cst_rest_animation::transition_allowed("sit_begin_0"));
    assert(!cst_rest_animation::transition_allowed("sit_attack_begin"));
    assert(!cst_rest_animation::transition_allowed("run_start"));
    assert(cst_rest_animation::sample_phase(2.f,4.f,false)==500);
    assert(cst_rest_animation::sample_phase(4.f,4.f,false)==0);
    assert(cst_rest_animation::sample_phase(4.f,4.f,true)==999);
    assert(cst_rest_animation::sample_phase(1.f,0.f,true)==1000);
    assert(std::abs(cst_rest_animation::correction(.95f,50,false,false)-.08f)<.001f);
    assert(cst_rest_animation::correction(.8f,200,true,false)==0.f);
    assert(!cst_rest_animation::confirmed("sit_begin_0","sit_begin_0",500,200));
    assert(!cst_rest_animation::confirmed("sit_begin_0","sit_begin_0",1000,200));
    assert(cst_rest_animation::confirmed("sit_begin_0","sit_begin_0",100,200));
    b.clear();host.detail.rest_cycle="sit_begin_0";host.detail.rest_phase=100;
    assert(sample(1).rest_confirmed.empty());host.detail.rest_phase=250;
    assert(sample(2).rest_confirmed.count(7)==1);host.detail.rest_phase=50;
    assert(sample(3).rest_confirmed.empty());
    auto phased=host.detail;
    std::ostringstream phase_wire;cst_detail::write(phase_wire,phased);
    std::istringstream phase_read(phase_wire.str());cst_detail::Detail phase_decoded;
    assert(cst_detail::read(phase_read,phase_decoded)&&cst_detail::equal(phased,phase_decoded));
    auto invalid_phase=phased;invalid_phase.rest_phase=1001;
    assert(!cst_detail::valid(invalid_phase));
    using cst_rest_animation::Activity;
    assert(cst_rest_animation::activity("sit_guitar_0")==Activity::Music);
    assert(cst_rest_animation::activity("harmonica_play_0")==Activity::Music);
    assert(cst_rest_animation::activity("eat_idle_0")==Activity::Meal);
    assert(cst_rest_animation::activity("drink_0")==Activity::Meal);
    assert(cst_rest_animation::activity("talk_idle_0")==Activity::Conversation);
    assert(cst_rest_animation::activity("gesture_wave_0")==Activity::Gesture);
    assert(cst_rest_animation::activity("repair_idle_0")==Activity::Chores);
    assert(cst_rest_animation::activity("guitar_attack_0")==Activity::None);
    assert(cst_rest_animation::activity("../guitar")==Activity::None);
    assert(!cst_rest_animation::clip_allowed("guitar_aim_idle"));
    assert(!cst_rest_animation::clip_allowed("sit_draw_begin"));
    assert(cst_rest_animation::clip_allowed("guitar_begin_0"));
    assert(cst_rest_animation::transition_allowed("guitar_begin_0"));
    assert(!cst_rest_animation::transition_allowed("guitar_idle_0"));
    b.clear();local.x=host.x;local.y=host.y;local.z=host.z;
    local.detail.speed=host.detail.speed=0;
    local.detail.flags=0;host.detail.flags=1;
    host.detail.rest_cycle="guitar_idle_0";host.detail.rest_phase=100;
    assert(activity_eligible(local,host)&&!state_eligible(local,host));
    assert(sample(1).script_visual.empty());
    auto visual=sample(2);
    assert(visual.script_visual.size()==1&&visual.confirmed.empty());
    host.detail.flags=3;
    assert(sample(3).script_visual.empty());
    host.detail.flags=1;
    assert(sample(4).script_visual.empty());
    assert(sample(5).script_visual.size()==1);
    local.detail.flags=1;
    assert(sample(6).script_visual.empty());
    local.detail.flags=0;
    assert(sample(7).script_visual.empty());
    assert(sample(8).script_visual.size()==1);
    assert(sample(10).script_visual.empty());
    local.x+=2.f;
    assert(sample(11).script_visual.empty());
    local.x=host.x;
    assert(sample(12).script_visual.empty());
    assert(sample(13).script_visual.size()==1);
    auto duplicate_activity=local;duplicate_activity.id=local.id+1;
    assert(b.update(1,14,"marsh",{{7,host}},{local,duplicate_activity},now).script_visual.empty());
    assert(sample(15).script_visual.empty());
    cst_npc_props::Sections props;
    assert(cst_npc_props::decode("-",props)&&props.empty());
    assert(!cst_npc_props::decode("",props));
    assert(cst_npc_props::decode("bread,guitar,harmonica",props)&&props.size()==3);
    assert(!cst_npc_props::decode("guitar,bread",props));
    assert(!cst_npc_props::decode("guitar,guitar",props));
    assert(!cst_npc_props::decode("../guitar",props));
    assert(!cst_npc_props::decode("a,b,c,d",props));
    assert(cst_npc_props::encode({"guitar","bread","harmonica","z"})=="bread,guitar,harmonica");
    b.clear();host.detail.flags=local.detail.flags=0;
    host.detail.props="guitar";host.detail.rest_cycle="guitar_idle_0";host.detail.rest_phase=200;
    assert(sample(1).props_visual.empty());
    assert(sample(2).props_visual.size()==1);
    host.detail.props="-";
    assert(sample(3).props_visual.empty());
    assert(sample(4).props_visual.size()==1);
    host.detail.props.clear();
    assert(sample(5).props_visual.empty()&&sample(6).props_visual.empty());
    host.detail.props="guitar";host.detail.flags=1;
    assert(sample(7).props_visual.empty());
    auto prop_visual=sample(8);
    assert(prop_visual.props_visual.size()==1&&prop_visual.confirmed.empty());
    auto prop_detail=host.detail;
    std::ostringstream prop_wire;cst_detail::write(prop_wire,prop_detail);
    std::istringstream prop_read(prop_wire.str());cst_detail::Detail prop_decoded;
    assert(cst_detail::read(prop_read,prop_decoded)&&cst_detail::equal(prop_detail,prop_decoded));
    prop_detail.rest_cycle.clear();prop_detail.rest_phase=cst_rest_animation::unknown_phase;
    std::ostringstream prop_only;cst_detail::write(prop_only,prop_detail);
    std::istringstream prop_only_read(prop_only.str());
    assert(cst_detail::read(prop_only_read,prop_decoded)&&cst_detail::equal(prop_detail,prop_decoded));
    std::cout<<"PASS NPC identity, locomotion agreement, idle transitions and alias guards\n";
}
