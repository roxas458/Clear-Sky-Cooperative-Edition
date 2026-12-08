#include "../src/csce_shared_saves.hpp"
#include <cassert>
#include <iostream>
using namespace csce_shared_saves;
struct Disk{
    bool fault=false;
    std::map<std::string,std::string> files;
    bool load(const char* k,std::string& v){auto i=files.find(k);if(i==files.end())return false;v=i->second;return true;}
    bool save(const char* k,const std::string& v){if(fault)return false;files[k]=v;return true;}
};
struct Pose{std::string level="marsh",faction="csky";float x=0,y=0,z=0,yaw=0;unsigned outfit=0,alive=1;};
int main(){
    Disk disk;csce_catalog::Campaign<Disk> catalog;catalog.attach(disk,"test","Host",4);
    assert(catalog.join(1,"Host").empty()&&catalog.join(2,"Guest").empty());
    csce_story::Store story;csce_actor_registry::Registry actors;
    std::map<unsigned,Pose> players{{1,{}},{2,{}}};players[2].x=4;
    for(unsigned id:{1u,2u}){
        std::istringstream in("marsh 1 intro 1 intro 0 1 112");
        assert(story.submit(id,1,"marsh",in)=="OK STORYSCAN");
    }
    csce_progress::Progress<Disk> progress;progress.attach(disk,0,{});
    Store<Disk> store;store.attach(disk,0,{});
    const std::string save="fixture";
    auto capture=[&](unsigned id,uint64_t rev,const std::string& bytes){
        return store.capture(id,1,story.revision,rev,players,catalog,story,actors,progress,rev,bytes);
    };
    assert(capture(2,1,save)=="ERR campaign_host");
    assert(capture(1,1,save)=="ERR anchor_unavailable");
    assert(progress.publish(1,1,story.revision,1,story,1,save,"marsh")=="OK CAMPAIGNANCHOR 1");
    assert(capture(1,1,save)=="ERR shared_player_unaligned");
    for(unsigned id:{1u,2u})assert(actors.observe(id,id,0,1,"marsh",1));
    assert(capture(1,1,save)=="OK SHAREDSAVE 1");
    assert(capture(1,1,save)=="ERR shared_save_immutable");
    assert(store.own(2,1,true)=="SHAREDPLAYER 1 1 2 marsh csky 4 0 0 0 0 1");
    assert(store.own(3,1,true)=="ERR shared_player_missing");
    assert(store.own(2,2,true)=="ERR shared_save_unavailable");
    assert(store.status(2,2,true)=="SHAREDSAVESTATUS 1 stale 2 1 1");
    for(uint64_t rev=2;rev<=4;++rev){
        assert(progress.publish(1,1,story.revision,rev,story,rev,save,"marsh")==
            "OK CAMPAIGNANCHOR "+std::to_string(rev));
        assert(capture(1,rev,save)=="OK SHAREDSAVE "+std::to_string(rev));
    }
    assert(store.records().size()==3&&store.records().back().revision==2);
    Store<Disk> restarted;restarted.attach(disk,4,save);
    catalog.leave(2);assert(catalog.join(99,"Guest").empty());
    assert(restarted.own(catalog.player(99),4,true).find("2 marsh csky 4")!=std::string::npos);
    assert(restarted.list(2)=="SHAREDSAVEHISTORY 1 3 4:2:1 3:2:1 2:2:1");
    bool rejected=false;try{Store<Disk> bad;bad.attach(disk,4,"wrong");}catch(const std::runtime_error&){rejected=true;}
    assert(rejected);
    std::vector<Group> decoded;
    assert(!decode("SHAREDSAVES1 1 1 10 5 1 1 marsh csky nan 0 0 0 0 1",decoded));
    assert(!decode("SHAREDSAVES1 1 1 10 5 2 1 marsh csky 0 0 0 0 0 1 1 marsh csky 0 0 0 0 0 1",decoded));
    std::cout<<"PASS shared save metadata, atomic group record, stable slots, history and recovery\n";
}
