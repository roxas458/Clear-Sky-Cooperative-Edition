#include "../src/csce_campaign_sync.hpp"
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
using namespace csce_story;
using namespace csce_campaign_sync;
Journal journal(){
    Journal j;j.map="marsh";j.active="intro";j.complete=true;
    j.tasks={{"intro",{0,1,"112"}},{"side",{1,0,"1"}}};
    return j;
}
int main(){
    auto h=journal(),g=h;
    CHECK(valid(h)&&full_aligned(h,g)&&compare(h,g).aligned());
    Focus f;CHECK(!focus(h,g,f));
    g.active="-";
    CHECK(!full_aligned(h,g)&&focus(h,g,f)&&f.task=="intro"&&f.objective==1);
    g=h;g.tasks.at("intro").active=2;
    CHECK(focus(h,g,f)&&f.objective==1);
    g=h;g.tasks.at("intro").goals="122";
    CHECK(!focus(h,g,f)&&compare(h,g).objective==1&&!full_aligned(h,g));
    g=h;g.tasks.erase("side");
    CHECK(compare(h,g).missing==1&&!full_aligned(h,g));
    g.complete=false;CHECK(compare(h,g).missing==0&&!compare(h,g).complete);
    g=h;g.tasks["extra"]={1,0,"1"};
    CHECK(compare(h,g).extra==1);
    g=h;g.tasks.at("side").goals="11";
    CHECK(compare(h,g).shape==1);
    g=h;g.tasks.at("side").goals="x";
    CHECK(compare(h,g).unknown==1);
    g=h;g.map="cordon";CHECK(!focus(h,g,f)&&!compare(h,g).same_map);
    auto completed=h;completed.tasks.at("intro").active=2;
    g=completed;g.active="-";CHECK(!focus(completed,g,f));
    Store store;
    auto submit=[&](unsigned player,const Journal& j){
        auto packet=scan(j);std::istringstream input(packet.substr(10));
        return store.submit(player,1,j.map,input);
    };
    CHECK(submit(1,h)=="OK STORYSCAN");
    g=h;g.tasks.at("side").goals="2";
    CHECK(submit(2,g)=="OK STORYSCAN");
    std::istringstream r1(std::to_string(store.revision)+" 1");
    CHECK(store.mark(2,1,r1,true)=="ERR story_full_not_aligned");
    std::istringstream r2(std::to_string(store.revision)+" 1");
    CHECK(store.mark(2,1,r2)=="OK STORYREADY");
    CHECK(submit(2,h)=="OK STORYSCAN");
    std::istringstream r3(std::to_string(store.revision)+" 1");
    CHECK(store.mark(2,1,r3,true)=="OK STORYREADY");
    auto changed=h;changed.tasks.at("intro").goals="122";changed.tasks.at("intro").active=2;
    CHECK(submit(1,changed)=="OK STORYSCAN");
    CHECK(!store.members.at(2).ready);
    Snapshot snapshot;
    CHECK(parse(store.view(1,2),snapshot));
    bool objective=false,selection=false;
    for(const auto& e:snapshot.events){
        if(e.kind=="objective"&&e.task=="intro"&&e.before=="1_1"&&e.after=="1_2")objective=true;
        if(e.kind=="selection"&&e.before=="1"&&e.after=="2")selection=true;
    }
    CHECK(objective&&selection);
    changed.tasks.erase("side");CHECK(submit(1,changed)=="OK STORYSCAN");
    CHECK(store.events.back().kind=="removed");
    // Exercise a journal beyond the old 24-task and 128-goal cap.
    Journal large;large.map="marsh";large.complete=true;
    for(unsigned i=0;i<256;++i)large.tasks["task_"+std::to_string(i)]={1,0,"11111111"};
    CHECK(valid(large)&&!scan(large).empty());
    Store big;
    for(unsigned i=1;i<=4;++i){
        std::istringstream input(scan(large).substr(10));CHECK(big.submit(i,1,"marsh",input)=="OK STORYSCAN");
    }
    CHECK(parse(big.view(1,4),snapshot)&&snapshot.members.size()==4);
    CHECK(snapshot.members.at(4).journal.tasks.size()==256);
    large.tasks["overflow"]={1,0,"1"};CHECK(!valid(large));
    std::cout<<"PASS: native focus policy, full readiness, journal diffs, events, and 256-task capacity\n";
}
