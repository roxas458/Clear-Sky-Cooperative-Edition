#include "../src/cst_environment_sync.hpp"
#include <cassert>
#include <iostream>
using namespace cst_environment;
int main(){
    cst_sync::Session session;
    cst_sync::Player p;p.map="marsh";
    cst_sync::Environment e{"marsh","clear",100000,10,0};
    const auto t=cst_sync::Clock::now();
    auto wire=session.apply(1,1,cst_sync::update(p,&e),"marsh",t);
    cst_sync::Snapshot s;
    assert(cst_sync::parse_snapshot(aged_coop(wire,1500),s)&&s.has_env&&s.age_ms==1500);
    assert(cst_sync::parse_snapshot(aged_coop(wire,4001),s)&&!s.has_env&&s.players.size()==1);
    assert(aged_coop("bad",0).empty());
    assert(cst_sync::parse_snapshot(wire,s));
    ClockGate clock;
    assert(!clock.accept(s,"marsh",t));
    ++s.revision;assert(!clock.accept(s,"marsh",t));
    s.env.time+=5000;assert(clock.accept(s,"marsh",t+std::chrono::milliseconds(500)));
    s.env.weather="rain";s.env.time+=5000;assert(!clock.accept(s,"marsh",t+std::chrono::seconds(1)));
    s.env.time+=5000;assert(clock.accept(s,"marsh",t+std::chrono::milliseconds(1500)));
    s.age_ms=2001;assert(!clock.accept(s,"marsh",t+std::chrono::seconds(2)));
    s.age_ms=0;assert(!clock.accept(s,"cordon",t));
    EffectGate fx;cst_dynamic::Snapshot d;
    d.host=1;d.revision=1;d.fx_epoch=1;d.world.map="marsh";d.world.cycle="clear";
    d.world.effect="surge";d.world.remaining=120;d.world.factor=10;
    assert(!fx.accept(d)&&!fx.accept(d));
    ++d.revision;d.world.remaining=100;assert(fx.accept(d));
    d.revision+=2;assert(!fx.accept(d));++d.revision;assert(fx.accept(d));
    ++d.revision;d.fx_epoch=2;assert(!fx.accept(d));
    d.age_ms=3000;assert(!fx.accept(d));
    cst_dynamic::World local=d.world,host=d.world;
    cst_dynamic::Row z{1,"zone","zone_mine","zone1",0,1,2,3,0,0,0,0,0};
    local.rows={z};z.state=2;host.rows={z};
    auto report=compare_zones(local,host);
    assert(report.observed==1&&report.matched==1&&report.different==1);
    local.rows.clear();assert(compare_zones(local,host).unmatched==1);
    local.rows={z,z};local.rows.back().id=2;
    assert(compare_zones(local,host).ambiguous==1);
    std::cout<<"PASS environment cache age, fresh clock confirmation, WFX epoch and anomaly comparison\n";
}
