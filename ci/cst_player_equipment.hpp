#pragma once
#include <string>
#include <array>
#include <map>
#include <utility>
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
struct Presentation {
    std::string mesh="-",attachment="-";
};
inline bool parse_presentation(const std::string& value,Presentation& output){
    if(value.size()>160)return false;
    Presentation next;
    const auto at=value.find('@');
    next.mesh=value.substr(0,at);
    if(!valid_wire(next.mesh))return false;
    if(at!=std::string::npos){
        next.attachment=value.substr(at+1);
        if(next.attachment=="-"||!valid_section(next.attachment))return false;
    }
    output=std::move(next);return true;
}
inline bool valid_presentation(const std::string& value){
    Presentation parsed;return parse_presentation(value,parsed);
}
inline std::string presentation(const std::string& mesh,const std::string& section){
    const auto base=valid_wire(mesh)?mesh:std::string("-");
    if(section=="-"||!valid_section(section)||base.size()+1+section.size()>160)return base;
    return base+"@"+section;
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
