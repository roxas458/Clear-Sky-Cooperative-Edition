#include "../src/cst_story.hpp"
#include "../src/cst_quest_progress.hpp"
#include "../src/cst_quest_execution.hpp"
#include <cassert>
#include <iostream>

int main(){
    using namespace cst_story;
    Store store;
    auto submit=[&](unsigned id,const char* data){
        std::istringstream input(data);
        return store.submit(id,1,"marsh",input);
    };
    assert(submit(1,"marsh 1 - 2 completed 0 0 22 side 1 0 2")=="OK STORYSCAN");
    assert(submit(2,"marsh 1 - 1 completed 0 0 21")=="OK STORYSCAN");
    Snapshot view;
    assert(parse(store.view(1,2),view));
    auto report=cst_quest::summarize(view);
    assert(report.completed==1&&report.shared_completed==0&&report.rows.size()==1);
    assert(report.rows[0].different==1&&report.rows[0].matched==1);
    assert(submit(2,"marsh 1 - 1 completed 0 0 22")=="OK STORYSCAN");
    assert(parse(store.view(1,2),view));
    assert(cst_quest::summarize(view).shared_completed==1);
    store.remove(2);
    assert(parse(store.view(1,2),view));
    report=cst_quest::summarize(view);
    assert(report.shared_completed==0&&report.rows[0].unavailable==1);
    assert(submit(2,"marsh 0 - 1 completed 0 0 22")=="OK STORYSCAN");
    assert(parse(store.view(1,2),view));
    assert(cst_quest::summarize(view).shared_completed==0);
    // Optional native info flags are transmitted in the journal and
    // cannot be mistaken for an aligned full story if they differ.
    auto host=view.members.at(1).journal;
    host.flags_observed=host.flags_complete=true;
    host.flags={"intro_done","base_open"};
    auto guest=host;guest.flags.erase("base_open");
    auto flags=compare_flags(host,guest);
    assert(flags.available&&flags.complete&&flags.matched==1&&flags.host_only==1);
    assert(!full_aligned(host,guest));
    guest=host;assert(full_aligned(host,guest));
    guest.flags_complete=false;assert(!full_aligned(host,guest));
    guest.flags_observed=false;guest.flags_complete=false;guest.flags.clear();
    assert(!compare_flags(host,guest).available&&!full_aligned(host,guest));
    std::ostringstream wire;write(wire,host);
    Journal decoded;std::istringstream input(wire.str());
    assert(read(input,decoded)&&decoded==host);
    std::istringstream invalid("marsh 1 - 0 F 1 2 duplicate duplicate");
    assert(!read(invalid,decoded));
    std::istringstream excessive("marsh 1 - 0 F 1 385");
    assert(!read(excessive,decoded));
    std::istringstream legacy("marsh 1 - 0");assert(read(legacy,decoded)&&!decoded.flags_observed);
    std::istringstream hwire(wire.str());assert(store.submit(1,1,"marsh",hwire)=="OK STORYSCAN");
    std::istringstream gwire(wire.str());assert(store.submit(2,1,"marsh",gwire)=="OK STORYSCAN");
    assert(parse(store.view(1,2),view)&&view.members.at(1).journal==host&&view.members.at(2).journal==host);
    const auto revision=store.revision;
    std::istringstream duplicate(wire.str());assert(store.submit(1,1,"marsh",duplicate)=="OK STORYSCAN");
    assert(store.revision==revision);
    auto next=host;next.flags.insert("script_event_done");next.flags.erase("base_open");
    const auto event_cursor=store.next_event;
    std::ostringstream next_wire;write(next_wire,next);
    std::istringstream next_input(next_wire.str());
    assert(store.submit(1,1,"marsh",next_input)=="OK STORYSCAN");
    assert(store.next_event==event_cursor+2);
    assert(parse(store.view(1,2),view)&&view.events.back().kind=="flag_off");
    std::istringstream retry(next_wire.str());assert(store.submit(1,1,"marsh",retry)=="OK STORYSCAN");
    assert(store.next_event==event_cursor+2);
    next.flags_complete=false;next.flags.clear();
    std::ostringstream partial_wire;write(partial_wire,next);
    std::istringstream partial_input(partial_wire.str());
    assert(store.submit(1,1,"marsh",partial_input)=="OK STORYSCAN");
    assert(store.next_event==event_cursor+2);
    // Gate never issues a transition; the native manager remains the
    // sole execution path. Missing/partial/stale views fail open.
    cst_quest_execution::Gate gate;
    const auto now=Clock::now();
    Snapshot snapshot;snapshot.host=1;snapshot.total=2;snapshot.revision=10;
    Journal j;j.map="marsh";j.complete=true;j.tasks["intro"]={0,1,"11"};
    snapshot.members[1]={j,false,now};
    assert(gate.permits("marsh","intro",0,2,1,now));
    gate.enable(true);gate.publish(snapshot,"marsh",now);
    assert(!gate.permits("marsh","intro",0,2,1,now));
    assert(gate.permits("marsh","intro",0,2,0,now));
    assert(gate.permits("cordon","intro",0,2,1,now));
    assert(gate.permits("marsh","intro",0,3,1,now));
    assert(gate.permits("marsh","missing",0,2,1,now));
    assert(gate.permits("marsh","intro",0,2,1,now+std::chrono::seconds(3)));
    snapshot.revision++;snapshot.members[1].journal.tasks["intro"].goals="12";
    gate.publish(snapshot,"marsh",now);
    assert(gate.permits("marsh","intro",0,2,1,now));
    snapshot.revision++;snapshot.members[1].journal.tasks["intro"].goals="11";
    snapshot.members[1].journal.complete=false;gate.publish(snapshot,"marsh",now);
    assert(gate.permits("marsh","intro",0,2,1,now));
    snapshot.members[1].journal.complete=true;gate.publish(snapshot,"marsh",now);
    assert(!gate.permits("marsh","intro",0,2,1,now));
    gate.enable(false);assert(gate.permits("marsh","intro",0,2,1,now));
    // A replacement host must establish a new baseline. Old guest
    // observations cannot produce synthetic script or task transitions.
    store.host_changed();
    assert(store.members.empty()&&store.events.empty());
    const auto baseline_cursor=store.next_event;
    std::istringstream replacement(wire.str());
    assert(store.submit(2,2,"marsh",replacement)=="OK STORYSCAN");
    assert(store.next_event==baseline_cursor);
    assert(parse(store.view(2,2),view));
    auto campaign_report=cst_quest::campaign(view);
    assert(campaign_report.available&&campaign_report.aligned==1&&campaign_report.waiting==1);
    auto peer=host;peer.tasks["side"]={1,0,"0"};
    view.members[1]={peer,false,now};
    campaign_report=cst_quest::campaign(view);
    assert(campaign_report.synchronized()&&campaign_report.ready==0);
    view.members[1].journal.flags.erase("base_open");
    campaign_report=cst_quest::campaign(view);
    assert(campaign_report.aligned==1&&campaign_report.different==1);
    view.members[1].journal.flags_complete=false;
    campaign_report=cst_quest::campaign(view);
    assert(campaign_report.waiting==1&&!campaign_report.different);
    view.members[1].journal=host;view.members[1].journal.map="cordon";
    assert(cst_quest::campaign(view).waiting==1);
    view.members[2].journal.flags_observed=false;
    view.members[2].journal.flags_complete=false;
    view.members[2].journal.flags.clear();
    assert(!cst_quest::campaign(view).available);
    std::cout<<"PASS journal serialization, native flags, campaign readiness and host replacement\n";
}
