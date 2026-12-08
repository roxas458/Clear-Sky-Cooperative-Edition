#include "../src/csce_campaign_progress.hpp"
#include <cassert>
#include <iostream>
using namespace csce_progress;
struct Disk {
    bool fault=false;
    std::map<std::string,std::string> files;
    bool load(const char* key,std::string& out){auto i=files.find(key);if(i==files.end())return false;out=i->second;return true;}
    bool save(const char* key,const std::string& value){if(fault)return false;files[key]=value;return true;}
};
struct Player{std::string level;};
int main(){
    Disk disk;Progress<Disk> p;
    csce_story::Store story;
    const std::string save="test save",new_save="new test save";
    p.attach(disk,0,{});
    assert(std::string(p.status(0,false))=="unbound");
    auto submit=[&](unsigned id,const std::string& goals){
        std::istringstream in("marsh 1 intro 1 intro 0 1 "+goals);
        assert(story.submit(id,1,"marsh",in)=="OK STORYSCAN");
    };
    submit(1,"112");submit(2,"122");
    assert(p.publish(2,1,story.revision,1,story,1,save,"marsh")=="ERR campaign_host");
    assert(p.publish(1,1,0,1,story,1,save,"marsh")=="ERR stale_story");
    assert(p.publish(1,1,story.revision,2,story,1,save,"marsh")=="ERR stale_checkpoint");
    assert(p.publish(1,1,story.revision,1,story,1,save,"marsh")=="OK CAMPAIGNANCHOR 1");
    assert(p.read(1,true).find("intro 0 1 112")!=std::string::npos);
    std::map<unsigned,Player> players{{1,{"marsh"}},{2,{"marsh"}}};
    assert(p.recovery(2,1,players,story,1,true)=="CAMPAIGNRECOVERY 1 bound 1 1 diverged diverged");
    submit(2,"112");
    assert(p.recovery(2,1,players,story,1,true)=="CAMPAIGNRECOVERY 1 bound 1 1 aligned aligned");
    submit(1,"111");
    assert(p.publish(1,1,story.revision,1,story,1,save,"marsh")=="ERR anchor_immutable");
    assert(p.read(2,true)=="ERR anchor_unavailable");
    disk.fault=true;
    assert(p.publish(1,1,story.revision,2,story,2,new_save,"marsh")=="ERR persistence_failed");
    assert(p.record().checkpoint==1);
    disk.fault=false;
    assert(p.publish(1,1,story.revision,2,story,2,new_save,"marsh")=="OK CAMPAIGNANCHOR 2");
    Progress<Disk> restarted;restarted.attach(disk,2,new_save);
    assert(restarted.record().checkpoint==2);
    csce_story::Store empty;
    assert(restarted.recovery(2,0,players,empty,2,true)=="CAMPAIGNRECOVERY 1 bound 2 2 local_missing local_missing");
    bool rejected=false;try{Progress<Disk> bad;bad.attach(disk,2,"different");}catch(const std::runtime_error&){rejected=true;}
    assert(rejected);
    std::cout<<"PASS durable campaign reference, authority, revision, mismatch, restart and corruption\n";
}
