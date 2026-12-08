#include "../engine/cst_native_npc.hpp"
#include "../engine/cst_alife_expansion.hpp"
#include "../engine/cst_zone_census.hpp"
#include "../src/world_state.hpp"
#include <iostream>
#define CHECK(x) do { if(!(x)) {std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;} } while(0)
int main(){
    using namespace cst_adapter;
    CHECK(limit==2048&&cst::entity_limit==limit);
    std::vector<Entity> host,local;
    for(unsigned i=1;i<=limit;++i){
        Entity e{i,"npc","marsh","team_1",1,2,3,1};
        e.detail={true,0,"stalker","npc_"+std::to_string(i),
            "actors\\stalker_nebo\\stalker_nebo_1.ogf",.1f,.75f};
        e.detail.extended=true;e.detail.speed=1;
        host.push_back(e);
        e.id=i+10000;local.push_back(e);
    }
    const auto batch=capture("marsh",123,host);
    CHECK(batch.size()>65536&&batch.size()<capacity);
    cst::WorldState world;
    std::istringstream lines(batch);
    std::string line,op;
    while(std::getline(lines,line)){
        std::istringstream in(line);in>>op;
        CHECK(world.command(1,1,op,in).rfind("OK ",0)==0);
    }
    std::istringstream empty("");
    const auto wire=world.command(2,1,"WORLD",empty);
    CHECK(wire.size()>65536);
    Replica replica;Changes changes;
    CHECK(replica.apply(wire,"marsh",changes));
    CHECK(replica.records.size()==limit&&changes.added==limit);
    auto matches=cst_native::match(replica.records,local);
    CHECK(matches.size()==limit);
    CHECK(matches.back().host_id==limit&&matches.back().local_id==limit+10000);
    CHECK(cst_exp::matches(replica.records,local).size()==limit);
    auto duplicate=local.front();duplicate.id=99999;duplicate.alive=0;
    local.push_back(duplicate);
    CHECK(cst_native::match(replica.records,local).size()==limit-1);
    CHECK(cst_exp::matches(replica.records,local).size()==limit-1);
    auto extra=host.front();extra.id=limit+1;host.push_back(extra);
    CHECK(capture("marsh",123,host).empty());

    cst_zone::Census census;
    census.scope="marsh";census.guid0=123;census.guid1=456;census.vertices=100;
    census.total=cst_zone::row_limit;census.complete=census.areas_complete=true;
    census.areas={{"cordon",1,census.total,0,0,0}};
    for(unsigned i=0;i<census.total;++i){
        cst_zone::Row r;r.kind="npc";r.section="stalker";r.name="stalker_"+std::to_string(i);
        r.level="cordon";r.graph=7;r.team=1;r.alive=1;
        census.rows.push_back(std::move(r));
    }
    CHECK(cst_zone::valid(census));
    const auto packet=cst_zone::scan(census);
    CHECK(packet.size()>65536&&packet.size()<cst_zone::capacity);
    std::istringstream input(packet.substr(8));
    cst_zone::Store store;
    CHECK(store.submit(1,1,"marsh",input)=="OK ZONEPUT");
    cst_zone::Snapshot snapshot;
    CHECK(cst_zone::parse(store.view(1),snapshot));
    CHECK(snapshot.census.complete&&snapshot.census.rows.size()==8192);
    CHECK(snapshot.census.rows.back().name=="stalker_8191");
    std::cout<<"PASS: 2048 detailed NPCs, unique native identity index, dead duplicates, 8192-entry complete zone census\n";
}
