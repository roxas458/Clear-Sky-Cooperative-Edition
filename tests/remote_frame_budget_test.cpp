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
    for(unsigned mask=0;mask<32;++mask){
        const bool transition=mask&1,torso=mask&2,before=mask&4,after=mask&8,alive=mask&16;
        CHECK(force_bones(transition,torso,before,after,alive)==(mask!=16));
    }
    std::cout<<"PASS remote frame cache, attachment keys and conservative bone refresh (10000 repeated reads, 32 states)\n";
}
