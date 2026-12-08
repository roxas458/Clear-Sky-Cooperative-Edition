#include "../src/csce_world_items.hpp"
#include <iostream>
#include <limits>
#define CHECK(expr) do { if(!(expr)){std::cerr<<"world items check failed at "<<__LINE__<<": "<<#expr<<std::endl;return 1;} } while(false)
using namespace csce_world_items;
int main(){
    View v;const auto t=Clock::now();
    csce_dynamic::Snapshot s;s.host=1;s.revision=1;s.world.map="marsh";s.world.complete=true;
    Row r;r.id=5;r.kind="ground";r.section="bread";r.name="bread0005";r.count=1;r.phase=.8f;r.x=4.f;
    s.world.rows={r};
    csce_dynamic::World local;local.map="marsh";local.complete=true;
    auto update=[&](unsigned sec=0){return v.update(s,local,0,0,0,t+std::chrono::seconds(sec)).size();};
    CHECK(update()==0);CHECK(update()==0);
    ++s.revision;CHECK(update(1)==1);
    s.world.rows[0].x=5.f;++s.revision;CHECK(update(2)==1);
    CHECK(v.shown.begin()->second.x==5.f);
    s.world.rows[0].x=6.f;CHECK(update(2)==1);
    CHECK(v.shown.begin()->second.x==5.f); // same revision cannot move a preview
    s.world.rows[0].x=5.f;
    local.rows={r};CHECK(update(2)==0); // nearby original: no duplicate
    local.rows.clear();CHECK(update(2)==0); // repeated snapshot cannot recreate
    ++s.revision;CHECK(update(3)==1);
    s.world.rows.clear();++s.revision;CHECK(update(4)==0);
    s.world.rows={r};++s.revision;CHECK(update(5)==0);
    ++s.revision;CHECK(update(6)==1);
    s.age_ms=3001;CHECK(update(6)==0);s.age_ms=0;
    ++s.revision;CHECK(update(7)==0);
    ++s.revision;CHECK(update(8)==1);
    local.complete=false;CHECK(update(8)==0);local.complete=true;
    ++s.revision;CHECK(update(9)==0);
    ++s.revision;CHECK(update(10)==1);
    s.host=2;++s.revision;CHECK(update(11)==0);
    ++s.revision;CHECK(update(12)==1);
    s.world.map="cordon";CHECK(update(12)==0);s.world.map="marsh";
    s.world.rows[0].story=5;++s.revision;CHECK(update(13)==0);
    ++s.revision;CHECK(update(14)==0);
    s.world.rows={r};auto dup=r;dup.id=6;dup.section="bandage";s.world.rows.push_back(dup);
    ++s.revision;CHECK(update(15)==0);++s.revision;CHECK(update(16)==0);
    s.world.rows={r};s.world.complete=false;
    ++s.revision;CHECK(update(17)==0);++s.revision;CHECK(update(18)==1);
    CHECK(update(22)==0); // repeated stale sample
    v.clear();s.world.complete=true;s.world.rows.clear();
    for(unsigned i=0;i<40;++i){auto a=r;a.id=i+1;a.name="bread"+std::to_string(i+1);a.x=float(i)/2;s.world.rows.push_back(a);}
    ++s.revision;CHECK(update(23)==0);
    ++s.revision;CHECK(update(24)==preview_limit);
    CHECK(v.shown.count(csce_dynamic::key(s.world.rows[0]))==1);
    CHECK(v.shown.count(csce_dynamic::key(s.world.rows.back()))==0);
    CHECK(v.update(s,local,std::numeric_limits<float>::infinity(),0,0,t+std::chrono::seconds(24)).empty());
    std::cout<<"PASS world item preview: confirmation, motion, collision, scope, stale data, bounded rendering\n";
}
