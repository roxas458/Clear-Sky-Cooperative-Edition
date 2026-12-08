#include "../src/csce_quest_execution.hpp"
#include "../src/csce_quest_progress.hpp"
#include <iostream>
int main(){
    using namespace csce_story;
    using csce_quest_execution::Gate;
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
    auto diff=csce_quest::differences(j,guest);
    if(!diff.available||diff.missing!=1)return 10;
    guest.tasks["task"]={0,0,"122"};
    diff=csce_quest::differences(j,guest);
    if(diff.stage!=1||diff.missing)return 11;
    guest.tasks["task"]={0,0,"12"};
    if(csce_quest::differences(j,guest).shape!=1)return 12;
    guest=j;guest.tasks["extra"]={0,0,"1"};
    diff=csce_quest::differences(j,guest);
    if(diff.guest_only!=1||diff.matched!=1)return 13;
    guest.complete=false;if(csce_quest::differences(j,guest).available)return 14;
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
    // Two guest polls of one host upload never authorize completion.
    Gate uploads(true);
    Snapshot observed;observed.host=1;observed.revision=50;observed.total=2;
    observed.members[1].journal=j;
    observed.host_observation=10;
    auto ready=[&](Clock::time_point when){return uploads.completed("marsh","task",0,3,1,{"quest_done"},when);};
    uploads.publish_host(observed,"marsh",now);
    if(ready(now))return 21;
    ++observed.revision;
    uploads.publish_host(observed,"marsh",now+std::chrono::milliseconds(100));
    if(ready(now+std::chrono::milliseconds(100)))return 22;
    ++observed.host_observation;
    uploads.publish_host(observed,"marsh",now+std::chrono::milliseconds(200));
    if(!ready(now+std::chrono::milliseconds(200)))return 23;
    uploads.publish_host(observed,"marsh",now+std::chrono::milliseconds(1700));
    if(ready(now+std::chrono::milliseconds(2100)))return 24;
    observed.host_age_ms=1600;
    uploads.publish_host(observed,"marsh",now+std::chrono::milliseconds(2100));
    if(ready(now+std::chrono::milliseconds(2100)))return 25;
    observed.host_age_ms=0;observed.host_observation=0;
    uploads.publish_host(observed,"marsh",now);
    if(ready(now))return 26;
    // A real host submission changes evidence; a guest submission does not.
    Store store;
    auto submit=[&](unsigned who){std::ostringstream wire;write(wire,j);
        std::istringstream input(wire.str());return store.submit(who,1,"marsh",input)=="OK STORYSCAN";};
    Snapshot first,polled,guest_update,second,legacy;
    if(!submit(1)||!parse(store.view(1,2,true),first)||!first.host_observation)return 27;
    if(!parse(store.view(1,2,true),polled)||polled.host_observation!=first.host_observation)return 28;
    if(!submit(2)||!parse(store.view(1,2,true),guest_update)||
       guest_update.host_observation!=first.host_observation)return 29;
    if(!submit(1)||!parse(store.view(1,2,true),second)||
       second.host_observation<=first.host_observation)return 30;
    if(!parse(store.view(1,2),legacy)||legacy.host_observation)return 31;
    std::cout<<"PASS shared quest root proof, side quest proof, bounded delay and journal reconciliation\n";
}
