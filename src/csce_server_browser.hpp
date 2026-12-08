#pragma once
#include "csce_coop_menu_model.hpp"
#include <cstdint>
#include <sstream>
#include <string>
namespace csce_browser {
inline constexpr const char* version="0.79.0";
constexpr unsigned max_addresses=8;
constexpr size_t max_reply=512;
inline bool version_ok(const std::string& s){
    if(s.empty()||s.size()>20||s.find_first_not_of("0123456789.")!=std::string::npos)return false;
    unsigned parts=0;std::istringstream in(s);std::string p;
    while(std::getline(in,p,'.')){if(p.empty()||p.size()>5)return false;++parts;}
    return parts==3&&s.back()!='.';
}
struct Info {
    std::string build, campaign, host, map, phase, disk;
    unsigned players=0,slots=0;
    uint64_t checkpoint=0;
    bool compatible()const{return build==version;}
    bool available()const{return compatible()&&players<slots&&disk=="ok";}
};
enum class JoinState { Ready, InvalidAddress, NoConnection, NoProtocol, Incompatible, DiskFault, Full };
inline JoinState assess(bool address_valid,bool connected,bool decoded,const Info& v){
    if(!address_valid)return JoinState::InvalidAddress;
    if(!connected)return JoinState::NoConnection;
    if(!decoded)return JoinState::NoProtocol;
    if(!v.compatible())return JoinState::Incompatible;
    if(v.disk!="ok")return JoinState::DiskFault;
    if(v.players>=v.slots)return JoinState::Full;
    return JoinState::Ready;
}
inline bool valid(const Info& v){
    return version_ok(v.build)&&
        (v.campaign=="-"||csce_catalog::campaign_ok(v.campaign))&&
        csce_catalog::name_ok(v.host)&&csce_catalog::name_ok(v.map)&&
        (v.phase=="awaiting_host"||v.phase=="awaiting_world"||v.phase=="host_relay")&&
        (v.disk=="ok"||v.disk=="fault")&&v.slots>=1&&v.slots<=csce_catalog::max_online&&
        v.players<=v.slots&&(v.phase=="host_relay"?v.map!="-":v.map=="-");
}
inline std::string encode(const Info& v){
    if(!valid(v))return "ERR serverinfo";
    std::ostringstream s;s<<"SERVERINFO 1 "<<v.build<<' '<<v.campaign<<' '<<v.host<<' '
      <<v.map<<' '<<v.phase<<' '<<v.players<<' '<<v.slots<<' '<<v.checkpoint<<' '<<v.disk;
    return s.str();
}
inline bool decode(const std::string& line,Info& out){
    if(line.empty()||line.size()>max_reply||line.find_first_of("\r\n")!=std::string::npos)return false;
    std::istringstream in(line);std::string tag,extra,protocol,checkpoint;Info v;
    if(!(in>>tag>>protocol>>v.build>>v.campaign>>v.host>>v.map>>v.phase>>
        v.players>>v.slots>>checkpoint>>v.disk)||tag!="SERVERINFO"||protocol!="1"||
        (in>>extra)||!valid(v))return false;
    if(checkpoint.empty()||checkpoint.size()>20||checkpoint.find_first_not_of("0123456789")!=std::string::npos)return false;
    try{v.checkpoint=std::stoull(checkpoint);}catch(...){return false;}
    out=std::move(v);return true;
}
}
