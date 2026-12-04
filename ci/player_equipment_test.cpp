#include "../engine/cst_player_equipment.hpp"
#include <cassert>
#include <iostream>
using namespace cst_equipment;
int main(){
    const std::array<std::string,2> models{{"actors\\stalker_neutral\\stalker_neutral_1.ogf","actors\\stalker_nebo\\stalker_nebo_1.ogf"}};
    std::array<bool,2> available{{true,true}};
    auto a=choose("ACTORS/Stalker_Neutral/Stalker_Neutral_1",models,available);
    assert(a.exact&&a.slot==0);
    auto b=choose("actors/stalker_nebo/stalker_nebo_1.OGF",models,available);
    assert(b.exact&&b.slot==1);
    auto c=choose("actors/unknown",models,available);
    assert(!c.exact&&c.slot==0);
    available[1]=false;
    assert(!choose(models[1],models,available).exact&&choose(models[1],models,available).slot==0);
    assert(mesh_key("../actors/stalker_nebo").empty());
    assert(mesh_key("C:/actors/stalker_nebo").empty());
    assert(mesh_key("actors/../unknown").empty());
    assert(mesh_key("actors/unknown.dds").empty());
    assert(mesh_key("actors/unknown\n").empty());
    assert(mesh_key("actors/").empty());
    assert(mesh_key("").empty());
    std::cout<<"PASS bounded appearance slots, normalization and fallback\n";
}
