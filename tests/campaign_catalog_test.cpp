#include "../src/csce_campaign_catalog.hpp"
#include <cassert>
#include <iostream>
using namespace csce_catalog;
struct FakeDisk {
    bool fault=false;
    std::map<std::string,std::string> files;
    bool load(const char* key,std::string& v){
        auto it=files.find(key);if(it==files.end())return false;
        v=it->second;return true;
    }
    bool save(const char* key,const std::string& v){
        if(fault)return false;files[key]=v;return true;
    }
};
int main(){
    unsigned n=0;
    assert(slot_count("4",n)&&n==4&&!slot_count("04",n)&&!slot_count("5",n));
    assert(campaign_ok("zone_1")&&!campaign_ok("../zone")&&!campaign_ok("Zone"));
    FakeDisk disk;
    Campaign<FakeDisk> a;
    assert(a.info(0,false,0)=="ERR no_campaign");
    a.attach(disk,"zone_1","Host",2);
    assert(a.join(1,"Host").empty()&&a.player(1)==1);
    assert(a.join(2,"host")=="ERR campaign_owner_case");
    assert(a.join(2,"Guest").empty()&&a.player(2)==2);
    assert(a.join(3,"Other")=="ERR campaign_full");
    assert(a.info(1,true,9)=="CAMPAIGNINFO 1 zone_1 Host host_relay 2 2 2 9 ok");
    assert(a.roster()=="CAMPAIGNROSTER 1 2 1:1 2:2");
    a.leave(1);
    assert(a.join(3,"guest")=="ERR campaign_name_in_use");
    a.leave(2);
    assert(a.info(0,false,9)=="CAMPAIGNINFO 1 zone_1 Host awaiting_host 0 2 2 9 ok");
    Campaign<FakeDisk> restarted;
    restarted.attach(disk,"zone_1","Host",2);
    assert(restarted.join(99,"Guest").empty()&&restarted.player(99)==2);
    assert(restarted.join(101,"Host").empty()&&restarted.player(101)==1);
    restarted.leave(101);
    assert(restarted.join(5,"Other")=="ERR campaign_host_reserved");
    assert(restarted.meta().players.size()==2);
    assert(restarted.join(102,"Host").empty());
    restarted.leave(99);disk.fault=true;
    assert(restarted.join(5,"Other")=="ERR persistence_failed");
    assert(restarted.meta().players.size()==2&&restarted.player(5)==0);
    disk.fault=false;
    assert(restarted.join(5,"Other").empty()&&restarted.player(5)==3);
    FakeDisk single_disk;Campaign<FakeDisk> single;
    single.attach(single_disk,"single","Host",1);
    assert(single.join(1,"Guest")=="ERR campaign_host_reserved");
    assert(single.meta().players.empty());
    assert(single.join(2,"Host").empty());
    Record result;
    assert(!decode("CAMPAIGN1 zone_1 Host 4 3 2 a 1 b 1",result));
    assert(!decode("CAMPAIGN1 zone_1 Host 4 2 1 A 1",result));
    assert(!decode("CAMPAIGN1 zone_1 Host 4 1 0 trailing",result));
    assert(decode(disk.files.at("campaign.cst"),result)&&result.players.size()==3);
    bool rejected=false;
    try{Campaign<FakeDisk> wrong;wrong.attach(disk,"zone_1","Host",4);}catch(const std::runtime_error&){rejected=true;}
    assert(rejected);
    std::cout<<"PASS campaign slots, persistent identities, duplicate protection, disk failure and validation\n";
}
