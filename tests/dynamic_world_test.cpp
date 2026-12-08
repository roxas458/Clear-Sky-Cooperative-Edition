#include "../src/csce_dynamic_world.hpp"
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
using namespace csce_dynamic;
World world(){
    World w;w.map="marsh";w.complete=true;w.cycle="clear";w.factor=10;
    w.rows={
        {1,"zone","zone_mine","zone1",0,1,2,3,0,0,0,0,0},
        {2,"door","physic_object","door1",0,2,2,3,0,0,.2f,1,0},
        {3,"box","inventory_box","box1",0,3,2,3,2,2,0,0,fingerprint({"bread","bandage"})},
        {4,"artefact","af_test","af1",0,4,2,3,0,1,1,0,0},
        {5,"ground","bread","bread1",0,5,2,3,0,1,1,0,0}
    };return w;
}
int main(){
    auto h=world(),g=h;
    CHECK(valid(h));CHECK(!scan(h).empty());
    CHECK(fingerprint({"bread","bandage"})==fingerprint({"bandage","bread"}));
    CHECK(fingerprint({"bread"})!=fingerprint({"bread","bread"}));
    CHECK(fingerprint({})!=0&&fingerprint({"bad!"})==0);
    auto report=compare(g,h);
    CHECK(report.complete&&report.matched==5&&report.different==0&&report.artefacts==1);
    g.rows[2].manifest=fingerprint({"bread","bread"});
    CHECK(compare(g,h).different==1);
    g.rows[2].manifest=0;CHECK(compare(g,h).unknown_boxes==1);
    g=h;g.rows.pop_back();CHECK(compare(g,h).missing==1);
    g.complete=false;CHECK(!compare(g,h).complete&&compare(g,h).missing==0);
    g=h;g.rows.push_back(g.rows[3]);g.rows.back().id=6;
    CHECK(compare(g,h).ambiguous==1&&compare(g,h).matched==4);
    g=h;g.rows[1].x+=20;CHECK(compare(g,h).ambiguous==1);

    Store s;
    auto put=[&](unsigned player,const World& w,const char* map){
        std::istringstream input(scan(w).substr(7));
        return s.submit(player,1,map,input);
    };
    CHECK(put(2,h,"marsh")=="ERR host_only");
    CHECK(put(1,h,"cordon")=="ERR invalid_dynamic");
    CHECK(put(1,h,"marsh")=="OK DYNPUT");
    Snapshot v;
    CHECK(parse(s.view(1,"marsh"),v)&&v.host==1&&v.world.rows.size()==5&&v.events.empty());
    const auto rev=v.revision;
    CHECK(parse(s.view(1,"cordon"),v)&&!v.host&&v.world.rows.empty());
    auto changed=h;changed.rows[0].state=2;changed.rows[3].x+=1;changed.rows.pop_back();
    CHECK(put(1,changed,"marsh")=="OK DYNPUT");
    CHECK(parse(s.view(1,"marsh"),v)&&v.revision==rev+1);
    bool state=false,move=false,missing=false;
    for(const auto& e:v.events){
        state|=e.type=="changed"&&e.name=="zone1";
        move|=e.type=="moved"&&e.name=="af1";
        missing|=e.type=="not_loaded"&&e.name=="bread1";
    }
    CHECK(state&&move&&missing);
    changed.complete=false;changed.rows.pop_back();
    const auto count=s.events.size();
    CHECK(put(1,changed,"marsh")=="OK DYNPUT"&&s.events.size()==count);

    h.effect="surge";h.remaining=120;
    CHECK(put(1,h,"marsh")=="OK DYNPUT");
    CHECK(parse(s.view(1,"marsh"),v)&&v.fx_epoch>0);
    const auto epoch=v.fx_epoch;
    g=world();v.age_ms=1000;
    CHECK(std::abs(remaining_at_read(v)-110)<.01f);
    CHECK(may_start_effect(v,g,0)&&!may_start_effect(v,g,epoch));
    g.effect="local_fx";CHECK(!may_start_effect(v,g,0));
    g=world();g.cycle="rain";CHECK(!may_start_effect(v,g,0));
    g=world();v.age_ms=3000;CHECK(!may_start_effect(v,g,0));
    h.remaining=100;CHECK(put(1,h,"marsh")=="OK DYNPUT");
    CHECK(parse(s.view(1,"marsh"),v)&&v.fx_epoch==epoch);
    h.effect="-";h.remaining=0;CHECK(put(1,h,"marsh")=="OK DYNPUT");
    h.effect="surge";h.remaining=120;CHECK(put(1,h,"marsh")=="OK DYNPUT");
    CHECK(parse(s.view(1,"marsh"),v)&&v.fx_epoch>epoch);
    const auto newest=v.revision;
    std::istringstream invalid("marsh 1 clear - 0 10 1 1 zone zone_mine z 0 0 0 0 9 0 0 0 0");
    CHECK(s.submit(1,1,"marsh",invalid)=="ERR invalid_dynamic");
    CHECK(s.revision==newest);
    s.expire(s.at+std::chrono::seconds(5));
    CHECK(parse(s.view(1,"marsh"),v)&&!v.host&&!v.fx_epoch);

    World large;large.map="marsh";large.complete=true;large.cycle="clear";large.factor=10;
    for(unsigned i=1;i<=limit;++i)
        large.rows.push_back({i,"ground","bread","item_"+std::to_string(i)+"_"+std::string(45,'a'),
            0,float(i),0,0,0,1,1,0,0});
    CHECK(valid(large)&&scan(large).size()>65536&&scan(large).size()<capacity);
    CHECK(put(1,large,"marsh")=="OK DYNPUT");
    CHECK(parse(s.view(1,"marsh"),v)&&v.world.rows.size()==limit);
    CHECK(parse(s.view(2,"marsh"),v)&&!v.host);
    large.rows.push_back(large.rows.front());CHECK(!valid(large));
    DoorEvidence doors;
    const auto now=Clock::now();
    Snapshot door_sample;door_sample.host=1;door_sample.revision=10;door_sample.world=world();
    auto host_door=door_sample.world.rows[1];
    auto guest_door=host_door;guest_door.id=99;guest_door.phase=.8f;
    CHECK(doors.observe(door_sample,"marsh",now)&&!doors.allows(guest_door,host_door,now));
    CHECK(!doors.observe(door_sample,"marsh",now));
    door_sample.revision+=2;
    CHECK(doors.observe(door_sample,"marsh",now)&&doors.allows(guest_door,host_door,now));
    CHECK(doors.consume(guest_door,host_door,now)&&!doors.consume(guest_door,host_door,now));
    ++door_sample.revision;
    CHECK(doors.observe(door_sample,"marsh",now)&&doors.allows(guest_door,host_door,now));
    auto moving_door=guest_door;moving_door.state=1;
    CHECK(!doors.allows(moving_door,host_door,now));
    auto story_door=guest_door;story_door.story=5;
    CHECK(!doors.allows(story_door,host_door,now));
    ++door_sample.revision;door_sample.world.rows[1].id=20;
    CHECK(doors.observe(door_sample,"marsh",now)&&!doors.allows(guest_door,door_sample.world.rows[1],now));
    ++door_sample.revision;
    CHECK(doors.observe(door_sample,"marsh",now)&&doors.allows(guest_door,door_sample.world.rows[1],now));
    ++door_sample.revision;
    auto duplicate=door_sample.world.rows[1];duplicate.id=21;door_sample.world.rows.push_back(duplicate);
    CHECK(doors.observe(door_sample,"marsh",now)&&!doors.allows(guest_door,door_sample.world.rows[1],now));
    door_sample.world.rows.pop_back();++door_sample.revision;
    CHECK(doors.observe(door_sample,"marsh",now)&&!doors.allows(guest_door,door_sample.world.rows[1],now));
    ++door_sample.revision;
    CHECK(doors.observe(door_sample,"marsh",now)&&doors.allows(guest_door,door_sample.world.rows[1],now));
    door_sample.age_ms=2100;
    CHECK(!doors.observe(door_sample,"marsh",now)&&!doors.allows(guest_door,door_sample.world.rows[1],now));
    door_sample.age_ms=0;
    CHECK(!doors.observe(door_sample,"marsh",now));
    ++door_sample.revision;
    CHECK(doors.observe(door_sample,"marsh",now)&&!doors.allows(guest_door,door_sample.world.rows[1],now));
    ++door_sample.revision;
    CHECK(doors.observe(door_sample,"marsh",now)&&doors.allows(guest_door,door_sample.world.rows[1],now));
    CHECK(!doors.consume(guest_door,door_sample.world.rows[1],now+std::chrono::seconds(4)));
    door_sample.host=2;++door_sample.revision;
    CHECK(doors.observe(door_sample,"marsh",now)&&!doors.allows(guest_door,door_sample.world.rows[1],now));
    std::cout<<"PASS: dynamic census, manifests, complete/partial history, identity ambiguity, FX epochs, scope expiry and capacity\n";
}
