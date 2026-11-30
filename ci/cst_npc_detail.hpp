#ifndef CST_NPC_DETAIL_HPP_INCLUDED
#define CST_NPC_DETAIL_HPP_INCLUDED
// Shared wire metadata for NPC snapshots. No pointers or native object IDs are
// used as permanent cross-save identity. Legacy rows remain readable.
#include <cmath>
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
namespace cst_detail {
struct Detail {
    bool present=false;
    uint64_t story=0; // 0 = unknown, otherwise engine story ID plus one
    std::string section="-",name="-",model="-";
    float yaw=0,health=0;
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
inline bool valid(const Detail& d) {
    return !d.present||(d.story<=4294967296ULL&&token(d.section)&&token(d.name)&&model_path(d.model)&&
        std::isfinite(d.yaw)&&std::abs(d.yaw)<=3.142f&&std::isfinite(d.health)&&d.health>=0&&d.health<=1);
}
inline bool read(std::istream& in,Detail& result) {
    in>>std::ws;if(in.eof()){result={};return true;}
    std::string tag,story;Detail d;d.present=true;
    if(!(in>>tag>>story>>d.section>>d.name>>d.model>>d.yaw>>d.health)||tag!="D"||
       story.empty()||story.size()>10||story.find_first_not_of("0123456789")!=std::string::npos)return false;
    d.story=std::stoull(story);
    if(!valid(d)||!(in>>std::ws).eof())return false;
    result=std::move(d);return true;
}
inline void write(std::ostream& out,const Detail& d) {
    if(d.present)out<<" D "<<d.story<<' '<<d.section<<' '<<d.name<<' '<<d.model<<' '<<d.yaw<<' '<<d.health;
}
inline bool equal(const Detail& a,const Detail& b) {
    return a.present==b.present&&a.story==b.story&&a.section==b.section&&a.name==b.name&&a.model==b.model&&a.yaw==b.yaw&&a.health==b.health;
}
inline bool same_identity(const Detail& a,const Detail& b) {
    if(!a.present||!b.present||a.section=="-"||a.section!=b.section)return false;
    if(a.story||b.story)return a.story&&a.story==b.story;
    return a.name!="-"&&a.name==b.name;
}
}
#endif // CST_NPC_DETAIL_HPP_INCLUDED
