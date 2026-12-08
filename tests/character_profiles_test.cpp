#include "../src/csce_character_profiles.hpp"
#include <cassert>
struct Disk {
    bool fault=false,fail=false;
    std::map<std::string,std::string> files;
    bool load(const char* key,std::string& out){auto i=files.find(key);if(i==files.end())return false;out=i->second;return true;}
    bool save(const char* key,const std::string& value){if(fail){fault=true;return false;}files[key]=value;return true;}
};
struct Catalog {
    csce_catalog::Record data;
    const csce_catalog::Record& meta()const{return data;}
};
struct Player {std::string level="marsh",faction="csky";float x=0,y=0,z=0,yaw=0;unsigned outfit=0,alive=1;};
int main(){
    Disk d;Catalog c;c.data.players={{"host",1},{"guest",2}};
    csce_character::Store<Disk> s;s.attach(d,c);
    std::map<unsigned,Player> players{{1,{}},{2,{}}};
    csce_actor_registry::Registry actors;csce_sync::Session coop;
    auto now=csce_sync::Clock::now();
    assert(actors.observe(1,1,0,1,"marsh",1,now));
    csce_sync::Player p;p.map="marsh";p.money=50;p.count=2;p.complete=1;p.items["medkit"]=2;
    coop.players[1]=p;coop.updated[1]=now;
    assert(s.capture(1,1,0,0,players,actors,coop,now)=="ERR character_observation");
    s.observe(1,actors);
    assert(s.capture(1,1,0,0,players,actors,coop,now)=="OK CHARSAVE 1");
    assert(s.capture(1,1,1,0,players,actors,coop,now)=="OK CHARSAVE 1");
    assert(s.capture(1,1,0,0,players,actors,coop,now)=="ERR character_revision");
    assert(s.read(2)=="ERR character_missing");
    // Death can change without a new binding: do not persist pre-death telemetry.
    assert(actors.observe(1,1,0,1,"marsh",0,now));players[1].alive=0;
    assert(s.capture(1,1,1,0,players,actors,coop,now)=="ERR character_observation");
    assert(actors.observe(1,1,0,1,"marsh",1,now));players[1].alive=1;
    assert(actors.observe(1,1,0,2,"marsh",1,now));
    assert(s.capture(1,1,1,0,players,actors,coop,now)=="ERR character_observation");
    s.observe(1,actors);coop.players[1].money=100;
    d.fail=true;assert(s.capture(1,1,1,0,players,actors,coop,now)=="ERR persistence_failed");
    d.fail=d.fault=false;
    csce_character::Store<Disk> restored;restored.attach(d,c);
    assert(restored.status(1,7)=="CHARSTATUS 1 1 1 different_checkpoint 7 0 marsh 50 2 1");
    assert(restored.capture(1,1,1,0,players,actors,coop,now)=="ERR character_observation");
    restored.observe(1,actors);
    assert(restored.capture(1,1,1,0,players,actors,coop,now+std::chrono::seconds(4))=="ERR character_observation");
    d.files["character_1.cst"]="broken";
    bool rejected=false;try{csce_character::Store<Disk> bad;bad.attach(d,c);}catch(const std::runtime_error&){rejected=true;}
    assert(rejected);
}
