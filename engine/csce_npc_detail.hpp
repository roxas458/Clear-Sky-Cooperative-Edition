#include "csce_npc_rest_animation.hpp"
#include "csce_npc_props.hpp"
#include "csce_npc_audio.hpp"
#ifndef CST_NPC_DETAIL_HPP_INCLUDED
#define CST_NPC_DETAIL_HPP_INCLUDED
// Shared wire metadata for NPC snapshots. No pointers or native object IDs are
// used as permanent cross-save identity. Legacy rows remain readable.
#include <cmath>
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
namespace csce_detail {
struct Profile {
    bool present=false;
    std::string template_id="-",specific_id="-",icon="-",voice="-";
    int rank=0,reputation=0,community=-1;
};
inline bool same_profile(const Profile& a,const Profile& b){
    return a.present&&b.present&&a.template_id==b.template_id&&a.specific_id==b.specific_id&&
        a.icon==b.icon&&a.voice==b.voice&&a.community==b.community;
}
inline bool equal_profile(const Profile& a,const Profile& b){
    return a.present==b.present&&a.template_id==b.template_id&&a.specific_id==b.specific_id&&
        a.icon==b.icon&&a.voice==b.voice&&a.rank==b.rank&&a.reputation==b.reputation&&a.community==b.community;
}
struct Detail {
    bool present=false;
    uint64_t story=0; // 0 = unknown, otherwise engine story ID plus one
    std::string section="-",name="-",model="-";
    float yaw=0,health=0;
    bool extended=false;
    unsigned squad=0,subgroup=0,flags=0;
    float speed=0;
    std::string display_name={};
    Profile profile={};
    std::string rest_cycle={};
    unsigned rest_phase=csce_rest_animation::unknown_phase;
    std::string props={};
    std::string audio={};
    uint64_t instance=0;
    bool locomotion=false;
    unsigned stance=0,gait=0;
};
inline bool token(const std::string& s) {
    return !s.empty()&&s.size()<=80&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool model_path(const std::string& s) {
    if(s=="-")return true;
    if(s.size()>120||s.size()<12||s.find("..")!=std::string::npos||
       s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-\\.")!=std::string::npos||
       s.substr(s.size()-4)!=".ogf")return false;
    return s.rfind("actors\\",0)==0||s.rfind("monsters\\",0)==0;
}
inline std::string normalize_model(std::string s) {
    for(char& c:s) {if(c=='/')c='\\';else if(c>='A'&&c<='Z')c=char(c-'A'+'a');}
    if(s.size()<4||s.substr(s.size()-4)!=".ogf")s+=".ogf";
    return model_path(s)?s:"-";
}
inline bool display_name_ok(const std::string& value) {
    if(value.size()>96)return false;
    for(unsigned char c:value)if(c<32||c==127)return false;
    return true;
}
inline std::string display_name_hex(const std::string& value){
    constexpr char digits[]="0123456789abcdef";
    std::string out;out.reserve(value.size()*2);
    for(unsigned char c:value){out+=digits[c>>4];out+=digits[c&15];}
    return out;
}
inline bool display_name_decode(const std::string& hex,std::string& value){
    if(hex.empty()||hex.size()>192||hex.size()%2)return false;
    auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
    std::string decoded;
    for(std::size_t i=0;i<hex.size();i+=2){
        const int hi=digit(hex[i]),lo=digit(hex[i+1]);
        if(hi<0||lo<0)return false;
        decoded+=static_cast<char>((hi<<4)|lo);
    }
    if(!display_name_ok(decoded))return false;
    value=std::move(decoded);return true;
}
inline bool profile_ok(const Profile& p){
    if(!p.present)return true;
    return token(p.template_id)&&p.template_id!="-"&&token(p.specific_id)&&p.specific_id!="-"&&
        !p.icon.empty()&&!p.voice.empty()&&display_name_ok(p.icon)&&display_name_ok(p.voice)&&
        p.rank>=0&&p.rank<=1000000&&p.reputation>=-1000000&&p.reputation<=1000000&&
        p.community>=0&&p.community<=255;
}
inline bool valid(const Detail& d) {
    if(d.instance&&(!d.present||!d.extended))return false;
    csce_npc_audio::Sample audio;
    if(!d.audio.empty()&&(!d.present||!d.extended||!csce_npc_audio::decode(d.audio,audio)))return false;
    csce_npc_props::Sections props;
    if(!d.props.empty()&&(!d.present||!d.extended||!csce_npc_props::decode(d.props,props)))return false;
    return csce_rest_animation::phase_valid(d.rest_phase)&&(d.rest_cycle.empty()?d.rest_phase==csce_rest_animation::unknown_phase:(d.present&&d.extended&&csce_rest_animation::clip_allowed(d.rest_cycle)&&(!csce_rest_animation::transition_allowed(d.rest_cycle)||d.rest_phase<csce_rest_animation::unknown_phase)))&&profile_ok(d.profile)&&(!d.profile.present||(d.present&&d.extended))&&display_name_ok(d.display_name)&&(d.display_name.empty()||(d.present&&d.extended))&&(!d.present||(d.story<=4294967296ULL&&token(d.section)&&token(d.name)&&model_path(d.model)&&
        std::isfinite(d.yaw)&&std::abs(d.yaw)<=3.142f&&std::isfinite(d.health)&&d.health>=0&&d.health<=1&&(!d.extended||(d.squad<=255&&d.subgroup<=255&&d.flags<=15&&std::isfinite(d.speed)&&d.speed>=0&&d.speed<=100))&&(!d.locomotion||(d.extended&&d.stance<=2&&d.gait<=3))));
}
inline bool read(std::istream& in,Detail& result) {
    in>>std::ws;if(in.eof()){result={};return true;}
    std::string tag,story;Detail d;d.present=true;
    if(!(in>>tag>>story>>d.section>>d.name>>d.model>>d.yaw>>d.health)||tag!="D"||
       story.empty()||story.size()>10||story.find_first_not_of("0123456789")!=std::string::npos)return false;
    d.story=std::stoull(story);
    in>>std::ws;
    if(!in.eof()){
        std::string extra;
        if(!(in>>extra>>d.squad>>d.subgroup>>d.flags>>d.speed)||extra!="X")return false;
        d.extended=true;
        in>>std::ws;
        std::string field;
        if(!in.eof()){
            if(!(in>>field))return false;
            if(field=="A"){
                if(!(in>>d.stance>>d.gait))return false;
                d.locomotion=true;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
        }
        if(!field.empty()){
            std::string hex;
            if(field=="N"){
                if(!(in>>hex)||!display_name_decode(hex,d.display_name))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(field=="P"){
                auto& p=d.profile;std::string icon,voice;
                if(!(in>>p.template_id>>p.specific_id>>icon>>voice>>p.rank>>p.reputation>>p.community)||
                   !display_name_decode(icon,p.icon)||!display_name_decode(voice,p.voice))return false;
                p.present=true;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(field=="R"){
                if(!(in>>d.rest_cycle)||!csce_rest_animation::clip_allowed(d.rest_cycle))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
                if(field=="T"){
                    if(!(in>>d.rest_phase)||d.rest_phase>=csce_rest_animation::unknown_phase)return false;
                    in>>std::ws;
                    if(!in.eof()){if(!(in>>field))return false;}else field.clear();
                }
            }
            if(field=="J"){
                csce_npc_props::Sections props;
                if(!(in>>d.props)||!csce_npc_props::decode(d.props,props))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(field=="S"){
                csce_npc_audio::Sample audio;
                if(!(in>>d.audio)||!csce_npc_audio::decode(d.audio,audio))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(!field.empty()){
                std::string serial;
                if(field!="U"||!(in>>serial)||
                    !csce_npc_audio::number(serial,(std::numeric_limits<uint64_t>::max)(),d.instance)||!d.instance)return false;
            }
        }
    }
    if(!valid(d)||!(in>>std::ws).eof())return false;
    result=std::move(d);return true;
}
inline void write(std::ostream& out,const Detail& d) {
    if(d.present)out<<" D "<<d.story<<' '<<d.section<<' '<<d.name<<' '<<d.model<<' '<<d.yaw<<' '<<d.health;
    if(d.present&&d.extended)out<<" X "<<d.squad<<' '<<d.subgroup<<' '<<d.flags<<' '<<d.speed;
    if(d.present&&d.locomotion)out<<" A "<<d.stance<<' '<<d.gait;
    if(d.present&&d.extended&&!d.display_name.empty())out<<" N "<<display_name_hex(d.display_name);
    if(d.present&&d.extended&&d.profile.present){
        const auto& p=d.profile;
        out<<" P "<<p.template_id<<' '<<p.specific_id<<' '<<display_name_hex(p.icon)<<' '<<display_name_hex(p.voice)
           <<' '<<p.rank<<' '<<p.reputation<<' '<<p.community;
    }
    if(d.present&&d.extended&&!d.rest_cycle.empty()){out<<" R "<<d.rest_cycle;if(d.rest_phase<csce_rest_animation::unknown_phase)out<<" T "<<d.rest_phase;}
    if(d.present&&d.extended&&!d.props.empty())out<<" J "<<d.props;
    if(d.present&&d.extended&&!d.audio.empty())out<<" S "<<d.audio;
    if(d.present&&d.extended&&d.instance)out<<" U "<<d.instance;
}
inline bool equal(const Detail& a,const Detail& b) {
    return a.present==b.present&&a.story==b.story&&a.section==b.section&&a.name==b.name&&a.model==b.model&&a.yaw==b.yaw&&a.health==b.health&&a.extended==b.extended&&a.squad==b.squad&&a.subgroup==b.subgroup&&a.flags==b.flags&&a.speed==b.speed&&a.locomotion==b.locomotion&&a.stance==b.stance&&a.gait==b.gait&&a.display_name==b.display_name&&equal_profile(a.profile,b.profile)&&a.rest_cycle==b.rest_cycle&&a.rest_phase==b.rest_phase&&a.props==b.props&&a.audio==b.audio&&a.instance==b.instance;
}
inline bool same_identity(const Detail& a,const Detail& b) {
    if(!a.present||!b.present||a.section=="-"||a.section!=b.section)return false;
    if(a.story||b.story)return a.story&&a.story==b.story;
    return a.name!="-"&&a.name==b.name;
}
}
#endif // CST_NPC_DETAIL_HPP_INCLUDED
