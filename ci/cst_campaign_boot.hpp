#pragma once
#include <cstdint>
#include <sstream>
#include <string>

namespace cst_boot {
constexpr std::uint64_t max_save=16*1024*1024;
inline bool number(const std::string& value,std::uint64_t& n){
    n=0;if(value.empty()||value.size()>20)return false;
    for(char c:value){if(c<'0'||c>'9')return false;
        const unsigned digit=unsigned(c-'0');
        if(n>(UINT64_MAX-digit)/10)return false;
        n=n*10+digit;
    }
    return true;
}
inline bool campaign_ok(const std::string& name){
    return !name.empty()&&name.size()<=32&&name[0]!='-'&&name[0]!='_'&&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos;
}
inline std::uint64_t checksum(const std::string& bytes){
    std::uint64_t h=14695981039346656037ULL;
    for(unsigned char c:bytes){h^=c;h*=1099511628211ULL;}
    return h;
}
struct Plan {
    std::string campaign;
    std::uint64_t revision=0,size=0,sum=0;
    bool valid()const{
        return campaign_ok(campaign)&&
            (revision?size>12&&size<=max_save:size==0&&sum==0);
    }
};
inline std::string encode(const Plan& p){
    if(!p.valid())return {};
    return "BOOT1 "+p.campaign+" "+std::to_string(p.revision)+" "+
        std::to_string(p.size)+" "+std::to_string(p.sum);
}
inline bool decode(const std::string& text,Plan& out){
    if(text.empty()||text.size()>128||text.find_first_of("\r\n")!=std::string::npos)return false;
    std::istringstream in(text);Plan p;std::string tag,r,n,h,extra;
    if(!(in>>tag>>p.campaign>>r>>n>>h)||tag!="BOOT1"||(in>>extra)||
       !number(r,p.revision)||!number(n,p.size)||!number(h,p.sum)||!p.valid())return false;
    if(encode(p)!=text)return false;
    out=p;return true;
}
inline bool imported_name(const std::string& name){
    constexpr char prefix[]="cst_team_";
    return name.size()>9&&name.size()<=40&&name.rfind(prefix,0)==0&&
        name.find_first_not_of("0123456789",9)==std::string::npos;
}
inline bool matches(const Plan& p,const std::string& bytes){
    return p.valid()&&p.revision&&p.size==bytes.size()&&checksum(bytes)==p.sum;
}
}
