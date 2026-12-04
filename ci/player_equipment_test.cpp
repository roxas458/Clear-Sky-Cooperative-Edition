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
    ActorState actor{true,825,500,35,27,12000};
    const auto combined=actor_presentation(extra,"torch",actor);
    assert(parse_presentation(combined,state)&&state.actor.present&&state.actor.health==825&&
        state.actor.power==500&&state.actor.radiation==35&&state.actor.items==27&&state.actor.money==12000);
    assert(state.mesh==extra&&state.attachment=="torch");
    assert(parse_presentation(extra,state)&&!state.actor.present);
    assert(!valid_presentation("-~1001:0:0:0:0"));
    assert(!valid_presentation("-~1:2:3:4:4294967296"));
    assert(!valid_presentation("-~1:2:3:4"));
    assert(!valid_presentation("-~01:2:3:4:5"));
    assert(valid_presentation("-~1:2:3:4:5:6"));
    assert(!valid_presentation("-~1:2:3:4:5:7"));
    assert(!valid_presentation("-~1:2:3:4:5:6:1"));
    assert(!valid_presentation("-~1:2:3:4:5:"));
    actor.grounding=Grounding::jump;
    assert(parse_presentation(actor_presentation(extra,"torch",actor),state)&&state.actor.grounding==Grounding::jump);
    assert(parse_presentation(combined,state)&&state.actor.grounding==Grounding::unknown);
    assert(surface_height(Grounding::ground)&&surface_height(Grounding::landing)&&surface_height(Grounding::climb));
    assert(!surface_height(Grounding::fall)&&!surface_height(Grounding::jump));
    assert(!valid_presentation("-~1:2:3:4:-5"));
    const auto compact=actor_presentation("actors\\ "+std::string(145,'a'),"torch",actor);
    assert(parse_presentation(compact,state)&&state.actor.present&&compact.size()<=160);
    assert(quantize(.825f)==825&&quantize(-1.f)==0&&quantize(2.f)==1000);
    std::cout<<"PASS appearance, attachments and bounded native actor conditions\n";
}
