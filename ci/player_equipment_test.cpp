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
    Catalog catalog;
    assert(catalog.add(models[0])&&catalog.add(models[1]));
    assert(!catalog.add("C:/invalid"));
    const std::string extra="actors\\stalker_extra\\test_model";
    assert(catalog.add(extra+".ogf"));
    assert(valid_wire(extra)&&catalog.resolve(extra,models[0])==extra+".ogf");
    assert(!valid_wire(extra+".ogf")&&!valid_wire("actors/test"));
    assert(!valid_wire("actors\\\\test"));
    assert(catalog.resolve("actors\\unknown",models[0])==models[0]);
    assert(catalog.resolve("-",models[0])==models[0]);
    Presentation state;
    assert(parse_presentation(presentation(extra,"torch"),state));
    assert(state.mesh==extra&&state.attachment=="torch");
    assert(parse_presentation(extra,state)&&state.attachment=="-");
    assert(parse_presentation("-@detector",state)&&state.mesh=="-"&&state.attachment=="detector");
    assert(!valid_presentation(extra+"@../bad"));
    assert(!valid_presentation(extra+"@bad@more"));
    assert(!valid_presentation(extra+"@"));
    assert(!valid_presentation(extra+"@-"));
    assert(!valid_presentation(extra+"@"+std::string(81,'a')));
    assert(presentation(extra,"bad/path")==extra);
    assert(presentation(extra,"-")==extra);
    std::cout<<"PASS appearance catalogue, wire keys, slots and attachment validation\n";
}
