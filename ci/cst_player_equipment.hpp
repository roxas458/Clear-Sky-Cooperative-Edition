#pragma once
#include <string>
#include <array>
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
    if(name.find('.')!=std::string::npos||name.back()=='\\')return {};
    return name;
}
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
