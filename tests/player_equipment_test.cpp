#include "../engine/csce_player_equipment.hpp"
#include <cassert>
#include <iostream>
using namespace csce_equipment;
#include "../upstream/src/xrGame/csce_held_transform.hpp"
namespace {
struct Vec {
    float x=0,y=0,z=0;
    void sub(const Vec& v){x-=v.x;y-=v.y;z-=v.z;}
    float square_magnitude()const{return x*x+y*y+z*z;}
    void normalize(){const auto n=std::sqrt(square_magnitude());x/=n;y/=n;z/=n;}
    void crossproduct(const Vec& a,const Vec& b){
        *this={a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
};
struct Matrix {
    Vec i{1,0,0},j{0,1,0},k{0,0,1},c{};
    void set(const Matrix& m){*this=m;}
    void set(Vec r,Vec u,Vec f,Vec p){i=r;j=u;k=f;c=p;}
    Vec rotate(Vec p)const{
        return {p.x*i.x+p.y*j.x+p.z*k.x,p.x*i.y+p.y*j.y+p.z*k.y,p.x*i.z+p.y*j.z+p.z*k.z};
    }
    void mulA_43(const Matrix& a){
        auto t=a.rotate(c);
        set(a.rotate(i),a.rotate(j),a.rotate(k),{t.x+a.c.x,t.y+a.c.y,t.z+a.c.z});
    }
    void mulB_43(Matrix b){b.mulA_43(*this);set(b);}
};
bool test_held_transform(){
    Matrix hand,guide,actor,offset,out;
    hand.c={1,0,0};guide.c={2,0,0};
    actor.set({0,0,-1},{0,1,0},{1,0,0},{10,0,20});
    offset.c={0,0,2};
    csce_equipment::held_transform(out,hand,&guide,actor,offset);
    if(out.c.x!=10||out.c.z!=17||out.k.z!=-1)return false;
    const Matrix* no_guide=nullptr;
    csce_equipment::held_transform(out,hand,no_guide,actor,offset);
    if(out.c.x!=12||out.c.z!=19||out.k.x!=1)return false;
    for(const Vec p:{hand.c,Vec{1,1,0},Vec{NAN,0,0}}){
        guide.c=p;
        csce_equipment::held_transform(out,hand,&guide,actor,offset);
        if(out.c.x!=12||out.c.z!=19||out.k.x!=1)return false;
    }
    return true;
}
}

struct TorchMesh {
    bool shell_visible=true, trace_visible=true;
    unsigned changes=0,invalidations=0,calculations=0;
    void LL_SetBoneVisible(unsigned short bone,bool on,bool recursive){
        if(bone==0)shell_visible=on;
        if(bone==3&&recursive)trace_visible=on;
        ++changes;
    }
    void CalculateBones_Invalidate(){++invalidations;}
    void CalculateBones(bool force){if(force)++calculations;}
};
int main(){
    if(!test_held_transform())return 1;
    TorchMesh mesh;
    int visible=-1;
    for(bool on:{false,false,true,true,false})
        csce_equipment::update_torch_trace(mesh,3,visible,on);
    if(mesh.trace_visible||!mesh.shell_visible||mesh.changes!=3||
       mesh.invalidations!=3||mesh.calculations!=3)return 1;
    using csce_equipment::torso_cycle;
    if(torso_cycle(1,0)!="norm_torso_1_aim_1"||torso_cycle(2,0)!="norm_torso_2_aim_1"||
       torso_cycle(2,1)!="norm_torso_2_aim_2"||torso_cycle(2,2)!="norm_torso_2_aim_3"||
       torso_cycle(2,3)!="norm_torso_2_escape_0"||torso_cycle(1,4)!="cr_torso_1_aim_1"||
       torso_cycle(0,0)!="norm_torso_0_aim_0"||torso_cycle(14,4)!="cr_torso_0_aim_0")return 1;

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
    const auto long_mesh="actors\\"+std::string(145,'a');
    assert(valid_wire(long_mesh));
    const auto compact=actor_presentation(long_mesh,"torch",actor);
    assert(parse_presentation(compact,state)&&state.actor.present&&compact.size()<=160);
    assert(quantize(.825f)==825&&quantize(-1.f)==0&&quantize(2.f)==1000);
    actor.look=observe_look(1,0,0);
    assert(actor.look.present&&actor.look.yaw==900&&actor.look.pitch==900);
    assert(observe_look(0,1,0).pitch==1800&&observe_look(0,-1,0).pitch==0);
    assert(!observe_look(0,0,0).present);
    auto with_look=actor_presentation(extra,"torch",actor);
    assert(parse_presentation(with_look,state)&&state.actor.look.present&&state.actor.look.yaw==900);
    assert(state.mesh==extra&&state.attachment=="torch");
    assert(parse_presentation(combined,state)&&!state.actor.look.present);
    assert(!valid_presentation("-~1:2:3:4:5!3600:900"));
    assert(!valid_presentation("-~1:2:3:4:5!1:1801"));
    assert(!valid_presentation("-~1:2:3:4:5!1:900!1:900"));
    assert(!valid_presentation("-~1:2:3:4:5!1"));
    assert(!valid_presentation("-~1:2:3:4:5!1:"));
    actor.effects={true,780,650,920};
    const auto extended=actor_presentation(extra,"torch",actor);
    assert(parse_presentation(extended,state)&&state.actor.effects.present&&state.actor.look.present);
    assert(state.actor.effects.psy==780&&state.actor.effects.satiety==650&&state.actor.effects.max_power==920);
    assert(parse_presentation(with_look,state)&&!state.actor.effects.present);
    assert(parse_presentation("-~1:2:3:4:5^0:1000:500",state)&&state.actor.effects.present&&!state.actor.look.present);
    assert(!valid_presentation("-~1:2:3:4:5^1001:0:0"));
    assert(!valid_presentation("-~1:2:3:4:5^1:2"));
    assert(!valid_presentation("-~1:2:3:4:5^1:2:3:4"));
    assert(!valid_presentation("-~1:2:3:4:5^1:2:3^1:2:3"));
    const auto multi=actor_presentation(extra,"torch,detector,pda",actor);
    assert(parse_presentation(multi,state)&&state.attachments==Attachments({"torch","detector","pda"}));
    assert(state.attachment=="torch");
    assert(!valid_presentation("-@torch,torch"));
    assert(!valid_presentation("-@torch,,detector"));
    assert(!valid_presentation("-@torch,"));
    assert(!valid_presentation("-@torch,detector,pda,extra"));
    assert(!valid_presentation("-@torch,../bad"));
    assert(attachment_list({"torch","torch","-","detector","pda","extra"})=="torch,detector,pda");
    assert(parse_presentation(presentation(extra,"torch"),state)&&state.attachments.size()==1);
    assert(parse_presentation(extra,state)&&state.attachments.empty());
    const auto bounded=actor_presentation(extra,std::string(45,'a')+","+std::string(45,'b')+",pda",actor);
    assert(bounded.size()<=160&&parse_presentation(bounded,state)&&state.actor.present);
    assert(!state.attachments.empty()&&state.attachments.front()==std::string(45,'a'));
    const auto selected=actor_presentation(extra,"torch",actor,"item_example");
    assert(selected.size()<=160&&parse_presentation(selected,state)&&state.held=="item_example"&&state.mesh==extra);
    assert(parse_presentation(actor_presentation(extra,"torch",actor,"-"),state)&&state.held=="-");
    assert(parse_presentation(actor_presentation(extra,"-",actor,"item_other"),state)&&state.held=="item_other");
    assert(parse_presentation(combined,state)&&state.held=="-");
    assert(!valid_presentation("-+../bad")&&!valid_presentation("-+item+other"));
    assert(!valid_presentation("-+")&&!valid_presentation("-+-")&&!valid_presentation("-+"+std::string(81,'a')));
    const auto held_bounded=actor_presentation(long_mesh,"torch,detector,pda",actor,std::string(80,'a'));
    assert(held_bounded.size()<=160&&parse_presentation(held_bounded,state)&&state.held==std::string(80,'a')&&state.actor.present);
    assert(parse_presentation(actor_presentation(extra,"-",ActorState{},"item_example"),state)&&state.held=="item_example");
    assert(parse_presentation(actor_presentation(extra,"torch",actor,"item_example",true),state)&&state.torch_on&&state.held=="item_example");
    assert(parse_presentation(actor_presentation(extra,"torch",actor,"item_example",false),state)&&!state.torch_on);
    assert(parse_presentation(actor_presentation(extra,"-",ActorState{},"-",true),state)&&state.torch_on);
    assert(parse_presentation(combined,state)&&!state.torch_on);
    assert(!valid_presentation("-%0")&&!valid_presentation("-%")&&!valid_presentation("-%1%1"));
    assert(!valid_presentation("-%1+item")&&!valid_presentation("-%2"));
    const auto light_bounded=actor_presentation(long_mesh,"torch,detector,pda",actor,std::string(80,'a'),true);
    assert(light_bounded.size()<=160&&parse_presentation(light_bounded,state)&&state.torch_on&&state.actor.present&&state.held==std::string(80,'a'));
    for(bool on:{false,true}){
        for(const auto& observed:{actor,ActorState{}}){
            const auto payload=actor_presentation(long_mesh,"torch,detector,pda",observed,std::string(80,'a'),on);
            if(payload.size()>160||!parse_presentation(payload,state)||state.mesh!="-"||
               state.attachment!="torch"||state.torch_on!=on||state.held!=std::string(80,'a'))return 1;
        }
    }
    std::cout<<"PASS appearance, active item, multi-attachment visuals, torch and native condition observations\n";
}
