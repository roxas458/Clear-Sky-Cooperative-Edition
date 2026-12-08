#include "../src/csce_world_authority.hpp"
#include <cassert>
int main(){
    using namespace csce_authority;
    Scope a;csce_sync::Session s;
    auto now=csce_sync::Clock::now();
    a.sync(1,"marsh");auto epoch=a.epoch;
    assert(a.matches(epoch,0));
    csce_sync::Player p;p.map="marsh";
    csce_sync::Environment e;e.map="marsh";e.weather="clear";e.time=1000;
    auto update=csce_sync::update(p,&e);
    assert(a.apply(s,2,1,update,"marsh",now)=="ERR host_only");
    assert(a.revision==0);
    assert(a.apply(s,1,1,update,"marsh",now).rfind("COOP ",0)==0);
    assert(a.matches(epoch,1)&&!a.matches(epoch,0));
    assert(a.snapshot(s,{{"marsh",2}},now).find(" marsh 1 0 1000 1 clear 0 | L marsh 2")!=std::string::npos);
    assert(a.snapshot(s,{},now+std::chrono::seconds(5)).find(" marsh 0 0 0 0 - 0")!=std::string::npos);
    assert(a.apply(s,2,1,csce_sync::update(p),"marsh",now).rfind("COOP ",0)==0);
    assert(a.revision==1);
    a.remove(1);a.sync(1,"marsh");assert(!a.matches(epoch,1));
    a.sync(2,"cordon");assert(a.owner==2&&a.revision==0);
    a.sync(2,"-");assert(!a.owner&&a.map.empty()&&!a.matches(a.epoch,a.revision));
    auto unloaded_epoch=a.epoch;a.sync(2,"");assert(a.epoch==unloaded_epoch);
    p.map="-";assert(a.apply(s,2,2,csce_sync::update(p),"-",now)=="ERR invalid_coop");
    uint64_t n;assert(!number("-1",n)&&!number("18446744073709551616",n)&&number("42",n)&&n==42);
}
