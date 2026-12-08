#include "../src/csce_quest_progress.hpp"
#include <cassert>
#include <iostream>
#include <map>
struct Task {unsigned type,active;std::string goals;};
struct Journal {std::string map="marsh",active="intro";bool complete=true;std::map<std::string,Task> tasks;};
struct Member {Journal journal;};
struct Snapshot {unsigned host=1,total=2;std::map<unsigned,Member> members;};
int main(){
    using namespace csce_quest;
    Snapshot s;assert(!summarize(s).available);
    Journal h;h.tasks={{"intro",{0,1,"12"}},{"done",{0,0,"22"}},{"failed",{0,0,"00"}},{"side",{1,0,"2"}}};
    s.members[1]={h};auto r=summarize(s);
    assert(r.available&&r.active==1&&r.completed==1&&r.failed==1&&r.rows.size()==3);
    assert(r.shared_completed==0&&r.rows[0].unavailable==1);
    s.members[2]={h};r=summarize(s);assert(r.shared_completed==1);
    assert(summarize(s,1).shared_completed==1&&summarize(s,1).rows.size()==1);
    s.members[2].journal.tasks.erase("side");assert(summarize(s,1).shared_completed==0);
    s.members[2].journal.tasks["done"].active=1;
    assert(summarize(s).shared_completed==1);
    s.members[2].journal.tasks["done"].goals="21";
    r=summarize(s);assert(r.shared_completed==0&&r.rows[0].different==1);
    s.members[2].journal.tasks.erase("done");assert(summarize(s).rows[0].different==1);
    s.members[2]={h};s.members[2].journal.complete=false;
    assert(summarize(s).rows[0].unavailable==1);
    s.members[2]={h};s.members[2].journal.map="other";
    assert(summarize(s).shared_completed==0);
    s.members[2]={h};s.members[1].journal.tasks["done"].goals="2x";
    assert(summarize(s).rows[0].unavailable==2);
    s.members[1]={h};s.members[1].journal.complete=false;
    assert(!summarize(s).host_complete&&summarize(s).shared_completed==0);
    s.members[1]={h};s.total=3;assert(summarize(s).rows[0].unavailable==1);
    s.total=1;assert(!summarize(s).available);
    ScanGate gate;assert(!gate.dirty(0)&&gate.dirty(1));gate.consumed(1);
    assert(!gate.dirty(1)&&gate.dirty(2));gate.reset();assert(gate.dirty(1));
    std::cout<<"PASS shared quest report: completion, divergence, unavailable and dirty generation\n";
}
