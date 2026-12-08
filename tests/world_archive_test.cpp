#include "../src/csce_world_archive.hpp"
#include <cassert>
#include <iostream>
using namespace csce_world_archive;
struct MemoryDisk{
    bool fault=false;
    std::string bytes;
    bool load(const char*,std::string& out){if(bytes.empty())return false;out=bytes;return true;}
    bool save(const char*,const std::string& data){if(fault)return false;bytes=data;return true;}
};
int main(){
    MemoryDisk disk;
    Archive<MemoryDisk> a;a.attach(disk,"world","Host");
    std::string save(16,'x');for(int i=0;i<4;++i)save[i]=char(255);
    save[4]=7;save[5]=save[6]=save[7]=0;save[8]=16;save[9]=save[10]=save[11]=0;
    const auto t=Clock::now();
    csce_zone::Store z;z.owner=1;z.at=t;z.census.scope="marsh";z.census.guid0=1;z.census.guid1=2;
    z.census.vertices=100;z.census.total=1;z.census.complete=true;
    z.census.rows={{"npc","stalker","one","marsh","-","-",0,1,1,1,1,0,0}};
    csce_dynamic::Store d;d.owner=1;d.at=t;d.current.map="marsh";d.current.complete=true;
    d.current.rows={{1,"ground","bread","bread01",0,1,0,0,0,1,1,0,0}};
    assert(a.status(1,save)=="WORLDARCHIVE 1 EMPTY");
    assert(a.capture(2,1,1,1,save,"marsh",z,d,t)=="ERR host_only");
    assert(a.capture(1,1,2,1,save,"marsh",z,d,t)=="ERR stale_checkpoint");
    assert(a.capture(1,1,1,1,save,"marsh",z,d,t+std::chrono::seconds(4))=="ERR archive_wait_world");
    z.census.rows[0].native_community=4;
    z.census.rows[0].site="base";z.census.rows[0].native_task=2;
    assert(a.capture(1,1,1,1,save,"marsh",z,d,t)=="OK WORLDARCHIVE 1");
    assert(a.status(1,save)=="WORLDARCHIVE 1 BOUND 1 marsh 1 0 0 1 1 1");
    assert(a.capture(1,1,1,1,save,"marsh",z,d,t)=="ERR archive_already_saved");
    Archive<MemoryDisk> b;b.attach(disk,"world","Host");
    assert(b.status(1,save)==a.status(1,save));
    assert(b.compare(1,save,0,z,d,t)=="ERR archive_wait_world");
    assert(b.compare(1,save,1,z,d,t)=="WORLDCOMPARE 1 1 1 0 0 1 0 0 1");
    z.census.rows[0].native_community=5;
    assert(b.compare(1,save,1,z,d,t)=="WORLDCOMPARE 1 1 1 1 0 1 0 0 1");
    z.census.rows[0].native_community=4;z.census.rows[0].native_task=1;
    assert(b.compare(1,save,1,z,d,t)=="WORLDCOMPARE 1 1 1 1 0 1 0 0 1");
    z.census.rows[0].alive=0;z.census.rows[0].native_task=0;d.current.rows[0].phase=.5f;
    assert(b.compare(1,save,1,z,d,t)=="WORLDCOMPARE 1 1 1 1 0 1 1 0 1");
    // Archive recovery preserves the saved life state and map; the
    // comparison is not allowed to claim an ambiguous native identity.
    z.census.rows[0].level="cordon";
    assert(b.compare(1,save,1,z,d,t)=="WORLDCOMPARE 1 1 1 1 0 1 1 0 1");
    auto alias=z.census.rows[0];alias.section="other_stalker";
    z.census.rows.push_back(alias);z.census.total=2;
    assert(b.compare(1,save,1,z,d,t)=="WORLDCOMPARE 1 1 0 0 2 1 1 0 0");
    z.census.rows.pop_back();z.census.total=1;
    const auto original=z.census.rows[0];
    z.census.rows[0]=alias;
    assert(b.compare(1,save,1,z,d,t)=="WORLDCOMPARE 1 1 0 0 2 1 1 0 0");
    z.census.rows[0]=original;
    assert(b.status(2,save).find("STALE")!=std::string::npos);
    auto changed=save;changed.back()='y';
    assert(b.status(1,changed).find("STALE")!=std::string::npos);
    const auto before=disk.bytes;disk.fault=true;
    assert(b.capture(1,1,2,2,changed,"marsh",z,d,t)=="ERR persistence_failed");
    assert(disk.bytes==before&&b.status(1,save)==a.status(1,save));
    Record r;assert(decode(before,r));assert(r.zone.rows[0].alive&&r.zone.rows[0].level=="marsh"&&r.zone.rows[0].native_community==4&&r.zone.rows[0].native_task==2);assert(!decode(before+" junk",r));
    bool bad=false;try{Archive<MemoryDisk> other;other.attach(disk,"other","Host");}catch(...){bad=true;}
    assert(bad);
    std::cout<<"PASS archive checkpoint binding, recovery, comparison and failed commit\n";
}
