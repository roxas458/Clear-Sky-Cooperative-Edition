#include "../src/cst_quest_execution.hpp"
#include "../src/cst_quest_progress.hpp"
#include <iostream>
int main(){
    using namespace cst_story;
    using cst_quest_execution::Gate;
    const auto now=Clock::now();
    Journal j;j.map="marsh";j.complete=j.flags_observed=j.flags_complete=true;
    j.flags.insert("quest_done");j.tasks["task"]={0,0,"222"};
    Snapshot s;s.host=1;s.revision=1;s.total=2;s.members[1].journal=j;
    Gate g(true);
    auto done=[&](const std::string& local,Clock::time_point at){
        return g.completed("marsh","task",0,3,0,{"quest_done"},at,local);
    };
    g.publish(s,"marsh",now,1);
    if(done("122",now))return 1;
    g.publish(s,"marsh",now,1);
    if(done("122",now))return 2;
    g.publish(s,"marsh",now+std::chrono::milliseconds(100),2);
    if(!done("122",now+std::chrono::milliseconds(100))||
        done("112",now+std::chrono::milliseconds(100))||
        done("120",now+std::chrono::milliseconds(100))||
        done("222",now+std::chrono::milliseconds(100)))return 3;
    if(g.completed("marsh","task",0,3,0,{"missing"},now+std::chrono::milliseconds(100),"122"))return 4;
    g.retain_cached(s,"marsh");
    if(!done("122",now+std::chrono::milliseconds(200)))return 17;
    if(done("122",now+std::chrono::seconds(3)))return 5;
    auto changed=s;changed.revision++;
    g.retain_cached(changed,"marsh");
    if(done("122",now+std::chrono::milliseconds(200)))return 18;
    g.clear();if(done("122",now))return 6;
    s.members[1].journal.tasks["task"].goals="122";
    g.publish(s,"marsh",now,3);
    if(g.root_permits("marsh","task",0,"122",now))return 7;
    if(!g.root_permits("marsh","task",0,"122",now+std::chrono::seconds(3)))return 8;
    s.members[1].journal.tasks["task"].goals="221";s.revision++;
    g.publish(s,"marsh",now+std::chrono::milliseconds(100),4);
    g.publish(s,"marsh",now+std::chrono::milliseconds(200),5);
    if(done("122",now+std::chrono::milliseconds(200)))return 9;
    auto guest=j;guest.tasks.clear();
    auto diff=cst_quest::differences(j,guest);
    if(!diff.available||diff.missing!=1)return 10;
    guest.tasks["task"]={0,0,"122"};
    diff=cst_quest::differences(j,guest);
    if(diff.stage!=1||diff.missing)return 11;
    guest.tasks["task"]={0,0,"12"};
    if(cst_quest::differences(j,guest).shape!=1)return 12;
    guest=j;guest.tasks["extra"]={0,0,"1"};
    diff=cst_quest::differences(j,guest);
    if(diff.guest_only!=1||diff.matched!=1)return 13;
    guest.complete=false;if(cst_quest::differences(j,guest).available)return 14;
    // A fresh but indefinitely unchanged host journal cannot deadlock
    // independent native progression on the guest.
    g.clear();s.members[1].journal.tasks["task"].goals="111";
    s.revision++;
    for(unsigned second=0;second<=6;++second){
        const auto at=now+std::chrono::seconds(second);
        g.publish(s,"marsh",at,100+second);
        const bool allow=second>=5;
        if(g.root_permits("marsh","task",0,"122",at)!=allow||
           g.permits("marsh","task",0,3,1,at)!=allow)return 15;
    }
    g.clear();g.publish(s,"marsh",now,200);
    if(g.permits("marsh","task",0,3,1,now))return 16;
    // A matched side quest uses the same positive-only proof. Partial
    // flag censuses cannot infer absence, but can confirm explicit presence.
    g.clear();s.members[1].journal=j;s.members[1].journal.tasks["task"]={1,0,"222"};
    s.members[1].journal.flags_complete=false;s.revision++;
    g.publish(s,"marsh",now,300);
    g.publish(s,"marsh",now+std::chrono::milliseconds(100),301);
    const auto at=now+std::chrono::milliseconds(100);
    if(!g.completed("marsh","task",1,3,1,{"quest_done"},at)||
        g.completed("marsh","task",0,3,1,{"quest_done"},at)||
        g.completed("marsh","task",2,3,1,{"quest_done"},at)||
        g.completed("marsh","task",1,3,1,{"missing"},at))return 19;
    s.members[1].journal.flags.clear();s.revision++;
    g.publish(s,"marsh",now+std::chrono::milliseconds(200),302);
    if(g.completed("marsh","task",1,3,1,{"quest_done"},now+std::chrono::milliseconds(200)))return 20;
    std::cout<<"PASS shared quest root proof, side quest proof, bounded delay and journal reconciliation\n";
}
