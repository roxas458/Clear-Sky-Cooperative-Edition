#pragma once
#include <cstdint>
#include <algorithm>
#include <sstream>
#include <string>

namespace csce_boot {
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
// A zero revision alone is not permission to start a new story: a resumed
// campaign may have lost its checkpoint or never published one. Only the
// native Create operation that actually started a fresh local server can
// request the original host-side introduction.
enum class StartAction { Refuse, Manual, NewHost, LoadCheckpoint };
inline bool request_new(const Plan& plan,bool created_here,bool create_mode,bool lobby_host){
    return plan.valid()&&!plan.revision&&created_here&&create_mode&&lobby_host;
}
inline StartAction start_action(const Plan& plan,const std::string& marker,bool host){
    if(!plan.valid()||(!marker.empty()&&marker!="1"))return StartAction::Refuse;
    if(marker=="1")
        return host&&!plan.revision?StartAction::NewHost:StartAction::Refuse;
    return plan.revision?StartAction::LoadCheckpoint:StartAction::Manual;
}
inline bool imported_name(const std::string& name){
    constexpr char prefix[]="cst_team_";
    return name.size()>9&&name.size()<=40&&name.rfind(prefix,0)==0&&
        name.find_first_not_of("0123456789",9)==std::string::npos;
}
// Separate bounded pre-game read protocol; does not change CHECKPOINT GET.
constexpr std::size_t transfer_chunk=65536;
inline std::string chunk_reply(const std::string& bytes,std::size_t offset){
    if(offset>=bytes.size()||offset%transfer_chunk)return "ERR campaign_chunk";
    constexpr char hex[]="0123456789abcdef";
    const auto length=(std::min)(transfer_chunk,bytes.size()-offset);
    std::string out="BOOTDATA "+std::to_string(offset)+" ";
    out.reserve(out.size()+2*length);
    for(std::size_t i=offset;i<offset+length;++i){
        const auto c=static_cast<unsigned char>(bytes[i]);
        out+=hex[c>>4];out+=hex[c&15];
    }
    return out;
}
inline bool append_chunk(const Plan& plan,const std::string& reply,std::string& bytes){
    if(!plan.valid()||!plan.revision||bytes.size()>=plan.size||bytes.size()%transfer_chunk)return false;
    const auto prefix="BOOTDATA "+std::to_string(bytes.size())+" ";
    const auto length=(std::min)(transfer_chunk,static_cast<std::size_t>(plan.size)-bytes.size());
    if(reply.rfind(prefix,0)!=0||reply.size()!=prefix.size()+2*length)return false;
    const auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
    std::string part;part.reserve(length);
    for(std::size_t i=prefix.size();i<reply.size();i+=2){
        const int hi=digit(reply[i]),lo=digit(reply[i+1]);
        if(hi<0||lo<0)return false;
        part+=static_cast<char>((hi<<4)|lo);
    }
    bytes+=part;return true;
}
inline bool matches(const Plan& p,const std::string& bytes){
    return p.valid()&&p.revision&&p.size==bytes.size()&&checksum(bytes)==p.sum;
}
}
