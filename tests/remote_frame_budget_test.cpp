#include "../src/csce_remote_frame_budget.hpp"
#include <iostream>
#include <map>
#include <vector>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
int main(){
    using namespace csce_remote_perf;
    WireCache<std::string> cache;
    unsigned parses=0;bool reused=false;
    auto parse=[&](const std::string& wire,std::string& value){
        ++parses;if(wire.empty()||wire=="invalid")return false;
        value=wire;return true;
    };
    auto* a=cache.read("idle",parse,reused);
    CHECK(a&&*a=="idle"&&!reused&&parses==1);
    for(unsigned i=0;i<10000;++i){
        CHECK(cache.read("idle",parse,reused)==a&&reused);
    }
    CHECK(parses==1);
    CHECK(!cache.read("invalid",parse,reused)&&!reused&&parses==2);
    CHECK(cache.read("idle",parse,reused)==a&&reused&&parses==2);
    CHECK(cache.read("run",parse,reused)&&*a=="run"&&!reused&&parses==3);
    cache.clear();CHECK(cache.read("run",parse,reused)&&!reused&&parses==4);
    CHECK(!cache.read("",parse,reused)&&!reused&&parses==5);
    std::map<std::string,int> items{{"torch",1},{"detector",0}};
    using List=std::vector<std::string>;
    CHECK(same_keys(List{"torch","detector"},items));
    CHECK(same_keys(List{"detector","torch"},items));
    CHECK(!same_keys(List{"torch","torch"},items));
    CHECK(!same_keys(List{"torch"},items));
    CHECK(!same_keys(List{"torch","artifact"},items));
    CHECK(!same_keys(List{},items));
    items.clear();CHECK(same_keys(List{},items));
    struct Counter {
        unsigned resets=0,exact=0,normal=0;
        void CalculateBones_Invalidate(){++resets;}
        void CalculateBones(bool immediate){if(immediate)++exact;else ++normal;}
    } calls;
    for(unsigned mask=0;mask<16;++mask){
        const bool legs=mask&1,torso=mask&2,attached=mask&4,held=mask&8;
        const auto update=bone_update(legs,torso,attached,held);
        CHECK((update==BoneUpdate::invalidate)==(legs||torso));
        CHECK((update==BoneUpdate::exact)==(!legs&&!torso&&(attached||held)));
        CHECK((update==BoneUpdate::native)==(mask==0));
    }
    refresh(calls,bone_update(true,true,true,true));
    for(unsigned i=0;i<10000;++i)refresh(calls,bone_update(false,false,true,true));
    CHECK(calls.resets==1&&calls.exact==10001&&!calls.normal);
    refresh(calls,bone_update(false,true,false,false));
    refresh(calls,bone_update(false,false,false,false));
    CHECK(calls.resets==2&&calls.exact==10002&&calls.normal==1);
    std::cout<<"PASS 10000 stable equipped updates with exact transforms and no repeat invalidation\n";
}
