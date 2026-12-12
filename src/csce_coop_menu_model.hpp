#pragma once
#include "csce_campaign_catalog.hpp"
#include <string>
#include <sstream>
namespace csce_coop_menu {
enum class Mode { Create, Resume, Join, Solo };
inline bool ipv4(const std::string& value){
    if(value.empty()||value.back()=='.')return false;
    std::istringstream in(value);std::string part;unsigned n=0;
    while(std::getline(in,part,'.')){
        if(part.empty()||part.size()>3||part.find_first_not_of("0123456789")!=std::string::npos||
            (part.size()>1&&part.front()=='0')||std::stoi(part)>255)return false;
        ++n;
    }
    return n==4&&value!="0.0.0.0"&&value!="255.255.255.255";
}
// The native campaign entry owns the synchronization policy. Never
// depend on a UI checkbox or a user-supplied console flag.
inline std::string native_sync_options(Mode mode){
    if(mode==Mode::Join)return " --native-npc --zone-reconcile --entity-replication --party-travel --interactions --doors";
    if(mode==Mode::Create||mode==Mode::Resume)return " --party-travel --interactions";
    return {};
}
struct Plan {
    std::string server,worker;
};
inline bool plan(Mode mode,const std::string& ip,const std::string& name,
                 const std::string& campaign,unsigned slots,Plan& out){
    out={};
    if(mode==Mode::Solo){out.worker="--single";return true;}
    if(!ipv4(ip)||!csce_catalog::name_ok(name))return false;
    if(mode==Mode::Create||mode==Mode::Resume){
        if(!csce_catalog::campaign_ok(campaign)||slots<1||slots>csce_catalog::max_online)return false;
        out.server=ip+" 27040 "+name+" --campaign "+campaign+" "+std::to_string(slots);
    }else if(mode!=Mode::Join)return false;
    // Keep invasive experimental switches OFF. Existing worker owns
    // isolated profile locks and sets network environment for each child.
    out.worker=std::string(mode==Mode::Join?"guest":"host")+" "+ip+
        " --name "+name+" --isolated-lan --visual --world";
    return true;
}
}
