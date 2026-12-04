#include "../engine/cst_population.hpp"
#include <cassert>
#include <iostream>
using namespace cst_zone;
int main(){
    Census h;h.scope="marsh";h.guid0=1;h.guid1=2;h.vertices=50;h.complete=true;
    Row n{"npc","stalker","stalker0007","marsh","-","squad0001",0,10,1,1,1,0,0};
    Row s{"squad","squad","squad0001","marsh","-","-",0,10,1,1,1,1,0};
    Row m{"mutant","dog","dog0008","cordon","-","-",0,12,2,0,1,0,1};
    h.rows={n,s,m};h.total=3;
    auto g=h;
    auto r=cst_population::compare(g,h);
    assert(r.ready&&r.kinds[0].matched==1&&r.kinds[1].matched==1&&r.kinds[2].matched==1);
    g.rows[0].online=0;
    r=cst_population::compare(g,h);
    assert(r.ready&&r.online_only==1&&!r.kinds[0].missing&&!r.kinds[0].extra);
    g.rows[0].squad="-";g.rows[1].members=0;
    r=cst_population::compare(g,h);assert(r.ready&&r.squad_mismatch==2);
    g=h;g.rows.pop_back();g.total=2;
    r=cst_population::compare(g,h);assert(r.ready&&r.kinds[1].missing==1);
    g=h;auto extra=m;extra.name="dog0009";g.rows.push_back(extra);g.total=4;
    r=cst_population::compare(g,h);assert(r.ready&&r.kinds[1].extra==1);
    g=h;g.rows[2].section="boar";
    r=cst_population::compare(g,h);assert(r.ready&&!r.kinds[1].missing&&!r.kinds[1].extra&&r.kinds[1].ambiguous>0);
    g=h;g.rows.push_back(m);g.total=4;
    r=cst_population::compare(g,h);assert(r.ready&&r.kinds[1].ambiguous==1);
    g=h;g.rows[0].squad="missing_squad";
    assert(!cst_population::compare(g,h).ready);
    g=h;g.rows[1].members=2;
    assert(!cst_population::compare(g,h).ready);
    g=h;g.complete=false;assert(!cst_population::compare(g,h).ready);
    g=h;g.guid1=3;assert(!cst_population::compare(g,h).ready);
    g=h;g.scope="cordon";assert(!cst_population::compare(g,h).ready);
    std::cout<<"PASS population comparison, online/offline distinction, squad consistency and ambiguity guards\n";
}
