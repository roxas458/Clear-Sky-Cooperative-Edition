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
    if(done("122",now+std::chrono::seconds(3)))return 5;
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
    std::cout<<"PASS shared quest root proof and journal reconciliation\n";
}
