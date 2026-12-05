#pragma once
#include <string>
#include <array>
#include <vector>
#include <set>
#include <map>
#include <utility>
#include <cmath>
#include <cstdint>
namespace cst_equipment {
// Compare known local mesh names only. Do not send arbitrary asset paths.
inline std::string mesh_key(std::string name){
    if(name.empty()||name.size()>160||name.find("..")!=std::string::npos)return {};
    for(char& c:name){
        if(c=='/')c='\\';
        else if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        else if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c=='\\'))return {};
    }
    if(name.rfind("actors\\",0)!=0)return {};
    if(name.size()>=4&&name.compare(name.size()-4,4,".ogf")==0)name.resize(name.size()-4);
    if(name.find('.')!=std::string::npos||name.back()=='\\'||name.find("\\\\")!=std::string::npos)return {};
    return name;
}
// Canonical wire form; '-' is the legacy/unknown appearance.
inline bool valid_wire(const std::string& value){
    return value=="-"||(!value.empty()&&mesh_key(value)==value&&value.size()<=156);
}
// Bounded visual-only attachment. Never interpreted as an inventory grant.
inline bool valid_section(const std::string& value){
    return !value.empty()&&value.size()<=80&&value.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
// Quantized observed native actor condition; not a damage or item command.
enum class Grounding : unsigned { unknown=0,ground=1,jump=2,fall=3,landing=4,climb=5,air=6 };
inline bool surface_height(Grounding g){
    return g==Grounding::ground||g==Grounding::landing||g==Grounding::climb;
}
// Observed camera direction only. Encoded in tenths of a degree; pitch
// is offset by 90 degrees. Never interpreted as a gameplay action.
struct Look {
    bool present=false;
    unsigned yaw=0,pitch=900;
};
inline Look observe_look(float x,float y,float z){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return {};
    const float h=std::hypot(x,z);
    if(!std::isfinite(h)||std::hypot(h,y)<.001f)return {};
    constexpr float scale=572.95779513f;
    const auto yaw=static_cast<int>(std::lround(std::atan2(x,z)*scale));
    const auto pitch=static_cast<int>(std::lround(std::atan2(y,h)*scale))+900;
    if(pitch<0||pitch>1800)return {};
    return {true,static_cast<unsigned>((yaw+3600)%3600),static_cast<unsigned>(pitch)};
}
inline bool valid_look(const Look& look){
    return !look.present||(look.yaw<3600&&look.pitch<=1800);
}
// Additional native condition observations, never commands to apply effects.
struct Effects {
    bool present=false;
    unsigned psy=0,satiety=0,max_power=0;
};
inline bool valid_effects(const Effects& e){
    return !e.present||(e.psy<=1000&&e.satiety<=1000&&e.max_power<=1000);
}
struct ActorState {
    bool present=false;
    unsigned health=0,power=0,radiation=0,items=0;
    uint32_t money=0;
    Grounding grounding=Grounding::unknown;
    Look look;
    Effects effects;
};
inline unsigned quantize(float value){
    if(!std::isfinite(value)||value<=0.f)return 0;
    if(value>=1.f)return 1000;
    return static_cast<unsigned>(value*1000.f+.5f);
}
inline bool number(const std::string& value,uint64_t limit,uint64_t& out){
    if(value.empty()||value.size()>10||(value.size()>1&&value.front()=='0'))return false;
    uint64_t n=0;
    for(char c:value){
        if(c<'0'||c>'9')return false;
        n=n*10+unsigned(c-'0');if(n>limit)return false;
    }
    out=n;return true;
}
inline bool valid_state(const ActorState& s){
    return s.present&&s.health<=1000&&s.power<=1000&&s.radiation<=1000&&s.items<=65535&&static_cast<unsigned>(s.grounding)<=6&&valid_look(s.look)&&valid_effects(s.effects);
}
inline bool decode_state(const std::string& encoded,ActorState& output){
    const auto effect_pos=encoded.find('^');
    const auto base=encoded.substr(0,effect_pos);
    Effects effects;
    if(effect_pos!=std::string::npos){
        const auto suffix=encoded.substr(effect_pos+1);
        uint64_t v[3]={};size_t pos=0;
        for(unsigned i=0;i<3;++i){
            const auto end=suffix.find(':',pos);
            if((i==2)!=(end==std::string::npos)||!number(suffix.substr(pos,end-pos),1000,v[i]))return false;
            if(end!=std::string::npos)pos=end+1;
        }
        effects={true,unsigned(v[0]),unsigned(v[1]),unsigned(v[2])};
    }
    const auto look_pos=base.find('!');
    const auto wire=base.substr(0,look_pos);
    Look look;
    if(look_pos!=std::string::npos){
        const auto suffix=base.substr(look_pos+1);
        const auto colon=suffix.find(':');uint64_t yaw=0,pitch=0;
        if(colon==std::string::npos||!number(suffix.substr(0,colon),3599,yaw)||
           !number(suffix.substr(colon+1),1800,pitch))return false;
        look={true,static_cast<unsigned>(yaw),static_cast<unsigned>(pitch)};
    }
    uint64_t v[6]={};const uint64_t limits[6]={1000,1000,1000,65535,4294967295ULL,6};
    size_t pos=0;unsigned fields=0;
    for(unsigned i=0;i<6;++i){
        const auto end=wire.find(':',pos);
        if(!number(wire.substr(pos,end-pos),limits[i],v[i]))return false;
        ++fields;
        if(end==std::string::npos)break;
        if(i==5)return false;
        pos=end+1;
    }
    if(fields<5)return false;
    output={true,unsigned(v[0]),unsigned(v[1]),unsigned(v[2]),unsigned(v[3]),uint32_t(v[4]),static_cast<Grounding>(v[5]),look,effects};
    return true;
}
constexpr unsigned attachment_limit=3;
using Attachments=std::vector<std::string>;
inline bool parse_attachments(const std::string& value,Attachments& output){
    Attachments next;std::set<std::string> seen;
    size_t pos=0;
    for(;;){
        const auto end=value.find(',',pos);
        auto section=value.substr(pos,end-pos);
        if(section=="-"||!valid_section(section)||!seen.insert(section).second||
           next.size()>=attachment_limit)return false;
        next.push_back(std::move(section));
        if(end==std::string::npos)break;
        pos=end+1;
    }
    output=std::move(next);return true;
}
inline std::string attachment_list(const Attachments& sections){
    std::string out;std::set<std::string> seen;
    for(const auto& section:sections){
        if(section=="-"||!valid_section(section)||seen.count(section))continue;
        if(seen.size()>=attachment_limit)break;
        seen.insert(section);
        if(!out.empty())out+=',';
        out+=section;
    }
    return out.empty()?"-":out;
}
struct Presentation {
    std::string mesh="-",attachment="-";
    Attachments attachments;
    ActorState actor;
    std::string held="-";
    bool torch_on=false;
};
// A newly allocated or pooled attachment starts with unknown visibility.
template<class Skeleton>
void update_torch_trace(Skeleton& model,unsigned short bone,int& visible,bool on){
    if(visible==int(on))return;
    model.LL_SetBoneVisible(bone,on,true);
    model.CalculateBones_Invalidate();
    model.CalculateBones(true);
    visible=int(on);
}
// CActor::STorsoWpn names are indexed by the installed HUD item's animation_slot.
inline std::string torso_cycle(unsigned slot,unsigned motion){
    const std::string base=motion==4?"cr_torso_":"norm_torso_";
    if(!slot||slot>13)return base+"0_aim_0";
    const char* action=motion==3?"_escape_0":motion==2?"_aim_3":motion==1?"_aim_2":"_aim_1";
    return base+std::to_string(slot)+action;
}
inline bool valid_held(const std::string& value){
    return value=="-"||valid_section(value);
}
inline bool parse_presentation(const std::string& value,Presentation& output){
    if(value.size()>160)return false;
    Presentation next;
    const auto separator=value.find('~');
    auto visual=value.substr(0,separator);
    const auto torch_pos=visual.find('%');
    if(torch_pos!=std::string::npos){
        if(visual.substr(torch_pos)!="%1")return false;
        next.torch_on=true;visual.resize(torch_pos);
    }
    const auto held_pos=visual.find('+');
    if(held_pos!=std::string::npos){
        next.held=visual.substr(held_pos+1);
        if(!valid_held(next.held)||next.held=="-")return false;
        visual.resize(held_pos);
    }
    if(separator!=std::string::npos&&!decode_state(value.substr(separator+1),next.actor))return false;
    const auto at=visual.find('@');
    next.mesh=visual.substr(0,at);
    if(!valid_wire(next.mesh))return false;
    if(at!=std::string::npos){
        if(!parse_attachments(visual.substr(at+1),next.attachments))return false;
        next.attachment=next.attachments.front();
    }
    output=std::move(next);return true;
}
inline bool valid_presentation(const std::string& value){
    Presentation parsed;return parse_presentation(value,parsed);
}
inline std::string presentation(const std::string& mesh,const std::string& section){
    const auto base=valid_wire(mesh)?mesh:std::string("-");
    Attachments attachments;
    if(section=="-"||!parse_attachments(section,attachments))return base;
    auto result=base;
    for(const auto& item:attachments){
        if(result.size()+1+item.size()>160)break;
        result+=(result==base?"@":",")+item;
    }
    return result;
}
inline std::string actor_presentation(const std::string& mesh,const std::string& section,const ActorState& s,
                                      const std::string& held="-",bool torch_on=false){
    const auto visual=presentation(mesh,section);
    const std::string active=(valid_held(held)&&held!="-"?"+"+held:std::string{})+
        (torch_on?"%1":"");
    if(!valid_state(s)){
        if(visual.size()+active.size()<=160)return visual+active;
        const auto model=presentation(mesh,"-");
        return model.size()+active.size()<=160?model+active:"-"+active;
    }
    const auto suffix="~"+std::to_string(s.health)+":"+std::to_string(s.power)+":"+
        std::to_string(s.radiation)+":"+std::to_string(s.items)+":"+std::to_string(s.money)+
        (s.grounding==Grounding::unknown?std::string{}:":"+std::to_string(static_cast<unsigned>(s.grounding)));
    const auto look=s.look.present?"!"+std::to_string(s.look.yaw)+":"+std::to_string(s.look.pitch):std::string{};
    const auto effects=s.effects.present?"^"+std::to_string(s.effects.psy)+":"+
        std::to_string(s.effects.satiety)+":"+std::to_string(s.effects.max_power):std::string{};
    // Preserve the model/attachment before optional metadata. Report
    // omitted observations as unknown, not zero.
    auto finish=[&](const std::string& base){
        auto out=base+suffix;
        if(out.size()+look.size()+effects.size()<=160)return out+look+effects;
        // Prefer the observed view direction for a visible active light.
        if(torch_on&&!look.empty()&&out.size()+look.size()<=160)return out+look;
        if(out.size()+effects.size()<=160&&!effects.empty())return out+effects;
        if(out.size()+look.size()<=160)return out+look;
        return out;
    };
    if(visual.size()+active.size()+suffix.size()<=160)return finish(visual+active);
    // Keep the active item before optional trailing accessories. Never
    // truncate a section identifier or exceed the existing ABI capacity.
    auto reduced=visual;
    while(reduced.find('@')!=std::string::npos){
        reduced.resize(reduced.find_last_of("@,"));
        if(reduced.size()+active.size()+suffix.size()<=160)return finish(reduced+active);
    }
    const auto base=presentation(mesh,"-");
    if(base.size()+active.size()+suffix.size()<=160)return finish(base+active);
    return finish("-"+active);
}
class Catalog {
    std::map<std::string,std::string> meshes_;
public:
    void clear(){meshes_.clear();}
    bool add(const std::string& local){
        auto key=mesh_key(local);
        if(key.empty()||key.size()>156||meshes_.size()>=4096)return false;
        // Only a locally configured path is stored, never a remote path.
        return meshes_.emplace(key,key+".ogf").second;
    }
    std::string resolve(const std::string& wire,const std::string& fallback)const{
        if(!valid_wire(wire)||wire=="-")return fallback;
        const auto it=meshes_.find(wire);
        return it==meshes_.end()?fallback:it->second;
    }
    bool contains(const std::string& key)const{return meshes_.count(key)!=0;}
};
struct Selection {unsigned slot=0;bool exact=false;};
inline Selection choose(const std::string& visual,const std::array<std::string,2>& models,
                        const std::array<bool,2>& available){
    const auto key=mesh_key(visual);
    if(!key.empty())for(unsigned i=0;i<2;++i){
        if(available[i]&&key==mesh_key(models[i]))return {i,true};
    }
    return {0,false};
}
}
